1. クラス設計（役割と関係）
1.1 AppConfig

責務

config.json の読み込み・書き込み

Twitch 接続やオーディオ、MeCab のパラメータを一元管理

主なフィールド

Twitch:

server, port, username, oauthToken, channel

Audio:

sampleRate, baseFrequency, pitchRandomMin, pitchRandomMax, maxConcurrentVoices, blockDurationMs

MeCab:

rcfile, dicdir

利用される場所

MainWindow 起動時にロード

IrcClient, AudioEngine, MeCabWrapper の初期化に使用

1.2 ChatMessage

責務

IRC から取得したチャットメッセージのデータ表現

単純な POD struct

フィールド

std::string rawUtf8;

std::string userName;

std::chrono::steady_clock::time_point receivedTime;

1.3 ConcurrentQueue<T>

責務

スレッド間でチャットメッセージを安全に渡す

IrcClient → MessageProcessor への橋渡し

メソッド

void Push(const T&);

bool TryPop(T&);

T PopBlocking();

1.4 IrcClient

責務

Twitch IRC への接続・受信ループ

PRIVMSG を ChatMessage にして ConcurrentQueue<ChatMessage> に流す

主なメソッド

bool Start();

void Stop();

bool IsRunning() const;

内部

TCP ソケット（WinSock2）

受信スレッド（std::thread）

AppConfig から接続情報を取得

1.5 MeCabWrapper

責務

MeCab API の RAII ラッパ

UTF-8 入力メッセージ → トークン列（surface）に分解

主なメソッド

bool Initialize(const AppConfig&);

bool Analyze(const std::string& utf8Text, std::vector<std::string>& outTokens);

1.6 AudioEngine

責務

XAudio2 の初期化・終了管理

MasteringVoice の管理

メッセージ単位の SourceVoice を生成・破棄

同時再生上限（10）の管理

主なメソッド

bool Initialize(const AppConfig&);

void Shutdown();

void PlayMessageBuffer(const std::vector<int16_t>& samples);
（内部で SourceVoice を作って再生）

1.7 MessageProcessor

責務

ConcurrentQueue<ChatMessage> からメッセージを取得

MeCabWrapper で文節（トークン）に分解

各トークンをもとに音声バッファ生成

文字数 × 20ms サイン波 + 文節間 20ms 無音

AudioEngine にバッファを渡して再生

自前のスレッドで動作

主なメソッド

bool Start();

void Stop();

1.8 MainWindow

責務

Win32 のウィンドウ生成、GUI コントロール

接続ボタン／切断ボタン／設定保存ボタンなどを提供

AppConfig / IrcClient / MessageProcessor / AudioEngine を保持して制御

主なメソッド

bool Create(HINSTANCE hInstance);

void Show(int nCmdShow);

HWND GetHwnd() const;

静的 LRESULT CALLBACK WndProc(...)

2. ファイル構成案
src/
  main.cpp

  AppConfig.h
  AppConfig.cpp

  ChatMessage.h

  ConcurrentQueue.h

  IrcClient.h
  IrcClient.cpp

  MeCabWrapper.h
  MeCabWrapper.cpp

  AudioEngine.h
  AudioEngine.cpp

  MessageProcessor.h
  MessageProcessor.cpp

  MainWindow.h
  MainWindow.cpp

3. ヘッダファイル スケルトン
3.1 ChatMessage.h
#pragma once

#include <string>
#include <chrono>

struct ChatMessage
{
    std::string rawUtf8;
    std::string userName;
    std::chrono::steady_clock::time_point receivedTime;
};

3.2 ConcurrentQueue.h
#pragma once

#include <queue>
#include <mutex>
#include <condition_variable>

template <typename T>
class ConcurrentQueue
{
public:
    void Push(const T& value)
    {
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_queue.push(value);
        }
        m_cv.notify_one();
    }

    bool TryPop(T& out)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_queue.empty())
            return false;
        out = std::move(m_queue.front());
        m_queue.pop();
        return true;
    }

    T PopBlocking()
    {
        std::unique_lock<std::mutex> lock(m_mutex);
        m_cv.wait(lock, [this] { return !m_queue.empty() || m_stopped; });
        if (m_queue.empty())
        {
            // 停止後に呼ばれた場合。呼び出し側で扱う。
            return T{};
        }
        T value = std::move(m_queue.front());
        m_queue.pop();
        return value;
    }

    void Stop()
    {
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_stopped = true;
        }
        m_cv.notify_all();
    }

private:
    std::queue<T> m_queue;
    std::mutex m_mutex;
    std::condition_variable m_cv;
    bool m_stopped{ false };
};

