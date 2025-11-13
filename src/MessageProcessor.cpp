#include "MessageProcessor.h"
#include <windows.h>
#include <cmath>
#include <random>
#include <iostream>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

MessageProcessor::MessageProcessor(ConcurrentQueue<ChatMessage>& queue,
                                   MeCabWrapper& mecab,
                                   AudioEngine& audio,
                                   const AppConfig::AudioConfig& audioConfig)
    : m_queue(queue)
    , m_mecab(mecab)
    , m_audio(audio)
    , m_audioConfig(audioConfig)
{
}

MessageProcessor::~MessageProcessor()
{
    Stop();
}

bool MessageProcessor::Start()
{
    if (m_running.load())
        return false;

    m_running.store(true);
    m_thread = std::thread(&MessageProcessor::ThreadProc, this);

    std::cout << "[INFO] MessageProcessor started" << std::endl;
    return true;
}

void MessageProcessor::Stop()
{
    if (!m_running.exchange(false))
        return;

    m_queue.Stop();

    if (m_thread.joinable())
        m_thread.join();

    std::cout << "[INFO] MessageProcessor stopped" << std::endl;
}

void MessageProcessor::ThreadProc()
{
    while (m_running.load())
    {
        ChatMessage msg = m_queue.PopBlocking();

        if (!m_running.load())
            break;

        if (!msg.rawUtf8.empty())
        {
            ProcessMessage(msg);
        }
    }
}

void MessageProcessor::ProcessMessage(const ChatMessage& msg)
{
    try
    {
        std::vector<int16_t> samples;
        BuildAudioBuffer(msg.rawUtf8, samples);

        if (!samples.empty())
        {
            m_audio.PlayMessageBuffer(samples);
        }
    }
    catch (const std::exception& e)
    {
        std::cerr << "[ERROR] ProcessMessage failed: " << e.what() << std::endl;
    }
}

void MessageProcessor::BuildAudioBuffer(const std::string& utf8Text,
                                        std::vector<int16_t>& outSamples)
{
    outSamples.clear();

    if (utf8Text.empty())
        return;

    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_real_distribution<float> dist(m_audioConfig.pitchRandomMin,
                                               m_audioConfig.pitchRandomMax);
    float pitchFactor = dist(gen);
    float frequency   = m_audioConfig.baseFrequency * pitchFactor;

    std::vector<std::string> tokens;
    if (!m_mecab.Analyze(utf8Text, tokens))
    {
        int wideLen = MultiByteToWideChar(CP_UTF8, 0, utf8Text.c_str(), -1, nullptr, 0);
        if (wideLen > 0)
        {
            std::wstring wtext;
            wtext.resize(wideLen - 1);
            MultiByteToWideChar(CP_UTF8, 0, utf8Text.c_str(), -1, &wtext[0], wideLen);
            tokens.push_back(utf8Text);
        }
    }

    const int sampleRate = m_audioConfig.sampleRate;
    const int blockSamples = sampleRate * m_audioConfig.blockDurationMs / 1000;

    auto appendSilentBlock = [&](int blocks)
    {
        size_t count = static_cast<size_t>(blocks * blockSamples);
        outSamples.insert(outSamples.end(), count, 0);
    };

    auto appendToneBlock = [&](int blocks)
    {
        const double twoPi = 2.0 * M_PI;
        size_t totalSamples = static_cast<size_t>(blocks * blockSamples);
        size_t currentSize  = outSamples.size();
        outSamples.resize(currentSize + totalSamples);

        for (size_t i = 0; i < totalSamples; ++i)
        {
            size_t n = currentSize + i;
            double t = static_cast<double>(n) / sampleRate;
            double value = std::sin(twoPi * frequency * t);
            int16_t sample = static_cast<int16_t>(value * 32767 * 0.25);
            outSamples[n] = sample;
        }
    };

    for (const auto& token : tokens)
    {
        int wideLen = MultiByteToWideChar(CP_UTF8, 0, token.c_str(), -1, nullptr, 0);
        if (wideLen <= 0)
            continue;

        std::wstring wtoken;
        wtoken.resize(wideLen - 1);
        MultiByteToWideChar(CP_UTF8, 0, token.c_str(), -1, &wtoken[0], wideLen);

        int charCount = static_cast<int>(wtoken.size());
        if (charCount <= 0)
            continue;

        appendToneBlock(charCount);
        appendSilentBlock(1);
    }
}