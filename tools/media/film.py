#!/usr/bin/env python3
"""Compose the ImKit film (1080p60, Japanese and English) from the recorded Gallery takes.

Every screen in the film is a take from capture.py. Blender places the takes in space (stage.py), this script draws the words
over them, and music.py and narration.py supply the sound. The 3D pictures carry no text, so both languages share them.

    python tools/media/film.py --status        # what is stale
    python tools/media/film.py --preview       # one 3D frame every second, then a contact sheet (minutes, not an hour)
    python tools/media/film.py                 # draw what is stale, mix the sound, write both films
    python tools/media/film.py --audio-only    # keep the pictures, mix the sound again
"""
from __future__ import annotations

from concurrent.futures import ProcessPoolExecutor, ThreadPoolExecutor
from pathlib import Path
import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

sys.path.insert(0, str(Path(__file__).resolve().parent))
import music

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
NATIVE = ROOT / "out/media/native"
TTS = ROOT / "out/media/tts"
WORK = ROOT / "out/media/film"
STAGE = WORK / "stage"
CLIPS = WORK / "clips"
CACHE = WORK / "cache"
SPEC = json.loads((HERE / "film.json").read_text(encoding="utf-8"))
ENGINE_REV = 5
CHUNK_FRAMES = 360  # Of the finished film.
STAGE_FRAMES = 150  # Of one Blender run.
FILM_NAME = "imkit-film-{lang}.mp4"
SUBTITLE_NAME = "imkit-film-{lang}.vtt"
POSTER_NAME = "imkit-poster.jpg"
W, H = SPEC["size"]
FPS = SPEC["fps"]
BEAT = 60.0 / SPEC["bpm"]
BAR = 4 * BEAT
TOTAL = SPEC["bars"] * BAR
AUDIO_BITRATE = "256k"
WHITE, MUTED = (244, 247, 250), (178, 189, 202)


def blender() -> str:
    found = os.environ.get("IMKIT_BLENDER") or shutil.which("blender")
    if not found:
        versions = sorted(Path(r"C:\Program Files\Blender Foundation").glob("Blender 5.*/blender.exe"))
        found = str(versions[-1]) if versions else None
    if not found:
        raise RuntimeError("Blender 5 is needed for the 3D shots; set IMKIT_BLENDER to its executable")
    return found


def clamp01(x):
    return max(0.0, min(1.0, x))


def ease(x):
    u = clamp01(x)
    return u * u * (3 - 2 * u)


def ease_out(x):
    return 1 - (1 - clamp01(x)) ** 3


def start_of(shot):
    return (shot["at"] - 1) * BAR


def duration_of(shot):
    return shot["bars"] * BAR


def frames_of(shot):
    return round(duration_of(shot) * FPS)


def color_of(shot):
    color = SPEC["chapters"][0]["color"]
    for chapter in SPEC["chapters"]:
        if shot["at"] >= chapter["first"]:
            color = chapter["color"]
    return tuple(color)


def digest(*parts) -> str:
    return hashlib.sha256(json.dumps(parts, sort_keys=True, default=str).encode()).hexdigest()[:16]


_PIXELS: dict[str, str] = {}


def take_hash(take: str) -> str:
    """The hash of the decoded frames that capture.py stored."""
    if not _PIXELS:
        _PIXELS.update({e["take"]: e["pixels"] for e in json.loads((NATIVE / "takes.json").read_text())})
    return _PIXELS[take]


# --------------------------------------------------------------------------------------------------- 3D shots
def clip_path(source: dict, frames: int) -> Path:
    return CLIPS / f"{source['take']}-{digest(take_hash(source['take']), source['in'], source['speed'], frames)}.mp4"