3.3 AppConfig.h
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

3.4 IrcClient.h
#pragma once

#include <string>
#include <thread>
#include <atomic>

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

private:
    AppConfig::TwitchConfig       m_config;
    ConcurrentQueue<ChatMessage>& m_messageQueue;

    std::thread m_thread;
    std::atomic<bool> m_running{ false };

    // ソケットハンドル (SOCKET 型など)
    int m_socket = -1; // 実際は SOCKET を使う（WinSock2）
};

3.5 MeCabWrapper.h
#pragma once

#include <string>
#include <vector>

#include "AppConfig.h"

struct mecab_t; // 前方宣言（実際は <mecab.h> を include）

class MeCabWrapper
{
public:
    MeCabWrapper();
    ~MeCabWrapper();

    bool Initialize(const AppConfig::MeCabConfig& config);
    void Finalize();

    // UTF-8 テキストをトークン（表層形）列に分解
    bool Analyze(const std::string& utf8Text,
                 std::vector<std::string>& outTokens);

    bool IsInitialized() const { return m_mecab != nullptr; }

private:
    mecab_t* m_mecab = nullptr;
};

3.6 AudioEngine.h
#pragma once

#include <vector>
#include <memory>
#include <mutex>
#include <chrono>

#include <xaudio2.h>
#include "AppConfig.h"

class AudioEngine
{
public:
    AudioEngine();
    ~AudioEngine();

    bool Initialize(const AppConfig::AudioConfig& config);
    void Shutdown();

    // 生成済みサンプルバッファ（16bit PCM Mono）
    void PlayMessageBuffer(const std::vector<int16_t>& samples);

private:
    struct VoiceEntry
    {
        IXAudio2SourceVoice* voice = nullptr;
        std::chrono::steady_clock::time_point startTime;
    };

    void RemoveFinishedVoices();
    void StopOldestVoiceIfNeeded();

private:
    AppConfig::AudioConfig m_config;

    IXAudio2*             m_xaudio2        = nullptr;
    IXAudio2MasteringVoice* m_masterVoice  = nullptr;

    std::mutex            m_voiceMutex;
    std::vector<VoiceEntry> m_voices;
};

3.7 MessageProcessor.h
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

3.8 MainWindow.h
#pragma once

#include <windows.h>

#include "AppConfig.h"
#include "IrcClient.h"
#include "MeCabWrapper.h"
#include "AudioEngine.h"
#include "MessageProcessor.h"
#include "ConcurrentQueue.h"
#include "ChatMessage.h"

class MainWindow
{
public:
    MainWindow();
    ~MainWindow();

    bool Create(HINSTANCE hInstance);
    void Show(int nCmdShow);
    HWND GetHwnd() const { return m_hWnd; }

    int MessageLoop();

private:
    static LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam);

    void OnCreate();
    void OnDestroy();
    void OnConnectButton();
    void OnDisconnectButton();
    void OnSaveConfigButton();

    void LoadConfig();
    void SaveConfig();

private:
    HWND m_hWnd = nullptr;

    // GUI コントロール用 HWND など
    HWND m_editUsername = nullptr;
    HWND m_editOAuth    = nullptr;
    HWND m_editChannel  = nullptr;
    HWND m_buttonConnect   = nullptr;
    HWND m_buttonDisconnect = nullptr;
    HWND m_buttonSaveConfig = nullptr;

    AppConfig m_config;

    ConcurrentQueue<ChatMessage> m_messageQueue;

    MeCabWrapper     m_mecab;
    AudioEngine      m_audio;
    IrcClient*       m_ircClient = nullptr;         // Start 時に new
    MessageProcessor* m_messageProcessor = nullptr; // Start 時に new
};

4. cpp スケルトン
4.1 AppConfig.cpp
#include "AppConfig.h"
#include <fstream>
// nlohmann::json を使う想定
#include "json.hpp"

using json = nlohmann::json;

bool AppConfig::Load(const std::string& path)
{
    std::ifstream ifs(path);
    if (!ifs)
        return false;

    json j;
    ifs >> j;

    auto jt = j["twitch"];
    twitch.server    = jt.value("server", twitch.server);
    twitch.port      = jt.value("port", twitch.port);
    twitch.username  = jt.value("username", "");
    twitch.oauthToken = jt.value("oauth_token", "");
    twitch.channel   = jt.value("channel", "");

    auto ja = j["audio"];
    audio.sampleRate         = ja.value("sample_rate", audio.sampleRate);
    audio.baseFrequency      = ja.value("base_frequency", audio.baseFrequency);
    audio.pitchRandomMin     = ja.value("pitch_random_min", audio.pitchRandomMin);
    audio.pitchRandomMax     = ja.value("pitch_random_max", audio.pitchRandomMax);
    audio.maxConcurrentVoices = ja.value("max_concurrent_voices", audio.maxConcurrentVoices);
    audio.blockDurationMs    = ja.value("block_duration_ms", audio.blockDurationMs);

    auto jm = j["mecab"];
    mecab.rcfile = jm.value("rcfile", "");
    mecab.dicdir = jm.value("dicdir", "");

    return true;
}

