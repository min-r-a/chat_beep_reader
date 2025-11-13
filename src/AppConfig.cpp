#include "AppConfig.h"
#include <fstream>
#include "json.hpp"

using json = nlohmann::json;

bool AppConfig::Load(const std::string& path)
{
    std::ifstream ifs(path);
    if (!ifs)
        return false;

    try
    {
        json j;
        ifs >> j;

        if (j.contains("twitch"))
        {
            auto jt = j["twitch"];
            twitch.server    = jt.value("server", twitch.server);
            twitch.port      = jt.value("port", twitch.port);
            twitch.username  = jt.value("username", "");
            twitch.oauthToken = jt.value("oauth_token", "");
            twitch.channel   = jt.value("channel", "");
        }

        if (j.contains("audio"))
        {
            auto ja = j["audio"];
            audio.sampleRate         = ja.value("sample_rate", audio.sampleRate);
            audio.baseFrequency      = ja.value("base_frequency", audio.baseFrequency);
            audio.pitchRandomMin     = ja.value("pitch_random_min", audio.pitchRandomMin);
            audio.pitchRandomMax     = ja.value("pitch_random_max", audio.pitchRandomMax);
            audio.maxConcurrentVoices = ja.value("max_concurrent_voices", audio.maxConcurrentVoices);
            audio.blockDurationMs    = ja.value("block_duration_ms", audio.blockDurationMs);
        }

        if (j.contains("mecab"))
        {
            auto jm = j["mecab"];
            mecab.rcfile = jm.value("rcfile", "");
            mecab.dicdir = jm.value("dicdir", "");
        }

        return true;
    }
    catch (const std::exception&)
    {
        return false;
    }
}

bool AppConfig::Save(const std::string& path) const
{
    try
    {
        json j;
        j["twitch"] = {
            { "server", twitch.server },
            { "port", twitch.port },
            { "username", twitch.username },
            { "oauth_token", twitch.oauthToken },
            { "channel", twitch.channel }
        };

        j["audio"] = {
            { "sample_rate", audio.sampleRate },
            { "base_frequency", audio.baseFrequency },
            { "pitch_random_min", audio.pitchRandomMin },
            { "pitch_random_max", audio.pitchRandomMax },
            { "max_concurrent_voices", audio.maxConcurrentVoices },
            { "block_duration_ms", audio.blockDurationMs }
        };

        j["mecab"] = {
            { "rcfile", mecab.rcfile },
            { "dicdir", mecab.dicdir }
        };

        std::ofstream ofs(path);
        if (!ofs)
            return false;

        ofs << j.dump(4);
        return true;
    }
    catch (const std::exception&)
    {
        return false;
    }
}