def cut_clip(source: dict, frames: int) -> Path:
    """A piece of a take at the speed the shot wants, frame for frame, in a form Blender seeks quickly."""
    path = clip_path(source, frames)
    if not path.is_file():
        path.parent.mkdir(parents=True, exist_ok=True)
        part = path.with_suffix(".part.mp4")
        subprocess.run(
            ["ffmpeg", "-y", "-v", "error", "-ss", f"{source['in']:.4f}", "-i", str(NATIVE / f"{source['take']}.mkv"), "-vf",
             f"setpts=PTS/{source['speed']},fps={FPS},tpad=stop=-1:stop_mode=clone,scale=out_color_matrix=bt709:out_range=tv,format=yuv444p",
             "-frames:v", str(frames), "-c:v", "libx264", "-preset", "veryfast", "-crf", "6", "-g", "12", "-colorspace", "bt709",
             "-color_primaries", "bt709", "-color_trc", "bt709", str(part)], check=True)
        part.replace(path)
    return path


def stage_job(shot: dict) -> dict:
    layouts = {}
    if shot.get("layout"):
        layouts[shot["layout"]] = json.loads((NATIVE / f"{shot['layout']}.layout.json").read_text())
    names = [f"s{i}" for i in range(len(shot["sources"]))]
    scene = {k: v for k, v in shot.items() if k not in {"caps", "sources", "kind", "at", "bars", "id"}}
    return {"shot": {**scene, "seconds": duration_of(shot), "clips": names}, "fps": FPS, "size": [W, H], "color": list(color_of(shot)),
            "beat": BEAT, "layouts": layouts}


def stage_chunks(shot: dict) -> list[tuple[int, int, Path]]:
    job, frames = stage_job(shot), frames_of(shot)
    key = digest(job, [clip_path(s, frames).name for s in shot["sources"]], hashlib.sha256((HERE / "stage.py").read_bytes()).hexdigest())
    return [(a, min(frames, a + STAGE_FRAMES), STAGE / shot["id"] / f"{a:05d}-{key}.mkv") for a in range(0, frames, STAGE_FRAMES)]


def run_stage(shot: dict, first: int, last: int, folder: Path, step: int = 1) -> None:
    frames = frames_of(shot)
    job = stage_job(shot)
    job["clips"] = {f"s{i}": {"path": str(cut_clip(s, frames)), "frames": frames} for i, s in enumerate(shot["sources"])}
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    job.update(first=first, last=last, step=step, out=str(folder))
    (folder / "job.json").write_text(json.dumps(job), encoding="utf-8")
    run = subprocess.run([blender(), "-b", "--factory-startup", "-P", str(HERE / "stage.py"), "--", str(folder / "job.json")],
                         capture_output=True, text=True, encoding="utf-8", errors="replace")
    if "STAGE DONE" not in run.stdout:
        raise RuntimeError(f"Blender failed on {shot['id']} {first}-{last}:\n" + "\n".join((run.stdout + run.stderr).splitlines()[-25:]))


def draw_stage(task) -> str:
    shot, first, last, path = task
    folder = path.with_suffix("")
    run_stage(shot, first, last, folder)
    part = path.with_suffix(".part.mkv")
    subprocess.run(["ffmpeg", "-y", "-v", "error", "-framerate", str(FPS), "-start_number", str(first), "-i", str(folder / "%05d.png"),
                    "-vf", "scale=out_color_matrix=bt709:out_range=tv,format=yuv444p", "-c:v", "libx264", "-preset", "veryfast", "-crf", "9",
                    "-g", "30", "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709", str(part)], check=True)
    part.replace(path)
    shutil.rmtree(folder, ignore_errors=True)
    return f"{shot['id']} {first}-{last}"


def stage_shots() -> list[dict]:
    return [s for s in SPEC["shots"] if s["kind"] == "stage"]


