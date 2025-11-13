#include "MainWindow.h"
#include <string>
#include <iostream>
#include <commctrl.h>

#pragma comment(lib, "comctl32.lib")

MainWindow::MainWindow()
{
}

MainWindow::~MainWindow()
{
    if (m_messageProcessor)
    {
        m_messageProcessor->Stop();
    }
    if (m_ircClient)
    {
        m_ircClient->Stop();
    }
}

bool MainWindow::Create(HINSTANCE hInstance)
{
    m_hInstance = hInstance;

    InitCommonControls();

    WNDCLASS wc = {};
    wc.lpfnWndProc   = MainWindow::WndProc;
    wc.hInstance     = hInstance;
    wc.hCursor       = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = TEXT("TwitchChatBeepReader");

    if (!RegisterClass(&wc))
    {
        std::cerr << "[ERROR] RegisterClass failed" << std::endl;
        return false;
    }

    m_hWnd = CreateWindow(
        wc.lpszClassName,
        TEXT("Twitch Chat Beep Reader"),
        WS_OVERLAPPEDWINDOW & ~WS_THICKFRAME & ~WS_MAXIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT,
        500, 400,
        nullptr,
        nullptr,
        hInstance,
        this);

    if (!m_hWnd)
    {
        std::cerr << "[ERROR] CreateWindow failed" << std::endl;
        return false;
    }

    return true;
}

void MainWindow::Show(int nCmdShow)
{
    ShowWindow(m_hWnd, nCmdShow);
    UpdateWindow(m_hWnd);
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

    case WM_COMMAND:
        OnCommand(wParam, lParam);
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

    int y = 20;

    CreateWindow(TEXT("STATIC"), TEXT("Twitch Username:"),
        WS_VISIBLE | WS_CHILD,
        20, y, 120, 20,
        m_hWnd, nullptr, m_hInstance, nullptr);

    m_editUsername = CreateWindow(TEXT("EDIT"), nullptr,
        WS_VISIBLE | WS_CHILD | WS_BORDER,
        150, y, 300, 25,
        m_hWnd, (HMENU)ID_EDIT_USERNAME, m_hInstance, nullptr);

    y += 35;

    CreateWindow(TEXT("STATIC"), TEXT("OAuth Token:"),
        WS_VISIBLE | WS_CHILD,
        20, y, 120, 20,
        m_hWnd, nullptr, m_hInstance, nullptr);

    m_editOAuth = CreateWindow(TEXT("EDIT"), nullptr,
        WS_VISIBLE | WS_CHILD | WS_BORDER | ES_PASSWORD,
        150, y, 300, 25,
        m_hWnd, (HMENU)ID_EDIT_OAUTH, m_hInstance, nullptr);

    y += 35;

    CreateWindow(TEXT("STATIC"), TEXT("Channel:"),
        WS_VISIBLE | WS_CHILD,
        20, y, 120, 20,
        m_hWnd, nullptr, m_hInstance, nullptr);

    m_editChannel = CreateWindow(TEXT("EDIT"), nullptr,
        WS_VISIBLE | WS_CHILD | WS_BORDER,
        150, y, 300, 25,
        m_hWnd, (HMENU)ID_EDIT_CHANNEL, m_hInstance, nullptr);

    y += 45;

    m_buttonConnect = CreateWindow(TEXT("BUTTON"), TEXT("Connect"),
        WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
        20, y, 100, 30,
        m_hWnd, (HMENU)ID_BTN_CONNECT, m_hInstance, nullptr);

    m_buttonDisconnect = CreateWindow(TEXT("BUTTON"), TEXT("Disconnect"),
        WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
        130, y, 100, 30,
        m_hWnd, (HMENU)ID_BTN_DISCONNECT, m_hInstance, nullptr);

    m_buttonSaveConfig = CreateWindow(TEXT("BUTTON"), TEXT("Save Config"),
        WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
        240, y, 100, 30,
        m_hWnd, (HMENU)ID_BTN_SAVE_CONFIG, m_hInstance, nullptr);

    y += 45;

    CreateWindow(TEXT("STATIC"), TEXT("Status:"),
        WS_VISIBLE | WS_CHILD,
        20, y, 60, 20,
        m_hWnd, nullptr, m_hInstance, nullptr);

    m_staticStatus = CreateWindow(TEXT("STATIC"), TEXT("Disconnected"),
        WS_VISIBLE | WS_CHILD,
        90, y, 300, 20,
        m_hWnd, (HMENU)ID_STATIC_STATUS, m_hInstance, nullptr);

    SetWindowText(m_editUsername, m_config.twitch.username.c_str());
    SetWindowText(m_editOAuth, m_config.twitch.oauthToken.c_str());
    SetWindowText(m_editChannel, m_config.twitch.channel.c_str());

    EnableWindow(m_buttonDisconnect, FALSE);

    if (!m_audio.Initialize(m_config.audio))
    {
        MessageBox(m_hWnd, TEXT("Failed to initialize audio engine"), TEXT("Error"), MB_OK | MB_ICONERROR);
    }

    if (!m_mecab.Initialize(m_config.mecab))
    {
        MessageBox(m_hWnd, TEXT("Failed to initialize MeCab.\nPlease check that MeCab is installed."), TEXT("Warning"), MB_OK | MB_ICONWARNING);
    }

    HFONT hFont = CreateFont(16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        DEFAULT_QUALITY, DEFAULT_PITCH | FF_DONTCARE, TEXT("Segoe UI"));

    if (hFont)
    {
        SendMessage(m_editUsername, WM_SETFONT, (WPARAM)hFont, TRUE);
        SendMessage(m_editOAuth, WM_SETFONT, (WPARAM)hFont, TRUE);
        SendMessage(m_editChannel, WM_SETFONT, (WPARAM)hFont, TRUE);
        SendMessage(m_buttonConnect, WM_SETFONT, (WPARAM)hFont, TRUE);
        SendMessage(m_buttonDisconnect, WM_SETFONT, (WPARAM)hFont, TRUE);
        SendMessage(m_buttonSaveConfig, WM_SETFONT, (WPARAM)hFont, TRUE);
    }
}

