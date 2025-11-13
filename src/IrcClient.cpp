#include "IrcClient.h"
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iostream>
#include <sstream>
#include <chrono>

#pragma comment(lib, "ws2_32.lib")

IrcClient::IrcClient(const AppConfig::TwitchConfig& config,
                     ConcurrentQueue<ChatMessage>& messageQueue)
    : m_config(config)
    , m_messageQueue(messageQueue)
{
    WSADATA wsaData;
    int result = WSAStartup(MAKEWORD(2, 2), &wsaData);
    if (result != 0)
    {
        std::cerr << "[ERROR] WSAStartup failed: " << result << std::endl;
    }
}

IrcClient::~IrcClient()
{
    Stop();
    WSACleanup();
}

bool IrcClient::Start()
{
    if (m_running.load())
        return false;

    m_shouldStop.store(false);

    if (!Connect())
    {
        std::cerr << "[ERROR] Failed to connect to IRC server" << std::endl;
        return false;
    }

    m_running.store(true);
    m_thread = std::thread(&IrcClient::ThreadProc, this);

    std::cout << "[INFO] IRC client started" << std::endl;
    return true;
}

void IrcClient::Stop()
{
    if (!m_running.load())
        return;

    m_shouldStop.store(true);
    Disconnect();

    if (m_thread.joinable())
        m_thread.join();

    m_running.store(false);
    std::cout << "[INFO] IRC client stopped" << std::endl;
}

bool IrcClient::Connect()
{
    m_socket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (m_socket == INVALID_SOCKET)
    {
        std::cerr << "[ERROR] Failed to create socket: " << WSAGetLastError() << std::endl;
        return false;
    }

    struct addrinfo hints = {};
    struct addrinfo* result = nullptr;

    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;

    std::string port = std::to_string(m_config.port);
    int getaddrinfoResult = getaddrinfo(m_config.server.c_str(), port.c_str(), &hints, &result);
    if (getaddrinfoResult != 0)
    {
        std::cerr << "[ERROR] getaddrinfo failed: " << getaddrinfoResult << std::endl;
        closesocket(m_socket);
        m_socket = INVALID_SOCKET;
        return false;
    }

    int connectResult = connect(m_socket, result->ai_addr, (int)result->ai_addrlen);
    freeaddrinfo(result);

    if (connectResult == SOCKET_ERROR)
    {
        std::cerr << "[ERROR] Failed to connect to server: " << WSAGetLastError() << std::endl;
        closesocket(m_socket);
        m_socket = INVALID_SOCKET;
        return false;
    }

    std::cout << "[INFO] Connected to " << m_config.server << ":" << m_config.port << std::endl;

    u_long mode = 1;
    ioctlsocket(m_socket, FIONBIO, &mode);

    std::string oauthToken = m_config.oauthToken;
    if (oauthToken.substr(0, 6) != "oauth:")
    {
        oauthToken = "oauth:" + oauthToken;
    }

    SendRaw("PASS " + oauthToken + "\r\n");
    SendRaw("NICK " + m_config.username + "\r\n");

    std::string channel = m_config.channel;
    if (channel[0] != '#')
    {
        channel = "#" + channel;
    }
    SendRaw("JOIN " + channel + "\r\n");

    std::cout << "[INFO] Joined channel " << channel << std::endl;
    return true;
}

void IrcClient::Disconnect()
{
    if (m_socket != INVALID_SOCKET)
    {
        shutdown(m_socket, SD_BOTH);
        closesocket(m_socket);
        m_socket = INVALID_SOCKET;
    }
}

bool IrcClient::SendRaw(const std::string& line)
{
    if (m_socket == INVALID_SOCKET)
        return false;

    int result = send(m_socket, line.c_str(), (int)line.size(), 0);
    if (result == SOCKET_ERROR)
    {
        std::cerr << "[ERROR] Failed to send data: " << WSAGetLastError() << std::endl;
        return false;
    }

    return true;
}

void IrcClient::ThreadProc()
{
    char buffer[4096];

    while (m_running.load() && !m_shouldStop.load())
    {
        int bytesReceived = recv(m_socket, buffer, sizeof(buffer) - 1, 0);

        if (bytesReceived > 0)
        {
            buffer[bytesReceived] = '\0';
            m_receiveBuffer.append(buffer);

            size_t pos;
            while ((pos = m_receiveBuffer.find("\r\n")) != std::string::npos)
            {
                std::string line = m_receiveBuffer.substr(0, pos);
                m_receiveBuffer.erase(0, pos + 2);

                HandleLine(line);
            }
        }
        else if (bytesReceived == 0)
        {
            std::cout << "[INFO] Server closed connection" << std::endl;
            break;
        }
        else
        {
            int error = WSAGetLastError();
            if (error != WSAEWOULDBLOCK)
            {
                std::cerr << "[ERROR] recv failed: " << error << std::endl;
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    }
}

bool IrcClient::HandleLine(const std::string& line)
{
    if (line.empty())
        return true;

    if (line.substr(0, 4) == "PING")
    {
        std::string pong = "PONG" + line.substr(4) + "\r\n";
        SendRaw(pong);
        return true;
    }

    size_t pos = line.find("PRIVMSG");
    if (pos != std::string::npos)
    {
        std::string message = ParseChatMessage(line);
        if (!message.empty())
        {
            std::string userName;

            if (line[0] == ':')
            {
                size_t userEnd = line.find('!');
                if (userEnd != std::string::npos)
                {
                    userName = line.substr(1, userEnd - 1);
                }
            }

            ChatMessage chatMsg;
            chatMsg.rawUtf8 = message;
            chatMsg.userName = userName;
            chatMsg.receivedTime = std::chrono::steady_clock::now();

            m_messageQueue.Push(chatMsg);

            std::cout << "[CHAT] " << userName << ": " << message << std::endl;
        }
    }

    return true;
}

std::string IrcClient::ParseChatMessage(const std::string& line)
{
    size_t msgStart = line.find(" :", line.find("PRIVMSG"));
    if (msgStart != std::string::npos)
    {
        return line.substr(msgStart + 2);
    }
    return "";
}