def draw_stages(workers: int) -> None:
    tasks = [(shot, a, b, path) for shot in stage_shots() for a, b, path in stage_chunks(shot) if not path.is_file()]
    if not tasks:
        return
    sources = {clip_path(s, frames_of(shot)): (s, frames_of(shot)) for shot in {t[0]["id"]: t[0] for t in tasks}.values() for s in shot["sources"]}
    with ThreadPoolExecutor(4) as pool:
        list(pool.map(lambda job: cut_clip(*job), sources.values()))
    with ThreadPoolExecutor(workers) as pool:  # Blender does the work in its own processes.
        for done, name in enumerate(pool.map(draw_stage, tasks), 1):
            print(f"  3D {done}/{len(tasks)}: {name}", flush=True)
    for shot in stage_shots():
        keep = {path for _, _, path in stage_chunks(shot)}
        for path in (STAGE / shot["id"]).glob("*.mkv"):
            if path not in keep:
                path.unlink()


# --------------------------------------------------------------------------------------------------- reading and drawing
class VideoReader:
    """Frames of a video in order; starts again only for a jump."""

    def __init__(self, path: Path):
        self.path, self.proc, self.index, self.image = path, None, -1, None

    def close(self):
        if self.proc:
            self.proc.stdout.close()
            self.proc.terminate()
            self.proc.wait()
            self.proc = None

    def frame(self, target: int) -> Image.Image:
        if self.image is not None and target == self.index:
            return self.image
        if self.proc is None or target < self.index or target - self.index > 90:
            self.close()
            self.proc = subprocess.Popen(["ffmpeg", "-v", "error", "-threads", "1", "-ss", f"{max(0, target - .25) / FPS:.6f}", "-i", str(self.path),
                                          "-f", "rawvideo", "-pix_fmt", "rgb24", "pipe:1"], stdout=subprocess.PIPE)
            self.index = target - 1
        while self.index < target:
            raw = self.proc.stdout.read(W * H * 3)
            if len(raw) != W * H * 3:
                if self.image is None:
                    raise RuntimeError(f"short read from {self.path.name} at frame {target}")
                return self.image
            self.image = Image.frombytes("RGB", (W, H), raw)
            self.index += 1
        return self.image


FONTS: dict[tuple, ImageFont.FreeTypeFont] = {}


def font(lang: str, size: int, bold: bool) -> ImageFont.FreeTypeFont:
    key = (lang, int(size), bold)
    if key not in FONTS:
        name = "NotoSansJP-Regular.otf" if lang == "ja" else "Inter-SemiBold.ttf" if bold else "Inter-Regular.ttf"
        FONTS[key] = ImageFont.truetype(str(ROOT / "assets/fonts" / name), int(size))
    return FONTS[key]


def text(im, xy, s, lang, size, color=WHITE, bold=False, alpha=1.0, max_width=None) -> float:
    """Draws one line and returns its width; shrinks it to `max_width`."""
    if not s or alpha <= 0.01:
        return 0.0
    f = font(lang, size, bold)
    while max_width and f.getlength(s) > max_width and size > 14:
        size -= 1
        f = font(lang, size, bold)
    stroke = 1 if bold and lang == "ja" else 0
    box = f.getbbox(s, stroke_width=stroke)
    mask = Image.new("L", (box[2] - box[0] + 4, box[3] - box[1] + 4), 0)
    level = int(255 * clamp01(alpha))
    ImageDraw.Draw(mask).text((2 - box[0], 2 - box[1]), s, font=f, fill=level, stroke_width=stroke, stroke_fill=level)
    im.paste(Image.new("RGB", mask.size, color), (int(xy[0] + box[0] - 2), int(xy[1] + box[1] - 2)), mask)
    return f.getlength(s)


CODE = [
    ("CMakeLists.txt", ["set(IMKIT_IMGUI_TARGET host_imgui)", "add_subdirectory(external/imgui-modern-kit)",
                        "target_link_libraries(your_app PRIVATE imkit::imkit)"]),
    ("main.cpp", ["auto theme = imkit::MakeTheme(imkit::ThemePreset::Graphite);", "imkit::ApplyTheme(theme);  // before ImGui::NewFrame()",
                  "ImGui::Button(\"Apply\");  // your calls stay as they are"]),
]


