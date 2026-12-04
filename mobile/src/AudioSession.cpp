#include "AudioSession.h"

namespace AetherSDR::mobile {

void configureAudioSession() {}
void setAudioSessionReactivatedHandler(std::function<void()>) {}
void setAudioSessionHeldHandler(std::function<void(bool)>) {}
bool audioSessionPlaybackOnly() { return false; }

} // namespace AetherSDR::mobile
