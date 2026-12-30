#pragma once
// The watch's microphone on its way to the phone (roadmap 531): 16 kHz, IMA
// ADPCM, 4 bits a sample (64 kbit/s). Each block stands alone: its first
// sample (int16, little end first), the step's index, 0, then two samples a
// byte, the low half first. The encoder is the watch's (VoiceSender.java,
// VoiceSender.swift).

#include <QByteArray>

namespace AetherSDR::mobile {

constexpr int kWatchVoiceRate = 16000;
QByteArray watchVoiceDecode(const QByteArray& block);   // int16 mono; empty when it is not one

} // namespace AetherSDR::mobile
