// Audio output of the targets that do not link SDL (audio_output.hpp).

#include "audio_output.hpp"

namespace tns {
namespace audio {

bool openOutput(int) { return false; }
void updateOutputVolume() {}
void closeOutput() {}
int queuedOutputFrames() { return -1; }
void pushOutput(const std::int16_t*, int) {}

} // namespace audio
} // namespace tns
