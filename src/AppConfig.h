#pragma once

#include <string>

struct AppConfig
{
    struct TwitchConfig
    {
        std::string server = "irc.chat.twitch.tv";
        int         port   = 6667;
        std::string username;
        std::string oauthToken;
        std::string channel;
    } twitch;

    struct AudioConfig
    {
        int   sampleRate         = 48000;
        float baseFrequency      = 800.0f;
        float pitchRandomMin     = 0.88f;
        float pitchRandomMax     = 1.12f;
        int   maxConcurrentVoices = 10;
        int   blockDurationMs    = 20;
    } audio;

    struct MeCabConfig
    {
        std::string rcfile;
        std::string dicdir;
    } mecab;

    bool Load(const std::string& path);
    bool Save(const std::string& path) const;
};