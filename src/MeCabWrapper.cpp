#include "MeCabWrapper.h"
#include <mecab.h>
#include <iostream>
#include <sstream>

MeCabWrapper::MeCabWrapper()
{
}

MeCabWrapper::~MeCabWrapper()
{
    Finalize();
}

bool MeCabWrapper::Initialize(const AppConfig::MeCabConfig& config)
{
    std::string args;

    if (!config.rcfile.empty())
    {
        args += "-r \"" + config.rcfile + "\" ";
    }
    if (!config.dicdir.empty())
    {
        args += "-d \"" + config.dicdir + "\" ";
    }

    m_mecab = mecab_new2(args.c_str());
    if (!m_mecab)
    {
        std::cerr << "[ERROR] MeCab initialization failed: " << mecab_strerror(nullptr) << std::endl;
        return false;
    }

    std::cout << "[INFO] MeCab initialized successfully" << std::endl;
    return true;
}

void MeCabWrapper::Finalize()
{
    if (m_mecab)
    {
        mecab_destroy(m_mecab);
        m_mecab = nullptr;
    }
}

bool MeCabWrapper::Analyze(const std::string& utf8Text,
                           std::vector<std::string>& outTokens)
{
    if (!m_mecab || utf8Text.empty())
        return false;

    const char* result = mecab_sparse_tostr(m_mecab, utf8Text.c_str());
    if (!result)
    {
        std::cerr << "[ERROR] MeCab analysis failed: " << mecab_strerror(m_mecab) << std::endl;
        return false;
    }

    outTokens.clear();

    std::istringstream stream(result);
    std::string line;

    while (std::getline(stream, line))
    {
        if (line == "EOS" || line.empty())
            break;

        auto pos = line.find('\t');
        if (pos != std::string::npos)
        {
            std::string surface = line.substr(0, pos);
            if (!surface.empty())
            {
                outTokens.push_back(surface);
            }
        }
    }

    return true;
}