#!/usr/bin/env python3
"""Assemble and verify ImKit release metadata around CI-produced CPack archives.

This tool does not build or publish. Run it from the committed release commit.
Pass --packages-dir after downloading and extracting the five GitHub Actions
artifacts. Supply --native-evidence with current native capture/verification records.
Historical films are linked with their original version, never relabeled.
"""

import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess
import zipfile


ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "out/release"
EXPECTED_PACKAGES = {
    "windows-x64": re.compile(r"imgui-modern-kit-.*-Windows-x64\.zip$", re.I),
    "windows-arm64": re.compile(r"imgui-modern-kit-.*-Windows-arm64\.zip$", re.I),
    "macos-arm64": re.compile(r"imgui-modern-kit-.*-Darwin-arm64\.zip$", re.I),
    "macos-x86_64": re.compile(r"imgui-modern-kit-.*-Darwin-x86_64\.zip$", re.I),
    "macos-universal2": re.compile(r"imgui-modern-kit-.*-Darwin-universal2\.zip$", re.I),
}
DOCS_PAIRS = [
    ("README.md", "目次.md"),
    ("reference/v3.2-api.md", "reference/3.2追加API.md"),
    ("reference/v3.3-api.md", "reference/3.3追加API.md"),
    ("reference/v4.0-api.md", "reference/4.0追加API.md"),
    ("reference/v4.1-api.md", "reference/4.1追加API.md"),
    ("reference/v4.2-api.md", "reference/4.2追加API.md"),
    ("reference/v4.3-api.md", "reference/4.3追加API.md"),
    ("getting-started/getting-started.md", "getting-started/導入ガイド.md"),
    ("getting-started/how-it-works.md", "getting-started/仕組みと設計思想.md"),
    ("getting-started/guide.md", "getting-started/利用ガイド.md"),
    ("getting-started/gallery.md", "getting-started/ギャラリーガイド.md"),
    ("getting-started/examples-recipes.md", "getting-started/実例とレシピ.md"),
    ("tutorials/build-first-app.md", "tutorials/最初のアプリの作成.md"),
    ("tutorials/build-settings-screen.md", "tutorials/設定画面の作成.md"),
    ("tutorials/build-node-editor.md", "tutorials/ノードエディタの作成.md"),
    ("tutorials/build-timeline.md", "tutorials/タイムラインの作成.md"),
    ("tutorials/custom-component.md", "tutorials/カスタムコンポーネントの作成.md"),
    ("architecture/architecture.md", "architecture/アーキテクチャ.md"),
    ("architecture/design-system.md", "architecture/デザインシステム.md"),
    ("architecture/themes.md", "architecture/テーマ.md"),
    ("architecture/icons.md", "architecture/アイコン.md"),
    ("architecture/dependencies.md", "architecture/依存関係.md"),
    ("components/toasts.md", "components/トースト.md"),
    ("components/components.md", "components/基本コンポーネント.md"),
    ("components/node-editor.md", "components/ノードエディタ.md"),
    ("components/timeline-editing.md", "components/タイムライン編集.md"),
    ("components/editor-suite.md", "components/エディタスイート.md"),
    ("components/workflow-components.md", "components/ワークフローコンポーネント.md"),
    ("components/shell-components.md", "components/シェルコンポーネント.md"),
    ("components/gallery-window-frame.md", "components/ウィンドウフレーム.md"),
    ("reference/api-coverage.md", "reference/公開API一覧.md"),
    ("reference/editor-api.md", "reference/エディタAPI.md"),
    ("reference/widget-inventory.md", "reference/ウィジェット一覧.md"),
    ("reference/documentation-catalog.md", "reference/文書カタログ.md"),
    ("reference/validation.md", "reference/検証記録.md"),
    ("reference/migration-v3.md", "reference/v3移行ガイド.md"),
    ("reference/migration-v4.md", "reference/v4移行ガイド.md"),
    ("reference/troubleshooting.md", "reference/トラブルシューティング.md"),
]
PUBLIC_DOCS = [f"docs/{en}" for en, _ in DOCS_PAIRS] + [f"docs/{ja}" for _, ja in DOCS_PAIRS]


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def one_member(names: set[str], suffix: str) -> bool:
    return any(name.replace("\\", "/").endswith(suffix) for name in names)