bool AppConfig::Save(const std::string& path) const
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

4.2 IrcClient.cpp（ざっくり）
#include "IrcClient.h"
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iostream>

#pragma comment(lib, "ws2_32.lib")

IrcClient::IrcClient(const AppConfig::TwitchConfig& config,
                     ConcurrentQueue<ChatMessage>& messageQueue)
    : m_config(config)
    , m_messageQueue(messageQueue)
{
}

IrcClient::~IrcClient()
{
    Stop();
}

bool IrcClient::Start()
{
    if (m_running.load())
        return false;

    if (!Connect())
        return false;

    m_running.store(true);
    m_thread = std::thread(&IrcClient::ThreadProc, this);
    return true;
}

void IrcClient::Stop()
{
    if (!m_running.exchange(false))
        return;

    // ソケットをシャットダウンして受信を中断
    Disconnect();

    if (m_thread.joinable())
        m_thread.join();
}

bool IrcClient::Connect()
{
    // WinSock 初期化はどこかで 1 回だけ行う（省略）
    // m_socket の生成、接続処理（省略）

    // PASS, NICK, JOIN を送信
    SendRaw("PASS " + m_config.oauthToken + "\r\n");
    SendRaw("NICK " + m_config.username + "\r\n");
    SendRaw("JOIN #" + m_config.channel + "\r\n");

    return true;
}

void IrcClient::Disconnect()
{
    // ソケットクローズ（省略）
}

bool IrcClient::SendRaw(const std::string& line)
{
    // send(m_socket, line.c_str(), line.size(), 0);
    return true;
}

void IrcClient::ThreadProc()
{
    // recv ループ
    // バッファに受信し、\r\n で区切って 1 行ずつ HandleLine に渡す
    // PING への応答などをここで行う
}

bool IrcClient::HandleLine(const std::string& line)
{
    // PING :tmi.twitch.tv → PONG 返信
    // PRIVMSG 行をパースし ChatMessage をキューへ
    return true;
}

4.3 MeCabWrapper.cpp
#include "MeCabWrapper.h"
#include <mecab.h>
#include <iostream>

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
        std::cerr << "MeCab init failed" << std::endl;
        return false;
    }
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
    if (!m_mecab)
        return false;

    const char* result = mecab_sparse_tostr(m_mecab, utf8Text.c_str());
    if (!result)
        return false;

    outTokens.clear();

    // 1 行ずつ走査（簡易実装）
    std::string line;
    for (const char* p = result; *p; ++p)
    {
        if (*p == '\n')
        {
            if (line == "EOS")
                break;

            auto pos = line.find('\t');
            if (pos != std::string::npos)
            {
                std::string surface = line.substr(0, pos);
                outTokens.push_back(surface);
            }
            line.clear();
        }
        else
        {
            line.push_back(*p);
        }
    }
    return true;
}

4.4 AudioEngine.cpp（骨組み）
#include "AudioEngine.h"
#include <iostream>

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

    HRESULT hr = XAudio2Create(&m_xaudio2, 0, XAUDIO2_DEFAULT_PROCESSOR);
    if (FAILED(hr))
    {
        std::cerr << "XAudio2Create failed" << std::endl;
        return false;
    }

    hr = m_xaudio2->CreateMasteringVoice(&m_masterVoice);
    if (FAILED(hr))
    {
        std::cerr << "CreateMasteringVoice failed" << std::endl;
        return false;
    }

    return true;
}

