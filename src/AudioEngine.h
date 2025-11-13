#pragma once

#include <vector>
#include <memory>
#include <mutex>
#include <chrono>
#include <xaudio2.h>

#include "AppConfig.h"

class AudioEngine
{
public:
    AudioEngine();
    ~AudioEngine();

    bool Initialize(const AppConfig::AudioConfig& config);
    void Shutdown();

    void PlayMessageBuffer(const std::vector<int16_t>& samples);

private:
    struct VoiceEntry
    {
        IXAudio2SourceVoice* voice = nullptr;
        std::vector<int16_t> samples;
        std::chrono::steady_clock::time_point startTime;
    };

    void RemoveFinishedVoices();
    void StopOldestVoiceIfNeeded();

private:
    AppConfig::AudioConfig m_config;

    IXAudio2*               m_xaudio2      = nullptr;
    IXAudio2MasteringVoice* m_masterVoice  = nullptr;

    std::mutex              m_voiceMutex;
    std::vector<std::unique_ptr<VoiceEntry>> m_voices;
};