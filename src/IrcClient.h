#pragma once

#include <string>
#include <thread>
#include <atomic>
#include <winsock2.h>

#include "ChatMessage.h"
#include "ConcurrentQueue.h"
#include "AppConfig.h"

class IrcClient
{
public:
    IrcClient(const AppConfig::TwitchConfig& config,
              ConcurrentQueue<ChatMessage>& messageQueue);

    ~IrcClient();

    bool Start();
    void Stop();
    bool IsRunning() const { return m_running.load(); }

private:
    void ThreadProc();
    bool Connect();
    void Disconnect();
    bool SendRaw(const std::string& line);
    bool HandleLine(const std::string& line);
    std::string ParseChatMessage(const std::string& line);

private:
    AppConfig::TwitchConfig       m_config;
    ConcurrentQueue<ChatMessage>& m_messageQueue;

    std::thread m_thread;
    std::atomic<bool> m_running{ false };
    std::atomic<bool> m_shouldStop{ false };

    SOCKET m_socket = INVALID_SOCKET;
    std::string m_receiveBuffer;
};