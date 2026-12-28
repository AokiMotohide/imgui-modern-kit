#!/usr/bin/env python3
"""Check the published media against the contract: films, GIFs, poster and the recorded takes behind them.

    python tools/media/verify.py                      # website/public/media and docs/images
    python tools/media/verify.py --films out/media/film/v0 --skip-gifs
"""
from pathlib import Path
import argparse, hashlib, json, re, subprocess, sys
from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
import capture
import film

ROOT = Path(__file__).resolve().parents[2]
FILM_MIB = 40
LUFS, LUFS_TOLERANCE, TRUE_PEAK = -14.0, 1.0, -1.5  # streaming-safe true peak after AAC


def probe(path):
    info = json.loads(subprocess.check_output(["ffprobe", "-v", "error", "-count_frames", "-show_streams", "-show_format", "-of", "json", str(path)]))
    video = next(s for s in info["streams"] if s["codec_type"] == "video")
    audio = next((s for s in info["streams"] if s["codec_type"] == "audio"), None)
    return info, video, audio


def loudness(path):
    text = subprocess.run(["ffmpeg", "-hide_banner", "-i", str(path), "-af", "loudnorm=I=-14:TP=-1.5:LRA=11:print_format=json", "-f", "null", "-"],
                          capture_output=True, text=True, check=True).stderr
    return json.loads(re.search(r"\{\s*\"input_i\"[\s\S]*?\}", text).group())


def check_film(path):
    info, video, audio = probe(path)
    seconds = float(info["format"]["duration"])
    assert (video["width"], video["height"], video["r_frame_rate"]) == (1920, 1080, "60/1"), (path.name, video)
    assert abs(seconds - film.TOTAL) < 0.6, (path.name, seconds)
    assert audio and audio["channels"] == 2 and audio["sample_rate"] == "48000", path.name
    size = path.stat().st_size
    assert size <= FILM_MIB * 1024 ** 2, f"{path.name} is {size / 1024 ** 2:.1f} MiB, over {FILM_MIB}"
    stats = loudness(path)
    assert abs(float(stats["input_i"]) - LUFS) <= LUFS_TOLERANCE and float(stats["input_tp"]) <= TRUE_PEAK, (path.name, stats)
    return {"file": path.name, "seconds": round(seconds, 2), "mib": round(size / 1024 ** 2, 1), "lufs": float(stats["input_i"]),
            "true_peak_dbtp": float(stats["input_tp"]), "frames": int(video["nb_read_frames"]), "sha256": hashlib.sha256(path.read_bytes()).hexdigest()}


def check_gif(path):
    with Image.open(path) as image:
        assert image.size == (960, 540), (path.name, image.size)
        assert path.stat().st_size <= 2 * 1024 ** 2, path.name
        durations = []
        for i in range(image.n_frames):
            image.seek(i)
            durations.append(image.info.get("duration", 0))
    seconds = sum(durations) / 1000
    assert 6 <= seconds <= 8.1, (path.name, seconds)
    return {"file": path.name, "bytes": path.stat().st_size, "frames": len(durations), "seconds": round(seconds, 2)}


def check_captions():
    """Both languages must cover the same keys; report the longest line so a text overflow is caught early."""
    report = {}
    keys = None
    for lang in ("ja", "en"):
        caps = json.loads((Path(__file__).parent / f"captions.{lang}.json").read_text(encoding="utf-8"))
        keys = keys or set(caps)
        assert set(caps) == keys, f"captions differ between languages: {set(caps) ^ keys}"
        report[lang] = {"entries": len(caps), "longest_title": max(len(c["title"]) for c in caps.values()), "longest_sub": max(len(c["sub"]) for c in caps.values())}
    used = {cap["key"] for shot in film.SPEC["shots"] for cap in shot.get("caps", [])} | {"outro-1", "outro-2", "outro-3"}
    missing = used - keys
    assert not missing, f"caption keys used but not defined: {sorted(missing)}"
    return report


def check_narration(films):
    """Every line lies inside its shot, does not run into the next one, is audible, and has its subtitle."""
    shots = {s["id"]: (film.start_of(s), film.start_of(s) + film.duration_of(s)) for s in film.SPEC["shots"]}
    report = {}
    for lang in ("ja", "en"):
        lines, spoken_until = film.narration(lang), 0.0
        for line in lines:
            start, end = shots[line["shot"]]
            assert start <= line["at"] and line["at"] + line["dur"] <= end, f"{lang} {line['id']} leaves its shot"
            assert line["at"] >= spoken_until, f"{lang} {line['id']} overlaps the line before"
            assert line["speed"] <= 1.4, f"{lang} {line['id']} is spoken at {line['speed']}x"
            level = subprocess.run(["ffmpeg", "-hide_banner", "-i", line["path"], "-af", "volumedetect", "-f", "null", "-"],
                                   capture_output=True, text=True, check=True).stderr
            assert float(re.search(r"mean_volume: (\S+) dB", level).group(1)) > -45, f"{lang} {line['id']} is silent"
            spoken_until = line["at"] + line["dur"]
        subtitles = (films / film.SUBTITLE_NAME.format(lang=lang)).read_text(encoding="utf-8")
        assert all(line["text"] in subtitles for line in lines), f"{lang} subtitles miss a line"
        report[lang] = {"lines": len(lines), "fastest": max(line["speed"] for line in lines)}
    assert report["ja"]["lines"] == report["en"]["lines"]
    return report


def check_pictures(path):
    """No frame of the film may be empty: samples two frames a second and reports the darkest ones between the fades."""
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", str(path), "-vf", "fps=2,scale=160:90,format=gray", "-f", "rawvideo", "-"],
                         capture_output=True, check=True).stdout
    frames = [raw[i:i + 14400] for i in range(0, len(raw) - 14399, 14400)]
    spread = [max(f) - min(f) for f in frames[2:-3]]
    assert min(spread) > 40, f"{path.name}: an empty picture near {(spread.index(min(spread)) + 2) / 2:.1f}s"
    return {"file": path.name, "samples": len(frames), "least_contrast": min(spread)}


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--films", type=Path, default=ROOT / "website/public/media")
    parser.add_argument("--skip-gifs", action="store_true")
    args = parser.parse_args()
    report = {"captions": check_captions(), "films": [], "gifs": []}
    for lang in ("ja", "en"):
        report["films"].append(check_film(args.films / film.FILM_NAME.format(lang=lang)))
        report.setdefault("pictures", []).append(check_pictures(args.films / film.FILM_NAME.format(lang=lang)))
    report["narration"] = check_narration(args.films)
    if not args.skip_gifs:
        for take, (_, stem) in capture.TAKES.items():
            if stem:
                report["gifs"].append(check_gif(ROOT / "docs/images" / f"{stem}.gif"))
    poster = args.films / film.POSTER_NAME
    if poster.exists():
        assert Image.open(poster).size == (1920, 1080)
    out = ROOT / "out/media/media-validation.json"
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(report, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(json.dumps(report, indent=2, ensure_ascii=False))
    print("PASS")


if __name__ == "__main__":
    main()
