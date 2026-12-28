# Media production / 動画の制作

**Maintainers only.** These scripts record the Gallery and make the film and the README GIFs. They are not part of the library, its API or its packages. Intermediate files go to `out/media` (git-ignored); only the films, subtitles, poster, GIFs and `provenance.json` are committed.

**保守者向けです。** Gallery を録画し、紹介動画と README の GIF を作る道具です。ライブラリ、その API、パッケージには含まれません。途中のファイルは `out/media`（git 管理外）に置き、コミットするのは、完成した動画、字幕、ポスター、GIF、`provenance.json` だけです。

## Steps / 段階

| Step / 段階 | Tool / 道具 | Input / 入力 | Output / 出力 |
| --- | --- | --- | --- |
| Record / 録画 | `capture.py` | Scenes in `examples/gallery/gallery_capture_motion.cpp`, Debug Gallery | `out/media/native/<take>.mkv` (lossless 1080p60), `docs/images/v4-*.gif` |
| Speak / 音声 | `narration.py` | `narration.{ja,en}.json`, the shot times in `film.json` | `out/media/tts/<lang>/*.wav` |
| Place in 3D / 3D 配置 | `stage.py` (run by `film.py` in Blender) | `film.json`, the takes | `out/media/film/stage` (no text, shared by both languages) |
| Compose / 合成 | `film.py`, `music.py` | The above, `captions.{ja,en}.json` | `website/public/media/imkit-film-{ja,en}.mp4`, `.vtt`, `imkit-poster.jpg`, `provenance.json` |
| Check / 検査 | `verify.py` | The files above | `out/media/media-validation.json` |

The file names carry no version. `edition` in `film.json` is copied to `provenance.json`, which the Pages hero reads.
ファイル名に版は含みません。`film.json` の `edition` が `provenance.json` に写り、Pages の先頭の動画がそれを読みます。

## Updating for a release / リリースごとの更新

```
# 1. Raise the version, build the Debug Gallery through the shared launcher (see AGENTS.md). The version is visible on screen.
python tools/media/capture.py --check       # 2. Record; keep only the takes whose pixels changed.
python tools/media/narration.py             # 3. After editing film.json, captions.*.json and narration.*.json.
python tools/media/film.py --preview        # 4. Sparse frames of every shot; add shot ids to look at some.
python tools/media/film.py                  # 5. Draw what is stale, mix the sound, write both films.
python tools/media/verify.py                # 6. Check the contract below.
```

| Change / 変更 | What runs again / 再実行される範囲 |
| --- | --- |
| A caption / キャプション | The 6 s pieces of that shot, in that language / その言語の、そのシーンの6秒ごとの塊 |
| Camera, shot length or take / カメラ、長さ、録画 | The 3D pieces of that shot, then its film pieces / そのシーンの3D描画と、映画側の塊 |
| `stage.py` | Every 3D piece / 3D の全部 |
| Narration or music / ナレーション、音楽 | The sound only: `film.py --audio-only` / 音声だけ |

## Programs to install / 必要な道具

| Program | Place | License |
| --- | --- | --- |
| FFmpeg | `PATH` | Not redistributed |
| Blender 5 | Found in `C:\Program Files\Blender Foundation`, or set `IMKIT_BLENDER` | Not redistributed |
| [VOICEVOX Engine 0.27.0](https://github.com/VOICEVOX/voicevox_engine/releases) (Windows CPU) | `out/media/tts/voicevox/windows-cpu` | Terms of the software and of each voice; the credit `VOICEVOX:九州そら` is required |
| [Kokoro-82M v1.0](https://github.com/thewh1teagle/kokoro-onnx/releases) (`kokoro-v1.0.onnx`, `voices-v1.0.bin`) | `out/media/tts/dl-kokoro` | Apache-2.0 |
| Python environment with `kokoro-onnx` and `soundfile` | `out/media/tts/venv` | Not redistributed |

The voice tracks are not covered by the MIT license. Keep the credits on the end card, in `THIRD_PARTY_NOTICES.md`, the README, the Pages hero and the release notes.
音声は MIT ライセンスの対象外です。クレジットは、終わりの画面、`THIRD_PARTY_NOTICES.md`、README、Pages、リリースノートに残します。

## Adding a take / take を足す

1. Add a `Play…` function and a row in `kScenes` (`examples/gallery/gallery_capture_motion.cpp`). `Record()` names the rectangles to aim at; `<take>.layout.json` lists them.
2. Add the take to `TAKES` in `capture.py`, with the GIF name or `None`.
3. Add a shot to `film.json` with its captions and narration in both languages. `verify.py` fails when the languages differ.
4. Add the GIF to `website/scripts/extract-capture-posters.py` if the Pages should show it.

## Contract / 満たす条件

| Output | Contract |
| --- | --- |
| Films | 1920×1080, 60 fps, 180 s (96 bars at 128 BPM), about −14 LUFS, true peak at most −1.5 dBTP, at most 40 MiB |
| Narration | Every line ends inside its shot; at most 1.4× speed |
| GIFs | 960×540, at most 2 MiB, 6–8 s |
| Evidence | A film shows the Gallery recorded through public Dear ImGui input. It is not validation evidence for native input, IME or hardware |

The scripts measure loudness, true peak and timing. Pronunciation and intonation have to be checked by ear.
スクリプトが測るのは、ラウドネス、トゥルーピーク、尺だけです。読みと抑揚は、人が聞いて確かめます。