def verify_package(key: str, archive: Path) -> dict:
    with zipfile.ZipFile(archive) as package:
        names = {name.rstrip("/") for name in package.namelist()}
    common = [
        "README.md",
        "README.ja.md",
        "LICENSE",
        "THIRD_PARTY_NOTICES.md",
        "website/public/media/imkit-poster.jpg",
    ]
    common.extend(PUBLIC_DOCS)
    missing = [name for name in common if not one_member(names, name)]
    if key.startswith("windows"):
        required = [
            "lib/imkit.lib",
            "lib/imkit_motion.lib",
            "lib/imkit_node_editor.lib",
            "bin/imkit_gallery.exe",
            "bin/imkit_node_editor_gallery.exe",
        ]
    else:
        required = [
            "lib/libimkit.a",
            "lib/libimkit_motion.a",
            "lib/libimkit_node_editor.a",
            "imkit_gallery.app/Contents/MacOS/imkit_gallery",
            "imkit_node_editor_gallery.app/Contents/MacOS/imkit_node_editor_gallery",
        ]
    missing.extend(name for name in required if not one_member(names, name))
    if missing:
        raise RuntimeError(f"{archive.name} is incomplete: {', '.join(missing)}")
    return {
        "file": archive.name,
        "sha256": sha256(archive),
        "entries": len(names),
        "verified": common + required,
    }