void AudioEngine::Shutdown()
{
    std::lock_guard<std::mutex> lock(m_voiceMutex);
    for (auto& v : m_voices)
    {
        if (v.voice)
        {
            v.voice->Stop();
            v.voice->DestroyVoice();
        }
    }
    m_voices.clear();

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

    IXAudio2SourceVoice* sourceVoice = nullptr;
    HRESULT hr = m_xaudio2->CreateSourceVoice(&sourceVoice, &wfx);
    if (FAILED(hr))
    {
        std::cerr << "CreateSourceVoice failed" << std::endl;
        return;
    }

    XAUDIO2_BUFFER buffer = {};
    buffer.AudioBytes = static_cast<UINT32>(samples.size() * sizeof(int16_t));
    buffer.pAudioData = reinterpret_cast<const BYTE*>(samples.data());
    buffer.Flags      = XAUDIO2_END_OF_STREAM;

    hr = sourceVoice->SubmitSourceBuffer(&buffer);
    if (FAILED(hr))
    {
        std::cerr << "SubmitSourceBuffer failed" << std::endl;
        sourceVoice->DestroyVoice();
        return;
    }

    hr = sourceVoice->Start(0);
    if (FAILED(hr))
    {
        std::cerr << "SourceVoice Start failed" << std::endl;
        sourceVoice->DestroyVoice();
        return;
    }

    std::lock_guard<std::mutex> lock(m_voiceMutex);
    VoiceEntry entry;
    entry.voice     = sourceVoice;
    entry.startTime = std::chrono::steady_clock::now();
    m_voices.push_back(entry);
}

void AudioEngine::RemoveFinishedVoices()
{
    std::lock_guard<std::mutex> lock(m_voiceMutex);

    auto it = m_voices.begin();
    while (it != m_voices.end())
    {
        XAUDIO2_VOICE_STATE state{};
        it->voice->GetState(&state);
        if (state.BuffersQueued == 0)
        {
            it->voice->Stop();
            it->voice->DestroyVoice();
            it = m_voices.erase(it);
        }
        else
        {
            ++it;
        }
    }
}

void AudioEngine::StopOldestVoiceIfNeeded()
{
    RemoveFinishedVoices();

    std::lock_guard<std::mutex> lock(m_voiceMutex);
    if (static_cast<int>(m_voices.size()) < m_config.maxConcurrentVoices)
        return;

    auto oldestIt = m_voices.begin();
    for (auto it = m_voices.begin(); it != m_voices.end(); ++it)
    {
        if (it->startTime < oldestIt->startTime)
            oldestIt = it;
    }

    oldestIt->voice->Stop();
    oldestIt->voice->DestroyVoice();
    m_voices.erase(oldestIt);
}

4.5 MessageProcessor.cpp（音声生成ロジックの骨）
#include "MessageProcessor.h"
#include <windows.h> // MultiByteToWideChar
#include <cmath>
#include <random>
#include <iostream>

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
    return true;
}

void MessageProcessor::Stop()
{
    if (!m_running.exchange(false))
        return;

    m_queue.Stop();
    if (m_thread.joinable())
        m_thread.join();
}

void MessageProcessor::ThreadProc()
{
    while (m_running.load())
    {
        ChatMessage msg = m_queue.PopBlocking();
        if (!m_running.load())
            break;

        ProcessMessage(msg);
    }
}

void MessageProcessor::ProcessMessage(const ChatMessage& msg)
{
    try
    {
        std::vector<int16_t> samples;
        BuildAudioBuffer(msg.rawUtf8, samples);
        m_audio.PlayMessageBuffer(samples);
    }
    catch (...)
    {
        std::cerr << "ProcessMessage error" << std::endl;
    }
}