class Film:
    def __init__(self, lang: str):
        self.lang = lang
        self.caps = json.loads((HERE / f"captions.{lang}.json").read_text(encoding="utf-8"))
        self.readers: dict[Path, VideoReader] = {}
        yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
        r = np.hypot((xx - W / 2) / (W / 2), (yy - H / 2) / (H / 2))
        self.vignette = Image.fromarray((np.clip((r - 0.78) / 0.75, 0, 1) ** 1.6 * 150).astype(np.uint8))
        scrim = np.clip((yy - (H - 330)) / 330, 0, 1) ** 0.8 * 235
        self.scrim = Image.fromarray(scrim.astype(np.uint8))
        side = np.clip(1 - xx / 1250, 0, 1) ** 0.7 * 215
        self.side = {"left": Image.fromarray(side.astype(np.uint8)), "right": Image.fromarray(side[:, ::-1].astype(np.uint8))}
        self.dark = Image.new("RGB", (W, H), (5, 7, 11))

    def close(self):
        for reader in self.readers.values():
            reader.close()

    def read(self, path: Path, index: int) -> Image.Image:
        if path not in self.readers:
            for old in list(self.readers):  # Shots are drawn in order, so an old chunk is not needed again.
                if old.parent != path.parent:
                    self.readers.pop(old).close()
            self.readers[path] = VideoReader(path)
        return self.readers[path].frame(index)

    def stage(self, shot: dict, local: int) -> Image.Image:
        for first, last, path in stage_chunks(shot):
            if first <= local < last:
                return self.read(path, local - first).copy()
        raise IndexError(shot["id"])

    def shade(self, im, mask, alpha):
        im.paste(self.dark, (0, 0), mask.point(lambda v: int(v * alpha)) if alpha < 0.995 else mask)

    def caption(self, im, cap, local, color):
        words, t = self.caps[cap["key"]], local - cap["t"]
        a = min(ease(t / 0.4), ease((cap["d"] - t) / 0.35))
        if a <= 0.01:
            return
        rise = int(16 * (1 - ease_out(t / 0.5)))
        if cap.get("style") == "title":
            self.shade(im, self.side["right"], a)
            text(im, (1010, 385 + rise), words["title"], "en", 160, WHITE, True, a, W - 1080)
            text(im, (1018, 590 + rise), words["sub"], self.lang, 36, color, False, a, W - 1090)
            return
        self.shade(im, self.scrim, a)
        ImageDraw.Draw(im).rounded_rectangle((96, 932 + rise, 102, 1016 + rise), 3, fill=tuple(int(c * a + 8 * (1 - a)) for c in color))
        text(im, (126, 918 + rise), words["title"], self.lang, 48, WHITE, True, a, W - 260)
        text(im, (127, 984 + rise), words["sub"], self.lang, 28, MUTED, False, a, W - 260)

    def outro(self, im, local, color):
        self.shade(im, self.side["left"], ease(local / 0.6))
        for _ in range(2):  # The credits must stay readable whatever drifts behind them.
            self.shade(im, self.scrim, ease(local / 0.6))
        for key, delay, rows in [("outro-1", 0.3, (220, 160, 42)), ("outro-2", 0.9, (580, 52, 34)), ("outro-3", 1.5, (886, 36, 28))]:
            words, a, x = self.caps[key], ease((local - delay) / 0.6), 130 - int(30 * (1 - ease_out((local - delay) / 0.7)))
            y, big, small = rows
            text(im, (x, y), words["title"], "en" if key == "outro-1" else self.lang, big, WHITE, True, a, 1050)
            text(im, (x + 4, y + int(big * 1.5)), words["sub"], self.lang, small, color if key != "outro-3" else (214, 222, 230), False, a, 1500)

    def code(self, shot, local, color) -> Image.Image:
        """Three lines of CMake, three of C++, and what they do to the interface beside them."""
        im = Image.new("RGB", (W, H), (7, 10, 15))
        glow = Image.new("L", (W, H), 0)
        ImageDraw.Draw(glow).ellipse((1050, -260, 2250, 900), fill=70)
        im.paste(Image.new("RGB", (W, H), color), (0, 0), glow.resize((240, 135)).filter(ImageFilter.GaussianBlur(26)).resize((W, H)))
        inset = shot["inset"]
        source = self.read(NATIVE / f"{inset['take']}.mkv", int((inset["in"] + local * inset["speed"]) * FPS))
        u = ease_out(local / 0.8)
        size = (900, 507)
        picture = source.crop((990, 20, 1886, 525)).resize(size, Image.LANCZOS)
        mask = Image.new("L", size, 0)
        ImageDraw.Draw(mask).rounded_rectangle((0, 0, size[0] - 1, size[1] - 1), 22, fill=int(255 * u))
        x, y = 960 + int(90 * (1 - u)), 250
        im.paste(picture, (x, y), mask)
        draw = ImageDraw.Draw(im)
        draw.rounded_rectangle((x, y, x + size[0], y + size[1]), 22, outline=tuple(int(c * 0.6) for c in color), width=2)
        second = duration_of(shot) * 0.46
        for block, (name, lines) in enumerate(CODE):
            began = local - (0.4 if block == 0 else second)
            if began < 0:
                continue
            top = 190 + block * 345
            a = ease(began / 0.3)
            draw.rounded_rectangle((70, top, 910, top + 300), 20, fill=(14, 19, 27), outline=tuple(int(c * 0.45 * a) for c in color), width=2)
            text(im, (104, top + 22), name, "en", 24, color, True, a)
            shown = int(began * 62)
            for row, line in enumerate(lines):
                visible = line[: max(0, shown)]
                shown -= len(line)
                body, mark, note = visible.partition("  //")
                width = text(im, (104, top + 86 + row * 62), body, "en", 26, WHITE, False, 1.0)
                text(im, (104 + width, top + 86 + row * 62), mark + note, "en", 26, (128, 150, 168))
        return im

    def frame(self, i: int) -> Image.Image:
        t = i / FPS
        shot = next((s for s in SPEC["shots"] if start_of(s) <= t + 1e-6 < start_of(s) + duration_of(s)), SPEC["shots"][-1])
        first = round(start_of(shot) * FPS)
        local, color = (i - first) / FPS, color_of(shot)
        im = self.stage(shot, min(i - first, frames_of(shot) - 1)) if shot["kind"] == "stage" else self.code(shot, local, color)
        im.paste(self.dark, (0, 0), self.vignette)
        for cap in shot.get("caps", []):
            if cap["t"] <= local < cap["t"] + cap["d"]:
                self.caption(im, cap, local, color)
        if shot.get("end"):
            self.outro(im, local, color)
        else:
            ImageDraw.Draw(im).rectangle((0, H - 4, int(W * t / TOTAL), H), fill=color)
        # Open and close the film on black, and soften each cut with four frames of light.
        dim = min(ease(t / 0.5), ease((TOTAL - t) / 1.0))
        if dim < 0.999:
            im = Image.blend(Image.new("RGB", (W, H)), im, dim)
        if first and i - first < 5:
            im = Image.blend(im, Image.new("RGB", (W, H), color), 0.07 * (1 - (i - first) / 5))
        return im


