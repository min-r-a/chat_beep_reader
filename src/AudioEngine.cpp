#include "AudioEngine.h"
#include <iostream>
#include <algorithm>

#pragma comment(lib, "xaudio2.lib")

AudioEngine::AudioEngine()
{
}

AudioEngine::~AudioEngine()
{
    Shutdown();
}

bool AudioEngine::Initialize(const AppConfig::AudioConfig& config)
{
    m_config = config;

    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (FAILED(hr) && hr != RPC_E_CHANGED_MODE)
    {
        std::cerr << "[ERROR] CoInitializeEx failed: " << std::hex << hr << std::endl;
        return false;
    }

    hr = XAudio2Create(&m_xaudio2, 0, XAUDIO2_DEFAULT_PROCESSOR);
    if (FAILED(hr))
    {
        std::cerr << "[ERROR] XAudio2Create failed: " << std::hex << hr << std::endl;
        return false;
    }

    hr = m_xaudio2->CreateMasteringVoice(&m_masterVoice);
    if (FAILED(hr))
    {
        std::cerr << "[ERROR] CreateMasteringVoice failed: " << std::hex << hr << std::endl;
        m_xaudio2->Release();
        m_xaudio2 = nullptr;
        return false;
    }

    std::cout << "[INFO] AudioEngine initialized successfully" << std::endl;
    return true;
}

void AudioEngine::Shutdown()
{
    {
        std::lock_guard<std::mutex> lock(m_voiceMutex);
        for (auto& entry : m_voices)
        {
            if (entry && entry->voice)
            {
                entry->voice->Stop();
                entry->voice->FlushSourceBuffers();
                entry->voice->DestroyVoice();
            }
        }
        m_voices.clear();
    }

    if (m_masterVoice)
    {
        m_masterVoice->DestroyVoice();
        m_masterVoice = nullptr;
    }

    if (m_xaudio2)
    {
        m_xaudio2->Release();
        m_xaudio2 = nullptr;
    }

    CoUninitialize();
}

void AudioEngine::PlayMessageBuffer(const std::vector<int16_t>& samples)
{
    if (!m_xaudio2 || !m_masterVoice || samples.empty())
        return;

    StopOldestVoiceIfNeeded();

    WAVEFORMATEX wfx = {};
    wfx.wFormatTag      = WAVE_FORMAT_PCM;
    wfx.nChannels       = 1;
    wfx.nSamplesPerSec  = static_cast<DWORD>(m_config.sampleRate);
    wfx.wBitsPerSample  = 16;
    wfx.nBlockAlign     = wfx.nChannels * wfx.wBitsPerSample / 8;
    wfx.nAvgBytesPerSec = wfx.nSamplesPerSec * wfx.nBlockAlign;

    auto entry = std::make_unique<VoiceEntry>();
    entry->samples = samples;
    entry->startTime = std::chrono::steady_clock::now();

    HRESULT hr = m_xaudio2->CreateSourceVoice(&entry->voice, &wfx);
    if (FAILED(hr))
    {
        std::cerr << "[ERROR] CreateSourceVoice failed: " << std::hex << hr << std::endl;
        return;
    }

    XAUDIO2_BUFFER buffer = {};
    buffer.AudioBytes = static_cast<UINT32>(entry->samples.size() * sizeof(int16_t));
    buffer.pAudioData = reinterpret_cast<const BYTE*>(entry->samples.data());
    buffer.Flags      = XAUDIO2_END_OF_STREAM;

    hr = entry->voice->SubmitSourceBuffer(&buffer);
    if (FAILED(hr))
    {
        std::cerr << "[ERROR] SubmitSourceBuffer failed: " << std::hex << hr << std::endl;
        entry->voice->DestroyVoice();
        return;
    }

    hr = entry->voice->Start(0);
    if (FAILED(hr))
    {
        std::cerr << "[ERROR] SourceVoice Start failed: " << std::hex << hr << std::endl;
        entry->voice->DestroyVoice();
        return;
    }

    std::lock_guard<std::mutex> lock(m_voiceMutex);
    m_voices.push_back(std::move(entry));
}

void AudioEngine::RemoveFinishedVoices()
{
    std::lock_guard<std::mutex> lock(m_voiceMutex);

    m_voices.erase(
        std::remove_if(m_voices.begin(), m_voices.end(),
            [](const std::unique_ptr<VoiceEntry>& entry)
            {
                if (!entry || !entry->voice)
                    return true;

                XAUDIO2_VOICE_STATE state{};
                entry->voice->GetState(&state);

                if (state.BuffersQueued == 0)
                {
                    entry->voice->Stop();
                    entry->voice->FlushSourceBuffers();
                    entry->voice->DestroyVoice();
                    return true;
                }
                return false;
            }),
        m_voices.end()
    );
}

void AudioEngine::StopOldestVoiceIfNeeded()
{
    RemoveFinishedVoices();

    std::lock_guard<std::mutex> lock(m_voiceMutex);

    if (static_cast<int>(m_voices.size()) < m_config.maxConcurrentVoices)
        return;

    if (m_voices.empty())
        return;

    auto oldestIt = std::min_element(m_voices.begin(), m_voices.end(),
        [](const std::unique_ptr<VoiceEntry>& a, const std::unique_ptr<VoiceEntry>& b)
        {
            return a->startTime < b->startTime;
        });

    if (oldestIt != m_voices.end() && *oldestIt && (*oldestIt)->voice)
    {
        (*oldestIt)->voice->Stop();
        (*oldestIt)->voice->FlushSourceBuffers();
        (*oldestIt)->voice->DestroyVoice();
        m_voices.erase(oldestIt);
    }
}