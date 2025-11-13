#include <windows.h>
#include <iostream>
#include "MainWindow.h"

int APIENTRY WinMain(HINSTANCE hInstance,
                     HINSTANCE hPrevInstance,
                     LPSTR     lpCmdLine,
                     int       nCmdShow)
{
    AllocConsole();
    FILE* pCout = nullptr;
    FILE* pCerr = nullptr;
    freopen_s(&pCout, "CONOUT$", "w", stdout);
    freopen_s(&pCerr, "CONOUT$", "w", stderr);

    std::cout << "[INFO] Twitch Chat Beep Reader starting..." << std::endl;

    MainWindow window;
    if (!window.Create(hInstance))
    {
        std::cerr << "[ERROR] Failed to create main window" << std::endl;
        FreeConsole();
        return -1;
    }

    window.Show(nCmdShow);

    int result = window.MessageLoop();

    std::cout << "[INFO] Application shutting down" << std::endl;

    if (pCout) fclose(pCout);
    if (pCerr) fclose(pCerr);
    FreeConsole();

    return result;
}