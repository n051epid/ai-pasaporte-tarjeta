// Standalone 景点 build: the full AudioPipe pulls Opus/CESPEAK/codec/voice-gate code
// that no screen in this build can reach. Keep the same interface so LiveServices and
// NativeServices compile unchanged, but make audio a no-op.
#include "audio_pipe.hpp"

namespace passport {
size_t AudioPipe::memoryReserve() const { return 0; }
bool AudioPipe::encode(const uint8_t*, size_t) { return false; }
bool AudioPipe::openOpusDecoder(uint32_t) { return false; }
void AudioPipe::prepareFailure(unsigned, bool) {}
void AudioPipe::voice(size_t, const uint8_t*) {}
void AudioPipe::flushVoice() {}
void AudioPipe::run(void*) {}
bool AudioPipe::read(uint8_t*, size_t) { return false; }
bool AudioPipe::send(uint8_t, const uint8_t*, size_t) { return false; }
void AudioPipe::process(uint8_t, size_t) {}
bool AudioPipe::start(App app, uint32_t generation, bool, uint32_t) {
    mode_ = app;
    generation_ = generation;
    ready_ = false;
    return true;
}
#ifdef PASSPORT_DEVICE
bool AudioPipe::nativeInput(uint8_t, const uint8_t*, size_t) { return false; }
void AudioPipe::nativePump() {}
void AudioPipe::gateSnapshot(char* out, size_t size) const { if (size) out[0] = 0; }
#endif
bool AudioPipe::stop() { ready_ = false; return true; }
}  // namespace passport
