#!/usr/bin/env python3
"""EchoLRC Linux deb/rpm 打包脚本（纯 Python 标准库 + nFPM）。

用法：
    python scripts/linux/build_packages.py \
        --x86-cli   path/to/x86_64/echolrc-cli \
        --arm64-cli path/to/aarch64/echolrc-cli \
        --models    resources/models \
        --out       dist/linux \
        [--nfpm path/to/nfpm]

将生成：
    echolrc_0.4.0_amd64.deb
    echolrc_0.4.0_arm64.deb
    echolrc-0.4.0-1.x86_64.rpm
    echolrc-0.4.0-1.aarch64.rpm
"""
from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
VERSION = "0.4.0"
PKG_NAME = "echolrc"
MAINTAINER = "lymemm <lymem@foxmail.com>"
HOMEPAGE = "https://github.com/lymemm"

TEMPLATE = """name: "{name}"
arch: "{arch}"
platform: linux
version: "{version}"
release: "1"
section: sound
priority: optional
maintainer: "{maintainer}"
description: |
  EchoLRC - offline cross-platform audio transcription and lyric generator (CLI).
  Pure local whisper.cpp inference, FFmpeg audio preprocessing, LRC/SRT/VTT/TXT
  export and ID3v2 USLT/SYLT lyric embedding. No network access is used.
vendor: EchoLRC
homepage: "{homepage}"
license: GPL-3.0-or-later
depends:
  - ffmpeg
provides:
  - echolrc
contents:
  - src: {stage}/usr/bin/echolrc-cli
    dst: /usr/bin/echolrc-cli
    file_info:
      mode: 0755
  - src: /usr/bin/echolrc-cli
    dst: /usr/bin/echolrc
    type: symlink
  - src: {stage}/usr/share/echolrc/models/ggml-tiny-q5_1.bin
    dst: /usr/share/echolrc/models/ggml-tiny-q5_1.bin
    file_info:
      mode: 0644
  - src: {stage}/usr/share/doc/echolrc/README.md
    dst: /usr/share/doc/echolrc/README.md
    file_info:
      mode: 0644
  - src: {stage}/usr/share/doc/echolrc/THIRD_PARTY_NOTICES.md
    dst: /usr/share/doc/echolrc/THIRD_PARTY_NOTICES.md
    file_info:
      mode: 0644
  - src: {stage}/usr/share/doc/echolrc/LICENSE
    dst: /usr/share/doc/echolrc/LICENSE
    file_info:
      mode: 0644
  - src: {stage}/usr/share/doc/echolrc/copyright
    dst: /usr/share/doc/echolrc/copyright
    file_info:
      mode: 0644
overrides:
  deb:
    scripts:
      postinstall: {scripts}/postinstall.sh
  rpm:
    scripts:
      postinstall: {scripts}/postinstall.sh
"""

POSTINSTALL = """#!/bin/sh
# 提示用户：EchoLRC 使用系统 FFmpeg 解码音频
if ! command -v ffmpeg >/dev/null 2>&1; then
    echo "EchoLRC: 建议安装 ffmpeg（apt install ffmpeg / dnf install ffmpeg）" >&2
fi
cat <<'EOF'
EchoLRC 已安装。快速开始：
  echolrc models                                   # 查看内置 tiny 模型与分级
  echolrc transcribe song.mp3 --language zh        # 识别并写出 LRC/SRT/VTT/TXT
  echolrc transcribe song.mp3 --embed              # 同时写入 MP3 内嵌歌词
  echolrc doctor                                   # 环境自检
EOF
exit 0
"""


def run(cmd: list[str], env: dict[str, str] | None = None) -> None:
    print("+", " ".join(str(c) for c in cmd))
    result = subprocess.run([str(c) for c in cmd], env=env)
    if result.returncode != 0:
        raise SystemExit(f"命令失败（{result.returncode}）: {cmd[0]}")


