#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""EchoLRC 内置 sherpa-onnx 离线识别适配器（ctypes 调用随包分发的 C API 动态库）。

仅作为内置 C++ sherpa 引擎不可用时的后备（例如 Linux 发行版提供的是 sherpa-onnx Python 包）。
协议与其他适配器一致：python sherpa_adapter.py --input 16k.wav --model 模型目录 --language zh --output-json out.json
"""
from __future__ import annotations

import argparse
import json
import os
import sys
import wave


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--input", required=True)
    parser.add_argument("--model", required=True)
    parser.add_argument("--language", default="auto")
    parser.add_argument("--output-json", required=True)
    parser.add_argument("--translate", action="store_true")
    parser.add_argument("--threads", type=int, default=0)
    args = parser.parse_args()
    try:
        import sherpa_onnx
    except Exception as exc:
        raise RuntimeError("系统 python3 未安装 sherpa_onnx Python 包（pip install sherpa-onnx）；Linux 请使用内置引擎或安装该包") from exc

    model = os.path.abspath(args.model)
    if not os.path.isdir(model):
        raise RuntimeError("sherpa-onnx 模型目录不存在: " + model)
    tokens = os.path.join(model, "tokens.txt")
    low = os.path.basename(model).lower()
    if os.path.isfile(os.path.join(model, "model.int8.onnx")):
        onnx = os.path.join(model, "model.int8.onnx")
    else:
        onnx = os.path.join(model, "model.onnx")
    if os.path.isfile(onnx) and os.path.isfile(tokens):
        if "paraformer" in low:
            rec = sherpa_onnx.OfflineRecognizer.from_paraformer(paraformer=onnx, tokens=tokens, num_threads=args.threads or 4,
                                                               provider="cpu", sample_rate=16000, feature_dim=80)
        else:
            lang = args.language if args.language in ("zh", "en", "ja", "ko", "yue") else "auto"
            rec = sherpa_onnx.OfflineRecognizer.from_sense_voice(model=onnx, tokens=tokens, num_threads=args.threads or 4,
                                                                 use_itn=True, language=lang, provider="cpu")
    else:
        prefix = None
        for suffix in (".int8.onnx", ".onnx"):
            for enc in sorted(os.listdir(model)):
                if enc.endswith("-encoder" + suffix):
                    prefix = enc[: -len("-encoder" + suffix)]
                    decoder = os.path.join(model, prefix + "-decoder" + suffix)
                    tok = os.path.join(model, prefix + "-tokens.txt")
                    if os.path.isfile(decoder) and os.path.isfile(tok):
                        enc_path = os.path.join(model, enc)
                        rec = sherpa_onnx.OfflineRecognizer.from_whisper(encoder=enc_path, decoder=decoder, tokens=tok,
                                                                        language=args.language if args.language != "auto" else "en",
                                                                        task="translate" if args.translate else "transcribe",
                                                                        num_threads=args.threads or 4, provider="cpu")
                        prefix = "whisper"
                        break
            if prefix == "whisper":
                break
        if prefix != "whisper":
            raise RuntimeError("无法识别的 sherpa-onnx 模型目录: " + model)
    with wave.open(args.input, "rb") as w:
        if w.getnchannels() != 1 or w.getsampwidth() != 2 or w.getframerate() != 16000:
            raise RuntimeError("输入必须是 16 kHz 单声道 16bit WAV")
        raw = w.readframes(w.getnframes())
    import array
    samples = array.array("h")
    samples.frombytes(raw)
    if sys.byteorder != "little":
        samples.byteswap()
    stream = rec.create_stream()
    stream.accept_waveform(16000, [v / 32768.0 for v in samples])
    rec.decode_stream(stream)
    text = stream.result.text.strip()
    duration = len(samples) / 16000.0
    # 与 C++ 内置引擎相同的标点/长度切分
    parts, cur = [], ""
    for ch in text:
        cur += ch
        if ch in "。！？!?；;" or (ch in "，," and len(cur) >= 24) or len(cur) >= 72:
            if cur.strip():
                parts.append(cur.strip())
            cur = ""
    if cur.strip():
        parts.append(cur.strip())
    out, cursor = [], 0.0
    total_chars = max(1, len(text))
    for p in parts:
        end = min(duration, cursor + max(0.2, duration * len(p) / total_chars))
        out.append({"start": round(cursor, 3), "end": round(end, 3), "text": p})
        cursor = end
    with open(args.output_json, "w", encoding="utf-8") as f:
        json.dump(out, f, ensure_ascii=False)
    sys.stderr.write("sherpa-onnx(python): segments=%d duration=%.2fs\n" % (len(out), duration))
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except SystemExit:
        raise
    except Exception as exc:
        sys.stderr.write("sherpa-onnx adapter error: %s: %s\n" % (type(exc).__name__, exc))
        sys.exit(1)