# --------------------------------------------------------------------------------------------------- film chunks
def draw_chunk(job) -> str:
    lang, first, last, path = job
    film, part = Film(lang), path.with_suffix(".part.mkv")
    proc = subprocess.Popen(["ffmpeg", "-y", "-v", "error", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{W}x{H}", "-r", str(FPS), "-i", "pipe:0",
                             "-vf", "scale=out_color_matrix=bt709:out_range=tv,format=yuv420p", "-c:v", "libx264", "-threads", "2", "-preset", "veryfast",
                             "-crf", "10", "-g", str(FPS), "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709", str(part)], stdin=subprocess.PIPE)
    try:
        for i in range(first, last):
            proc.stdin.write(film.frame(i).tobytes())
    finally:
        proc.stdin.close()
        film.close()
    if proc.wait():
        raise RuntimeError(f"chunk {first}-{last} failed")
    part.replace(path)
    return str(path)


def chunk_plan(lang: str, force: bool = False) -> list[tuple[int, int, Path, bool]]:
    captions = json.loads((HERE / f"captions.{lang}.json").read_text(encoding="utf-8"))
    folder, frames, plan = CACHE / lang, round(TOTAL * FPS), []
    folder.mkdir(parents=True, exist_ok=True)
    for first in range(0, frames, CHUNK_FRAMES):
        last = min(frames, first + CHUNK_FRAMES)
        shots = [s for s in SPEC["shots"] if start_of(s) * FPS < last and (start_of(s) + duration_of(s)) * FPS > first]
        parts = [[p.name for _, _, p in stage_chunks(s)] if s["kind"] == "stage" else take_hash(s["inset"]["take"]) for s in shots]
        words = {k: v for k, v in captions.items() if any(k == c["key"] for s in shots for c in s.get("caps", [])) or (k.startswith("outro") and any(s.get("end") for s in shots))}
        key = digest(ENGINE_REV, lang, first, last, shots, [color_of(s) for s in shots], parts, words, TOTAL)
        path = folder / f"{first:06d}-{key}.mkv"
        plan.append((first, last, path, path.is_file() and not force))
    return plan


