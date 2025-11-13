#pragma once

#include <string>
#include <chrono>

struct ChatMessage
{
    std::string rawUtf8;
    std::string userName;
    std::chrono::steady_clock::time_point receivedTime;
};