void MainWindow::OnDestroy()
{
    if (m_messageProcessor)
    {
        m_messageProcessor->Stop();
        m_messageProcessor.reset();
    }

    if (m_ircClient)
    {
        m_ircClient->Stop();
        m_ircClient.reset();
    }

    m_audio.Shutdown();
    m_mecab.Finalize();
}

void MainWindow::OnCommand(WPARAM wParam, LPARAM lParam)
{
    switch (LOWORD(wParam))
    {
    case ID_BTN_CONNECT:
        OnConnectButton();
        break;

    case ID_BTN_DISCONNECT:
        OnDisconnectButton();
        break;

    case ID_BTN_SAVE_CONFIG:
        OnSaveConfigButton();
        break;
    }
}

void MainWindow::OnConnectButton()
{
    if (m_ircClient)
        return;

    char buffer[512];

    GetWindowTextA(m_editUsername, buffer, sizeof(buffer));
    m_config.twitch.username = buffer;

    GetWindowTextA(m_editOAuth, buffer, sizeof(buffer));
    m_config.twitch.oauthToken = buffer;

    GetWindowTextA(m_editChannel, buffer, sizeof(buffer));
    m_config.twitch.channel = buffer;

    if (m_config.twitch.username.empty() ||
        m_config.twitch.oauthToken.empty() ||
        m_config.twitch.channel.empty())
    {
        MessageBox(m_hWnd, TEXT("Please fill in all fields"), TEXT("Error"), MB_OK | MB_ICONERROR);
        return;
    }

    m_ircClient = std::make_unique<IrcClient>(m_config.twitch, m_messageQueue);
    if (!m_ircClient->Start())
    {
        MessageBox(m_hWnd, TEXT("Failed to connect to Twitch IRC"), TEXT("Error"), MB_OK | MB_ICONERROR);
        m_ircClient.reset();
        return;
    }

    m_messageProcessor = std::make_unique<MessageProcessor>(m_messageQueue, m_mecab, m_audio, m_config.audio);
    m_messageProcessor->Start();

    UpdateConnectionStatus(true);
}

void MainWindow::OnDisconnectButton()
{
    if (m_messageProcessor)
    {
        m_messageProcessor->Stop();
        m_messageProcessor.reset();
    }

    if (m_ircClient)
    {
        m_ircClient->Stop();
        m_ircClient.reset();
    }

    UpdateConnectionStatus(false);
}

void MainWindow::OnSaveConfigButton()
{
    char buffer[512];

    GetWindowTextA(m_editUsername, buffer, sizeof(buffer));
    m_config.twitch.username = buffer;

    GetWindowTextA(m_editOAuth, buffer, sizeof(buffer));
    m_config.twitch.oauthToken = buffer;

    GetWindowTextA(m_editChannel, buffer, sizeof(buffer));
    m_config.twitch.channel = buffer;

    SaveConfig();

    MessageBox(m_hWnd, TEXT("Configuration saved"), TEXT("Info"), MB_OK | MB_ICONINFORMATION);
}

void MainWindow::LoadConfig()
{
    if (!m_config.Load("config.json"))
    {
        std::cout << "[WARN] Failed to load config.json, using defaults" << std::endl;
    }
}

void MainWindow::SaveConfig()
{
    if (!m_config.Save("config.json"))
    {
        std::cerr << "[ERROR] Failed to save config.json" << std::endl;
    }
}

void MainWindow::UpdateConnectionStatus(bool connected)
{
    m_connected = connected;

    if (connected)
    {
        SetWindowText(m_staticStatus, TEXT("Connected"));
        EnableWindow(m_buttonConnect, FALSE);
        EnableWindow(m_buttonDisconnect, TRUE);
        EnableWindow(m_editUsername, FALSE);
        EnableWindow(m_editOAuth, FALSE);
        EnableWindow(m_editChannel, FALSE);
    }
    else
    {
        SetWindowText(m_staticStatus, TEXT("Disconnected"));
        EnableWindow(m_buttonConnect, TRUE);
        EnableWindow(m_buttonDisconnect, FALSE);
        EnableWindow(m_editUsername, TRUE);
        EnableWindow(m_editOAuth, TRUE);
        EnableWindow(m_editChannel, TRUE);
    }
}