# --------------------------------------------------------------------------------------------------- sound
def click_times() -> list[float]:
    """When the pointer presses in the shots that show one recording."""
    times = []
    for shot in SPEC["shots"]:
        if shot["kind"] != "stage" or shot["scene"] not in {"hero", "explode"}:
            continue
        source, down = shot["sources"][0], False
        for line in (NATIVE / f"{source['take']}.mkv.jsonl").read_text().splitlines():
            if '"time"' not in line:
                continue
            event = json.loads(line)
            local = (event["time"] - source["in"]) / source["speed"]
            if event["down"] and not down and 0 <= local < duration_of(shot):
                times.append(start_of(shot) + local)
            down = event["down"]
    return times


def loudnorm(wav: Path) -> str:
    base = "loudnorm=I=-14:TP=-2.5:LRA=11"
    report = subprocess.run(["ffmpeg", "-hide_banner", "-i", str(wav), "-af", base + ":print_format=json", "-f", "null", "-"],
                            capture_output=True, text=True, check=True).stderr
    stats = json.loads(re.search(r"\{\s*\"input_i\"[\s\S]*?\}", report).group())
    names = [("measured_I", "input_i"), ("measured_TP", "input_tp"), ("measured_LRA", "input_lra"), ("measured_thresh", "input_thresh"), ("offset", "target_offset")]
    return base + ":linear=true:" + ":".join(f"{a}={stats[b]}" for a, b in names) + ",alimiter=limit=0.66:level=0"


def narration(lang: str) -> list[dict]:
    path = TTS / lang / "manifest.json"
    if not path.is_file():
        raise RuntimeError(f"No {lang} narration; run tools/media/narration.py")
    return json.loads(path.read_text(encoding="utf-8"))


def mix(lang: str) -> Path:
    wav, score = WORK / f"score-{lang}.wav", WORK / f"score-{digest(hashlib.sha256((HERE / 'music.py').read_bytes()).hexdigest(), SPEC['bpm'], SPEC['bars'])}.wav"
    if not score.is_file():
        for old in WORK.glob("score-*.wav"):
            if len(old.stem) == 22:
                old.unlink()
        music.render_score(score, SPEC["bpm"], SPEC["bars"], (), ())
    flip = next((start_of(s) + s["flip"][0] - 0.1 for s in SPEC["shots"] if "flip" in s), None)
    music.mix_film(wav, score, SPEC["bpm"], SPEC["bars"], narration(lang), [start_of(s) for s in SPEC["shots"][1:]], click_times(), [flip] if flip else [])
    return wav