def find_packages(directory: Path) -> dict[str, Path]:
    archives = list(directory.rglob("*.zip"))
    found: dict[str, Path] = {}
    for key, pattern in EXPECTED_PACKAGES.items():
        matches = [path for path in archives if pattern.search(path.name)]
        if len(matches) != 1:
            raise RuntimeError(f"expected one {key} CPack archive, found {len(matches)}")
        found[key] = matches[0]
    return found


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--packages-dir", type=Path, required=True)
    parser.add_argument("--native-evidence", type=Path, required=True)
    parser.add_argument("--ci-evidence", type=Path, required=True)
    args = parser.parse_args()
    version_match = re.search(
        r"project\(imgui-modern-kit VERSION ([\d.]+)", (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
    )
    if not version_match:
        raise RuntimeError("project version was not found")
    version = version_match.group(1)
    commit = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip()
    ci = json.loads(args.ci_evidence.read_text(encoding="utf-8"))
    if ci["headSha"] != commit or ci["conclusion"] != "success" or ci["event"] != "push":
        raise RuntimeError("Release needs successful push CI at exactly HEAD")
    platform_jobs=[job for job in ci["jobs"] if job["name"] != "documentation"]
    if len(platform_jobs)!=5 or any(job["conclusion"]!="success" for job in platform_jobs):
        raise RuntimeError("All five platform release jobs must succeed")
    dirty = subprocess.check_output(
        ["git", "status", "--porcelain", "--untracked-files=no"], cwd=ROOT, text=True
    ).strip()
    if dirty:
        raise RuntimeError("commit the intended source tree before assembling the release")

    OUT.mkdir(parents=True, exist_ok=True)
    native = json.loads(args.native_evidence.read_text(encoding="utf-8"))
    if native.get("version") != version or native.get("result") != "pass":
        raise RuntimeError("Native evidence must pass and match the release version")
    native_files = []
    for record in native["files"]:
        path = ROOT / record["path"]
        if not path.resolve().is_relative_to(ROOT) or sha256(path) != record["sha256"]:
            raise RuntimeError(f"Native evidence hash/path mismatch: {path}")
        native_files.append(path)

    package_records = {}
    package_files: list[Path] = []
    if args.packages_dir:
        package_dir = args.packages_dir.resolve()
        for key, source in find_packages(package_dir).items():
            destination = OUT / source.name
            if source.resolve() != destination.resolve():
                shutil.copy2(source, destination)
            if f"-{version}-" not in destination.name:
                raise RuntimeError(f"SDK version mismatch: {destination.name}")
            package_records[key] = verify_package(key, destination)
            records = [path for path in package_dir.rglob("sdk-consumer-evidence.json")
                       if json.loads(path.read_text(encoding="utf-8")).get("archive") == source.name]
            if len(records) != 1:
                raise RuntimeError(f"Missing/ambiguous SDK consumer evidence: {source.name}")
            consumer = json.loads(records[0].read_text(encoding="utf-8"))
            if consumer.get("source_commit") != commit or "PASS" not in consumer.get("result", ""):
                raise RuntimeError(f"SDK consumer source/result mismatch: {source.name}")
            with zipfile.ZipFile(destination) as package:
                for header in (ROOT / "include/imkit").rglob("*.h"):
                    suffix = "include/imkit/" + header.relative_to(ROOT / "include/imkit").as_posix()
                    members = [name for name in package.namelist() if name.endswith(suffix)]
                    # Optional platform headers may be omitted by their CMake option.
                    if not members and header.name in {"window_frame_win32.h", "window_frame_macos.h",
                                                      "accessibility_win32.h", "accessibility_macos.h"}:
                        continue
                    if len(members) != 1 or package.read(members[0]).replace(b"\r\n", b"\n") != header.read_bytes().replace(b"\r\n", b"\n"):
                        raise RuntimeError(f"SDK header differs from release source: {suffix}")
            package_records[key]["source_commit"] = consumer["source_commit"]
            package_files.append(destination)

    manifest = {
        "version": version,
        "tag": f"v{version}",
        "source_commit": commit,
        "ci": ci,
        "native_validation": native,
        "language": "C++20",
        "license": "MIT",
        "dear_imgui": {
            "version": "1.93.0 WIP docking",
            "version_num": 19297,
            "commit": "367b2c24f399988ddafc0bb4628da0106bcc09be",
            "configuration": "matching imconfig.h and ABI required; host supplies core",
        },
        "platforms": [
            "Windows x64",
            "Windows Arm64",
            "macOS arm64",
            "macOS x86_64",
            "macOS Universal 2",
        ],
        "modules": [
            "imkit",
            "node_editor",
            "editor_core",
            "video",
            "cg",
            "editor_suite",
            "preview_opengl3",
            "preview_metal",
            "window_frame_win32",
            "window_frame_macos",
            "accessibility_win32",
            "accessibility_macos",
        ],
        "host_ownership": [
            "Dear ImGui context and backends",
            "renderer and platform windows",
            "font atlas and textures",
            "application graph, scene and media data",
            "Undo, persistence and workers",
        ],
        "documentation_media": {
            "gif_size": "960x540",
            "gif_count": len(list((ROOT / "docs/images").glob("v4-*.gif"))),
            "current_capture": "docs/images/v4-start.gif",
            "source": "native Gallery OpenGL backbuffer; public Dear ImGui IO",
            "film": {
                "version": version,
                "files": [f"website/public/media/imkit-film-{lang}.mp4" for lang in ("ja", "en")],
                "boundary": "Demonstration recorded from the Gallery; not validation evidence",
            },
        },
        "signing": {
            "macos": "unsigned and not notarized when CI release credentials are unavailable"
        },
        "validation_boundary": (
            "CI build/test/package and native automated smoke do not establish physical input, "
            "native IME, real screen-reader, mixed-DPI, external-host or notarization acceptance"
        ),
        "packages": package_records,
    }
    manifest_path = OUT / f"imkit-v{version}-manifest.json"
    manifest_path.write_text(json.dumps(manifest, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")

    source = OUT / f"imkit-v{version}-source.zip"
    subprocess.run(
        ["git", "archive", "--format=zip", f"--prefix=imgui-modern-kit-{version}/",
         f"--output={source}", commit],
        cwd=ROOT,
        check=True,
    )

    evidence = OUT / f"imkit-v{version}-validation-evidence.zip"
    with zipfile.ZipFile(evidence, "w", zipfile.ZIP_DEFLATED) as archive:
        archive.write(ROOT / "docs/reference/validation.md", "validation.md")
        archive.write(manifest_path, manifest_path.name)
        archive.write(args.ci_evidence,"ci-evidence.json")
        archive.write(ROOT/"docs/reference/検証記録.md","検証記録.md")
        archive.write(args.native_evidence,"native-evidence.json")
        for record in args.packages_dir.rglob("sdk-consumer-evidence.json"):
            archive.write(record,"sdk-consumers/"+record.parent.name+".json")
        for gif in sorted((ROOT / "docs/images").glob("v4-*.gif")):
            archive.write(gif, f"images/{gif.name}")
        for path in native_files:
            archive.write(path, "native/" + path.name)

    artifacts = sorted(
        {source, evidence, manifest_path, *package_files}, key=lambda path: path.name.lower()
    )
    checksums = "".join(f"{sha256(path)}  {path.name}\n" for path in artifacts)
    (OUT / "SHA256SUMS").write_text(checksums, encoding="ascii")
    print(checksums, end="")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