void MessageProcessor::BuildAudioBuffer(const std::string& utf8Text,
                                        std::vector<int16_t>& outSamples)
{
    outSamples.clear();

    // 乱数でピッチ決定
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_real_distribution<float> dist(m_audioConfig.pitchRandomMin,
                                               m_audioConfig.pitchRandomMax);
    float pitchFactor = dist(gen);
    float frequency   = m_audioConfig.baseFrequency * pitchFactor;

    // MeCab でトークンに分解
    std::vector<std::string> tokens;
    if (!m_mecab.Analyze(utf8Text, tokens))
        return;

    const int sampleRate = m_audioConfig.sampleRate;
    const int blockSamples = sampleRate * m_audioConfig.blockDurationMs / 1000;

    auto appendSilentBlock = [&](int blocks)
    {
        size_t count = static_cast<size_t>(blocks * blockSamples);
        outSamples.insert(outSamples.end(), count, 0);
    };

    auto appendToneBlock = [&](int blocks)
    {
        const double twoPi = 6.283185307179586;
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

    // 各トークンごとに：
    for (const auto& token : tokens)
    {
        // UTF-8 → UTF-16
        int wideLen = MultiByteToWideChar(CP_UTF8, 0, token.c_str(), -1, nullptr, 0);
        if (wideLen <= 0)
            continue;
        std::wstring wtoken;
        wtoken.resize(wideLen - 1);
        MultiByteToWideChar(CP_UTF8, 0, token.c_str(), -1, &wtoken[0], wideLen);

        int charCount = static_cast<int>(wtoken.size());
        if (charCount <= 0)
            continue;

        appendToneBlock(charCount); // 文字数分 20ms トーン
        appendSilentBlock(1);       // 文節区切りとして 1 ブロック無音
    }
}

4.6 MainWindow.cpp（ざっくり）
#include "MainWindow.h"
#include <string>

MainWindow::MainWindow()
{
}

MainWindow::~MainWindow()
{
    if (m_messageProcessor)
    {
        m_messageProcessor->Stop();
        delete m_messageProcessor;
    }
    if (m_ircClient)
    {
        m_ircClient->Stop();
        delete m_ircClient;
    }
}

bool MainWindow::Create(HINSTANCE hInstance)
{
    WNDCLASS wc = {};
    wc.lpfnWndProc   = MainWindow::WndProc;
    wc.hInstance     = hInstance;
    wc.lpszClassName = TEXT("TwitchChatBeepReader");

    RegisterClass(&wc);

    m_hWnd = CreateWindow(
        wc.lpszClassName,
        TEXT("Twitch Chat Beep Reader"),
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT,
        600, 400,
        nullptr,
        nullptr,
        hInstance,
        this);

    return (m_hWnd != nullptr);
}

void MainWindow::Show(int nCmdShow)
{
    ShowWindow(m_hWnd, nCmdShow);
}

int MainWindow::MessageLoop()
{
    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0))
    {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return static_cast<int>(msg.wParam);
}

LRESULT CALLBACK MainWindow::WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    MainWindow* self = nullptr;

    if (msg == WM_NCCREATE)
    {
        CREATESTRUCT* cs = reinterpret_cast<CREATESTRUCT*>(lParam);
        self = reinterpret_cast<MainWindow*>(cs->lpCreateParams);
        SetWindowLongPtr(hWnd, GWLP_USERDATA, (LONG_PTR)self);
        self->m_hWnd = hWnd;
    }
    else
    {
        self = reinterpret_cast<MainWindow*>(GetWindowLongPtr(hWnd, GWLP_USERDATA));
    }

    if (self)
        return self->HandleMessage(msg, wParam, lParam);

    return DefWindowProc(hWnd, msg, wParam, lParam);
}

LRESULT MainWindow::HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case WM_CREATE:
        OnCreate();
        return 0;
    case WM_DESTROY:
        OnDestroy();
        PostQuitMessage(0);
        return 0;
    default:
        break;
    }
    return DefWindowProc(m_hWnd, msg, wParam, lParam);
}

void MainWindow::OnCreate()
{
    LoadConfig();

    // Edit / Button の作成（CreateWindowEx で GUI パーツ作成）…省略

    // Audio & MeCab 初期化
    m_audio.Initialize(m_config.audio);
    m_mecab.Initialize(m_config.mecab);
}

void MainWindow::OnDestroy()
{
    // 各オブジェクトの Stop はデストラクタで実施
}

void MainWindow::OnConnectButton()
{
    if (m_ircClient)
        return;

    // GUI から username / oauth / channel を m_config へ反映（GetWindowText）
    // 省略

    m_ircClient = new IrcClient(m_config.twitch, m_messageQueue);
    if (!m_ircClient->Start())
    {
        delete m_ircClient;
        m_ircClient = nullptr;
        return;
    }

    m_messageProcessor = new MessageProcessor(m_messageQueue, m_mecab, m_audio, m_config.audio);
    m_messageProcessor->Start();
}

void MainWindow::OnDisconnectButton()
{
    if (m_messageProcessor)
    {
        m_messageProcessor->Stop();
        delete m_messageProcessor;
        m_messageProcessor = nullptr;
    }

    if (m_ircClient)
    {
        m_ircClient->Stop();
        delete m_ircClient;
        m_ircClient = nullptr;
    }
}

void MainWindow::OnSaveConfigButton()
{
    // GUI から m_config に値を反映後
    SaveConfig();
}

void MainWindow::LoadConfig()
{
    m_config.Load("config.json");
}

void MainWindow::SaveConfig()
{
    m_config.Save("config.json");
}

4.7 main.cpp
#include <windows.h>
#include "MainWindow.h"

int APIENTRY WinMain(HINSTANCE hInstance,
                     HINSTANCE hPrevInstance,
                     LPSTR     lpCmdLine,
                     int       nCmdShow)
{
    MainWindow window;
    if (!window.Create(hInstance))
        return -1;

    // コンソールを使う場合
    // AllocConsole();

    window.Show(nCmdShow);
    return window.MessageLoop();
}