def write_subtitles(lang: str, path: Path) -> None:
    def stamp(t):
        return f"{int(t // 3600):02d}:{int(t // 60) % 60:02d}:{t % 60:06.3f}"
    rows = [f"{stamp(e['at'])} --> {stamp(e['at'] + e['dur'] + 0.25)}\n{e['text']}" for e in narration(lang)]
    path.write_text("WEBVTT\n\n" + "\n\n".join(rows) + "\n", encoding="utf-8", newline="\n")


# --------------------------------------------------------------------------------------------------- output
def build(lang: str, out: Path, workers: int, force: bool) -> None:
    plan = chunk_plan(lang, force)
    jobs = [(lang, a, b, path) for a, b, path, cached in plan if not cached]
    with ProcessPoolExecutor(workers) as pool:
        for done, _ in enumerate(pool.map(draw_chunk, jobs), 1):
            print(f"  [{lang}] film {done}/{len(jobs)}", flush=True)
    keep = {path for _, _, path, _ in plan}
    for stale in (CACHE / lang).glob("*.mkv"):
        if stale not in keep:
            stale.unlink()
    listing = WORK / f"{lang}-chunks.txt"
    listing.write_text("".join(f"file '{path.as_posix()}'\n" for _, _, path, _ in plan), encoding="utf-8")
    wav = mix(lang)
    subprocess.run(["ffmpeg", "-y", "-v", "error", "-f", "concat", "-safe", "0", "-i", str(listing), "-i", str(wav), "-af", loudnorm(wav), "-c:a", "aac",
                    "-b:a", AUDIO_BITRATE, "-ar", "48000", "-shortest", "-c:v", "libx264", "-preset", "slow", "-aq-mode", "3", "-crf", str(SPEC["crf"]), "-maxrate", "9000k",
                    "-bufsize", "18000k", "-pix_fmt", "yuv420p", "-r", str(FPS), "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709",
                    "-movflags", "+faststart", str(out)], check=True)


def remux(lang: str, out: Path) -> None:
    wav, part = mix(lang), out.with_suffix(".tmp.mp4")
    subprocess.run(["ffmpeg", "-y", "-v", "error", "-i", str(out), "-i", str(wav), "-map", "0:v", "-map", "1:a", "-c:v", "copy", "-af", loudnorm(wav), "-c:a", "aac",
                    "-b:a", AUDIO_BITRATE, "-ar", "48000", "-shortest", "-movflags", "+faststart", str(part)], check=True)
    part.replace(out)


def write_provenance(folder: Path) -> None:
    books = {lang: json.loads((HERE / f"narration.{lang}.json").read_text(encoding="utf-8")) for lang in ("ja", "en")}
    record = {
        "edition": SPEC["edition"],
        "license": "Pictures and music: MIT. The narration is not covered by the MIT license; see narration.",
        "duration": round(TOTAL), "fps": FPS, "resolution": [W, H], "languages": ["ja", "en"], "shots": len(SPEC["shots"]),
        "music": {"title": "ImKit original score", "source": "tools/media/music.py (synthesized with numpy)", "bpm": SPEC["bpm"], "bars": SPEC["bars"], "license": "MIT"},
        "narration": {
            "ja": {"credit": books["ja"]["credit"], "engine": "VOICEVOX Engine 0.27.0", "terms": ["https://voicevox.hiroshiba.jp/term/", "https://zunko.jp/con_ongen_kiyaku.html"],
                   "note": "Synthesized speech. Reuse of the voice track is subject to these terms and needs the credit."},
            "en": {"credit": books["en"]["credit"], "engine": "Kokoro-82M v1.0", "license": "Apache-2.0", "note": "Synthesized speech."},
            "lines_per_language": len(books["ja"]["lines"]),
        },
        "fonts": "Inter and Noto Sans JP (SIL OFL), rasterized only",
        "visuals": "Every interface is recorded from the native Gallery and Node Editor back buffers through public Dear ImGui input, then placed in 3D with Blender (EEVEE).",
        "scripts": [f"tools/media/{name}.py" for name in ("capture", "stage", "film", "narration", "music")],
        "validate": "tools/media/verify.py",
        "sha256": {lang: hashlib.sha256((folder / FILM_NAME.format(lang=lang)).read_bytes()).hexdigest() for lang in ("ja", "en")},
    }
    (folder / "provenance.json").write_text(json.dumps(record, indent=2, ensure_ascii=False) + "\n", encoding="utf-8", newline="\n")


