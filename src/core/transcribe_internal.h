#pragma once

#include "echolrc/echolrc.h"

#include <string>

namespace echolrc {

bool hasWhisperSupport();
TranscribeResult runExternalEngine(const std::string &wavPath, const TranscribeOptions &options, Engine engine,
                                   ProgressFn progress, CancelFn cancel);
bool hasTagLibSupport();
std::string getTagLibVersion();

}  // namespace echolrc
