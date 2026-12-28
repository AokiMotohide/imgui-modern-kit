#!/usr/bin/env python3
"""Speak the narration of the film on this machine: VOICEVOX for Japanese, Kokoro-82M for English.

    python tools/media/narration.py            # both languages; only lines whose text or voice changed
    python tools/media/narration.py --lang ja

narration.{ja,en}.json hold the lines. A line belongs to a shot of film.json and starts `at` seconds after it; it must end
before the shot does, and is spoken a little faster when it would not. "say" replaces words for the voice only.

The engines are not part of the repository. They are looked up in out/media/tts (see README.md in this folder):
    voicevox/windows-cpu/run.exe                       VOICEVOX Engine; each voice has its own terms and needs its credit
    dl-kokoro/kokoro-v1.0.onnx, voices-v1.0.bin        Kokoro-82M, Apache License 2.0
    venv/Scripts/python.exe                            a Python environment with kokoro-onnx and soundfile
"""
from __future__ import annotations

from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import argparse
import hashlib
import io
import json
import subprocess
import sys
import time
import urllib.parse
import urllib.request
import wave

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
TTS = ROOT / "out/media/tts"
PORT = 50121  # Not the default, so a VOICEVOX the user has open is left alone.
TAIL = 0.35  # Seconds of silence kept between a line and the end of its shot.
FASTEST = 1.4

KOKORO = """
import json, sys
import soundfile
from kokoro_onnx import Kokoro
job = json.load(sys.stdin)
voice = Kokoro(job["model"], job["voices"])
for line in job["lines"]:
    samples, rate = voice.create(line["say"], voice=job["speaker"], speed=line["speed"], lang=job["style"])
    soundfile.write(line["path"], samples, rate, subtype="PCM_16")
"""


def spoken(text: str, say: dict[str, str]) -> str:
    for word in sorted(say, key=len, reverse=True):
        text = text.replace(word, say[word])
    return text


def seconds(path: Path) -> float:
    with wave.open(str(path), "rb") as f:
        return f.getnframes() / f.getframerate()


def windows() -> dict[str, tuple[float, float]]:
    """Shot id -> (start, length) in seconds."""
    spec = json.loads((HERE / "film.json").read_text(encoding="utf-8"))
    bar = 240.0 / spec["bpm"]
    return {s["id"]: ((s["at"] - 1) * bar, s["bars"] * bar) for s in spec["shots"]}


