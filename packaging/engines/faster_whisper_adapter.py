#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""EchoLRC 内置 faster-whisper 离线识别适配器（随安装包分发的嵌入式 Python 运行）。

协议：
  python faster_whisper_adapter.py --input <16k mono s16 wav> --model <CTranslate2 本地模型目录> --language <lang> --output-json <path> [--translate]
只读取本地模型（local_files_only=True），强制 HF 离线环境变量，不访问网络。
"""
from __future__ import annotations

import argparse
import json
import os
import sys


def main() -> int:
    parser = argparse.ArgumentParser(description="EchoLRC bundled faster-whisper adapter (offline CPU)")
    parser.add_argument("--input", required=True)
    parser.add_argument("--model", required=True)
    parser.add_argument("--language", default="auto")
    parser.add_argument("--output-json", required=True)
    parser.add_argument("--translate", action="store_true")
    parser.add_argument("--threads", type=int, default=0)
    parser.add_argument("--initial-prompt", default="")
    args = parser.parse_args()

    # 严格离线：禁止 HuggingFace Hub 访问；模型只允许本地目录
    os.environ["HF_HUB_OFFLINE"] = "1"
    os.environ["TRANSFORMERS_OFFLINE"] = "1"
    os.environ["HF_HUB_DISABLE_TELEMETRY"] = "1"
    os.environ["HF_HUB_DISABLE_IMPLICIT_TOKEN"] = "1"

    model_dir = os.path.abspath(args.model)
    if not os.path.isdir(model_dir):
        # 允许只给出内置模型名（tiny/base/small/medium/large-v1/large-v2/large-v3）
        here = os.path.dirname(os.path.abspath(__file__))
        for root in (os.path.join(here, "..", "..", "models"), os.path.join(here, "..", "..", "share", "echolrc", "models"),
                     os.path.join(os.getcwd(), "models"), os.path.join(os.getcwd(), "resources", "models")):
            cand = os.path.join(root, "faster-whisper", os.path.basename(model_dir))
            if os.path.isdir(cand):
                model_dir = os.path.abspath(cand)
                break
    if not os.path.isfile(os.path.join(model_dir, "model.bin")):
        raise RuntimeError("faster-whisper 模型目录无效（需包含 model.bin）: " + model_dir)

    try:
        from faster_whisper import WhisperModel
    except Exception as exc:
        raise RuntimeError("加载 faster-whisper 运行库失败: %s: %s" % (type(exc).__name__, exc)) from exc

    threads = args.threads if args.threads and args.threads > 0 else max(1, os.cpu_count() or 4)
    try:
        # CPU int8：无需 GPU 与 CUDA 库，适配所有用户机器
        model = WhisperModel(model_dir, device="cpu", compute_type="int8", cpu_threads=threads,
                             num_workers=1, local_files_only=True)
    except Exception as exc:
        raise RuntimeError("加载本地 faster-whisper 模型失败: %s: %s" % (type(exc).__name__, exc)) from exc

    lang = None if args.language in ("", "auto", None) else args.language
    task = "translate" if args.translate else "transcribe"
    segments, info = model.transcribe(
        args.input,
        language=lang,
        task=task,
        beam_size=5,
        best_of=5,
        vad_filter=True,
        word_timestamps=False,
        condition_on_previous_text=True,
        initial_prompt=args.initial_prompt or None,
    )
    out = []
    for seg in segments:
        text = (seg.text or "").strip()
        if text:
            out.append({"start": float(seg.start), "end": float(seg.end), "text": text})
    with open(args.output_json, "w", encoding="utf-8") as f:
        json.dump(out, f, ensure_ascii=False)
    sys.stderr.write("faster-whisper: language=%s probability=%.3f duration=%.2fs segments=%d\n" % (
        getattr(info, "language", ""), getattr(info, "language_probability", 0.0) or 0.0,
        getattr(info, "duration", 0.0) or 0.0, len(out)))
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except SystemExit:
        raise
    except Exception as exc:
        sys.stderr.write("faster-whisper adapter error: %s: %s\n" % (type(exc).__name__, exc))
        sys.exit(1)
