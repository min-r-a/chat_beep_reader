#pragma once

#include <thread>
#include <atomic>

#include "ChatMessage.h"
#include "ConcurrentQueue.h"
#include "MeCabWrapper.h"
#include "AudioEngine.h"
#include "AppConfig.h"

class MessageProcessor
{
public:
    MessageProcessor(ConcurrentQueue<ChatMessage>& queue,
                     MeCabWrapper& mecab,
                     AudioEngine& audio,
                     const AppConfig::AudioConfig& audioConfig);

    ~MessageProcessor();

    bool Start();
    void Stop();

private:
    void ThreadProc();
    void ProcessMessage(const ChatMessage& msg);
    void BuildAudioBuffer(const std::string& utf8Text,
                          std::vector<int16_t>& outSamples);

private:
    ConcurrentQueue<ChatMessage>& m_queue;
    MeCabWrapper&                 m_mecab;
    AudioEngine&                  m_audio;
    AppConfig::AudioConfig        m_audioConfig;

    std::thread       m_thread;
    std::atomic<bool> m_running{ false };
};