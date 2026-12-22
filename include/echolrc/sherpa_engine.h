// 内置 sherpa-onnx 离线识别引擎（动态加载 sherpa-onnx C API 共享库）
// 支持 SenseVoice（含 INT8）、Paraformer（含 INT8）与 Whisper ONNX 模型；不进行任何网络访问。
#pragma once

#include "echolrc/echolrc.h"

#include <string>

namespace echolrc {

// 运行 sherpa-onnx 离线识别；wavPath 须为 16kHz 单声道 16bit PCM WAV。
TranscribeResult runSherpaEngine(const std::string &wavPath, const std::string &modelPath,
                                 const TranscribeOptions &options, ProgressFn progress, CancelFn cancel);

// 返回解析后的模型目录（空表示无法识别）。
std::string resolveSherpaModelDir(const std::string &modelPath);

}  // namespace echolrc
