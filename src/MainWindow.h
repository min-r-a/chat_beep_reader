#pragma once

#include <windows.h>
#include <memory>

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
    void OnCommand(WPARAM wParam, LPARAM lParam);
    void OnConnectButton();
    void OnDisconnectButton();
    void OnSaveConfigButton();

    void LoadConfig();
    void SaveConfig();
    void UpdateConnectionStatus(bool connected);

private:
    enum
    {
        ID_EDIT_USERNAME = 1001,
        ID_EDIT_OAUTH    = 1002,
        ID_EDIT_CHANNEL  = 1003,
        ID_BTN_CONNECT   = 1004,
        ID_BTN_DISCONNECT = 1005,
        ID_BTN_SAVE_CONFIG = 1006,
        ID_STATIC_STATUS = 1007
    };

    HWND m_hWnd = nullptr;
    HINSTANCE m_hInstance = nullptr;

    HWND m_editUsername = nullptr;
    HWND m_editOAuth    = nullptr;
    HWND m_editChannel  = nullptr;
    HWND m_buttonConnect   = nullptr;
    HWND m_buttonDisconnect = nullptr;
    HWND m_buttonSaveConfig = nullptr;
    HWND m_staticStatus = nullptr;

    AppConfig m_config;

    ConcurrentQueue<ChatMessage> m_messageQueue;

    MeCabWrapper     m_mecab;
    AudioEngine      m_audio;
    std::unique_ptr<IrcClient>       m_ircClient;
    std::unique_ptr<MessageProcessor> m_messageProcessor;

    bool m_connected = false;
};