def stage_tree(stage: Path, cli: Path, models: Path) -> None:
    if stage.exists():
        shutil.rmtree(stage)
    (stage / "usr/bin").mkdir(parents=True)
    (stage / "usr/share/echolrc/models").mkdir(parents=True)
    (stage / "usr/share/doc/echolrc").mkdir(parents=True)
    shutil.copy2(cli, stage / "usr/bin/echolrc-cli")
    os.chmod(stage / "usr/bin/echolrc-cli", 0o755)
    model = models / "ggml-tiny-q5_1.bin"
    if not model.exists():
        raise SystemExit(f"缺少内置模型: {model}")
    shutil.copy2(model, stage / "usr/share/echolrc/models/ggml-tiny-q5_1.bin")
    shutil.copy2(ROOT / "README.zh-CN.md", stage / "usr/share/doc/echolrc/README.md")
    shutil.copy2(ROOT / "THIRD_PARTY_NOTICES.md", stage / "usr/share/doc/echolrc/THIRD_PARTY_NOTICES.md")
    shutil.copy2(ROOT / "LICENSE", stage / "usr/share/doc/echolrc/LICENSE")
    (stage / "usr/share/doc/echolrc/copyright").write_bytes((
        "Format: https://www.debian.org/doc/packaging-manuals/copyright-format/1.0/\n"
        f"Upstream-Name: {PKG_NAME}\nSource: {HOMEPAGE}\n\n"
        "Files: *\nCopyright: 2026 lymemm\nLicense: GPL-3.0-or-later\n"
        " On Debian systems the full text of the GNU General Public License version 3\n"
        " can be found in /usr/share/common-licenses/GPL-3.\n\n"
        "Files: third_party/*\nCopyright: whisper.cpp, TagLib, utfcpp, nlohmann/json authors\n"
        "License: MIT / MPL-2.0 / LGPL-2.1 / Boost-1.0\n"
        " See /usr/share/doc/echolrc/THIRD_PARTY_NOTICES.md for details.\n").replace("\r\n","\n").encode("utf-8"))


def main() -> int:
    parser = argparse.ArgumentParser(description="EchoLRC Linux 打包")
    parser.add_argument("--x86-cli", required=True, type=Path)
    parser.add_argument("--arm64-cli", type=Path, default=None, help="省略时仅打包 x86_64（适合 CI 只有本机编译器）")
    parser.add_argument("--models", default=ROOT / "resources/models", type=Path)
    parser.add_argument("--out", default=ROOT / "dist/linux", type=Path)
    parser.add_argument("--nfpm", default=os.environ.get("NFPM", "nfpm"), type=Path)
    args = parser.parse_args()

    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    work = out / ".work"
    if work.exists():
        shutil.rmtree(work)
    work.mkdir()
    scripts_dir = work / "scripts"
    scripts_dir.mkdir()
    postinstall = scripts_dir / "postinstall.sh"
    # 必须保持 LF 换行：Windows 上 write_text 会写出 CRLF，导致 Linux 无法解析 #!/bin/sh
    postinstall.write_bytes(POSTINSTALL.replace("\r\n", "\n").encode("utf-8"))
    os.chmod(postinstall, 0o755)

    # nFPM 在 Windows 打包 RPM 时需要可写的 TEMP（默认用户 TEMP 可能被沙箱拒绝）
    temp_dir = work / "tmp"
    temp_dir.mkdir()
    env = dict(os.environ)
    env["TEMP"] = str(temp_dir)
    env["TMP"] = str(temp_dir)
    env["TMPDIR"] = str(temp_dir)

    targets = [
        ("amd64", "x86_64", args.x86_cli.resolve()),
        ("arm64", "aarch64", args.arm64_cli.resolve()),
    ]
    for deb_arch, rpm_arch, cli in targets:
        stage = work / f"stage-{deb_arch}"
        stage_tree(stage, cli, args.models.resolve())
        for packager, arch in (("deb", deb_arch), ("rpm", rpm_arch)):
            cfg = work / f"nfpm-{packager}-{deb_arch}.yaml"
            cfg.write_text(
                TEMPLATE.format(
                    name=PKG_NAME,
                    arch=arch,
                    version=VERSION,
                    maintainer=MAINTAINER,
                    homepage=HOMEPAGE,
                    stage=stage.as_posix(),
                    scripts=scripts_dir.as_posix(),
                ),
                encoding="utf-8",
            )
            if packager == "deb":
                target = out / f"echolrc_{VERSION}_{deb_arch}.deb"
            else:
                target = out / f"echolrc-{VERSION}-1.{arch}.rpm"
            run([args.nfpm, "package", "-f", cfg, "-p", packager, "-t", target], env=env)
            if not target.exists() or target.stat().st_size == 0:
                raise SystemExit(f"打包失败，未生成 {target}")

    # 同时生成校验和
    import hashlib

    lines = []
    for f in sorted(out.glob("echolrc*.*")):
        digest = hashlib.sha256(f.read_bytes()).hexdigest()
        lines.append(f"{digest}  {f.name}")
    (out / "SHA256SUMS-linux.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
    print("\n".join(lines))
    print(f"完成：{out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