class Voicevox:
    def __init__(self, book: dict):
        exe = TTS / "voicevox/windows-cpu/run.exe"
        self.process = subprocess.Popen([str(exe), "--host", "127.0.0.1", "--port", str(PORT)], cwd=exe.parent,
                                        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        for _ in range(120):
            try:
                speakers = json.loads(self.call("speakers"))
                break
            except OSError:
                time.sleep(0.5)
        else:
            self.close()
            raise RuntimeError("VOICEVOX Engine did not start")
        self.speaker = next(style["id"] for s in speakers if s["name"] == book["speaker"]
                            for style in s["styles"] if style["name"] == book["style"])

    def call(self, path: str, body: dict | None = None, **query) -> bytes:
        url = f"http://127.0.0.1:{PORT}/{path}" + ("?" + urllib.parse.urlencode(query) if query else "")
        post = body is not None or bool(query)
        data = json.dumps(body).encode() if body is not None else b"" if post else None
        request = urllib.request.Request(url, data=data, headers={"Content-Type": "application/json"})
        with urllib.request.urlopen(request, timeout=120) as reply:
            return reply.read()

    def speak(self, say: str, speed: float, path: Path) -> None:
        query = json.loads(self.call("audio_query", text=say, speaker=self.speaker))
        query.update(speedScale=speed, pauseLengthScale=0.6, outputSamplingRate=48000, outputStereo=False, prePhonemeLength=0.02, postPhonemeLength=0.05)
        path.write_bytes(self.call("synthesis", query, speaker=self.speaker))

    def close(self):
        self.process.terminate()
        self.process.wait()


def speak_all(book: dict, jobs: list[dict]) -> None:
    if not jobs:
        return
    if book["engine"] == "voicevox":
        engine = Voicevox(book)
        try:
            with ThreadPoolExecutor(3) as pool:
                list(pool.map(lambda job: engine.speak(job["say"], job["speed"], Path(job["path"])), jobs))
        finally:
            engine.close()
    else:
        folder = TTS / "dl-kokoro"
        payload = {"model": str(folder / "kokoro-v1.0.onnx"), "voices": str(folder / "voices-v1.0.bin"),
                   "speaker": book["speaker"], "style": book["style"], "lines": jobs}
        subprocess.run([str(TTS / "venv/Scripts/python.exe"), "-c", KOKORO], input=json.dumps(payload), text=True, check=True,
                       encoding="utf-8")


def narrate(lang: str) -> list[str]:
    book = json.loads((HERE / f"narration.{lang}.json").read_text(encoding="utf-8"))
    shots = windows()
    folder = TTS / lang
    folder.mkdir(parents=True, exist_ok=True)
    memo_path = folder / "manifest.json"
    memo = json.loads(memo_path.read_text(encoding="utf-8")) if memo_path.is_file() else []
    known = {entry["id"]: entry for entry in memo}
    entries, notes = [], []
    for index, line in enumerate(book["lines"], 1):
        start, length = shots[line["shot"]]
        say = spoken(line["text"], book["say"])
        if book["engine"] == "voicevox":
            say = say.replace(" ", "")  # A space around a Latin word would be read as a pause before the particle.
        entry = {"id": f"n{index:02d}", "shot": line["shot"], "at": round(start + line["at"], 3), "room": round(length - line["at"] - TAIL, 3),
                 "text": line["text"], "say": say, "path": str(folder / f"n{index:02d}.wav"), "speed": book["speed"]}
        entry["key"] = hashlib.sha256(json.dumps([book["engine"], book["speaker"], book["style"], say, entry["room"], book["speed"], "pause 0.6"]).encode()).hexdigest()[:16]
        entries.append(entry)
    todo = [e for e in entries if known.get(e["id"], {}).get("key") != e["key"] or not Path(e["path"]).is_file()]
    speak_all(book, todo)
    # A line longer than its shot is spoken again at the speed that fits.
    late = []
    for entry in todo:
        entry["dur"] = seconds(Path(entry["path"]))
        if entry["dur"] > entry["room"]:
            entry["speed"] = round(entry["speed"] * entry["dur"] / entry["room"] * 1.01, 3)
            late.append(entry)
            if entry["speed"] > FASTEST:
                notes.append(f"{lang} {entry['id']} ({entry['shot']}): needs {entry['speed']:.2f}x, shorten the text")
    speak_all(book, late)
    for entry in entries:
        entry["dur"] = round(seconds(Path(entry["path"])), 3)
        if entry not in todo:
            entry["speed"] = known[entry["id"]]["speed"]
        if entry["dur"] > entry["room"] + 0.05:
            notes.append(f"{lang} {entry['id']} ({entry['shot']}): {entry['dur']:.1f}s in {entry['room']:.1f}s")
    memo_path.write_text(json.dumps(entries, indent=1, ensure_ascii=False), encoding="utf-8")
    for entry in entries:
        print(f"{lang} {entry['id']} {entry['shot']:<10} {entry['at']:6.1f}s  {entry['dur']:5.2f} / {entry['room']:5.2f}s  x{entry['speed']}")
    return notes


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--lang", choices=["ja", "en", "both"], default="both")
    args = parser.parse_args()
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8")
    langs = ["ja", "en"] if args.lang == "both" else [args.lang]
    with ThreadPoolExecutor(2) as pool:
        notes = [note for result in pool.map(narrate, langs) for note in result]
    if notes:
        raise SystemExit("\n".join(notes))


if __name__ == "__main__":
    main()