def preview(ids: list[str], workers: int, step: int) -> None:
    """Sparse 3D frames of whole shots with their captions on top, on one sheet per shot."""
    shots = [s for s in stage_shots() if not ids or s["id"] in ids]
    sources = {clip_path(s, frames_of(shot)): (s, frames_of(shot)) for shot in shots for s in shot["sources"]}
    with ThreadPoolExecutor(4) as pool:
        list(pool.map(lambda job: cut_clip(*job), sources.values()))
    with ThreadPoolExecutor(workers) as pool:
        list(pool.map(lambda s: run_stage(s, 0, frames_of(s), WORK / "preview" / s["id"], step), shots))
    film = Film("ja")
    for shot in shots:
        pictures = sorted((WORK / "preview" / shot["id"]).glob("*.png"))
        rows = (len(pictures) + 3) // 4
        sheet = Image.new("RGB", (1920, rows * 270))
        for k, path in enumerate(pictures):
            film.stage = lambda *_, p=path: Image.open(p).convert("RGB")
            sheet.paste(film.frame(round(start_of(shot) * FPS) + int(path.stem)).resize((480, 270), Image.LANCZOS), ((k % 4) * 480, k // 4 * 270))
        sheet.save(WORK / f"preview-{shot['id']}.jpg", quality=92)
        print("wrote", WORK / f"preview-{shot['id']}.jpg")
    film.close()


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--lang", choices=["ja", "en", "both"], default="both")
    parser.add_argument("--status", action="store_true")
    parser.add_argument("--preview", nargs="*", metavar="shot", help="sparse frames of all shots, or of the named ones")
    parser.add_argument("--step", type=int, default=75, help="frames between two preview pictures")
    parser.add_argument("--stage-only", action="store_true", help="draw the 3D shots and stop")
    parser.add_argument("--audio-only", action="store_true")
    parser.add_argument("--force", action="store_true", help="draw the words again; the 3D shots stay cached")
    parser.add_argument("--workers", type=int, default=6)
    parser.add_argument("--blenders", type=int, default=3, help="Blender processes at the same time")
    parser.add_argument("--output-dir", type=Path, default=ROOT / "website/public/media")
    args = parser.parse_args()
    langs = ["ja", "en"] if args.lang == "both" else [args.lang]
    WORK.mkdir(parents=True, exist_ok=True)
    if args.preview is not None:
        return preview(args.preview, args.blenders, args.step)
    if args.status:
        chunks = [path.is_file() for shot in stage_shots() for _, _, path in stage_chunks(shot)]
        print(f"3D: {sum(chunks)} of {len(chunks)} pieces ready")
        for lang in langs:
            plan = chunk_plan(lang, args.force)
            print(f"[{lang}] {sum(c for *_, c in plan)} of {len(plan)} chunks ready")
        return None
    if not args.audio_only:
        draw_stages(args.blenders)
        if args.stage_only:
            return None
    args.output_dir.mkdir(parents=True, exist_ok=True)
    for lang in langs:
        out = args.output_dir / FILM_NAME.format(lang=lang)
        remux(lang, out) if args.audio_only else build(lang, out, args.workers, args.force)
        write_subtitles(lang, args.output_dir / SUBTITLE_NAME.format(lang=lang))
        print("wrote", out, f"{out.stat().st_size / 1024 ** 2:.1f} MiB")
    if len(langs) == 2:
        if not args.audio_only:
            poster = Film("en")
            poster.frame(int(SPEC["posterSeconds"] * FPS)).save(args.output_dir / POSTER_NAME, quality=92)
            poster.close()
        write_provenance(args.output_dir)
    return None


if __name__ == "__main__":
    main()
