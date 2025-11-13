#pragma once

#include <string>
#include <vector>
#include "AppConfig.h"

struct mecab_t;

class MeCabWrapper
{
public:
    MeCabWrapper();
    ~MeCabWrapper();

    bool Initialize(const AppConfig::MeCabConfig& config);
    void Finalize();

    bool Analyze(const std::string& utf8Text,
                 std::vector<std::string>& outTokens);

    bool IsInitialized() const { return m_mecab != nullptr; }

private:
    mecab_t* m_mecab = nullptr;
};