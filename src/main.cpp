#include "repl.h"
#include "websvr.h"
#include "gamma.h"
#include "tray.h"

#include <thread>
#include <iostream>
#include <windows.h>
#include <string>

static void RegisterUriScheme()
{
    char exePath[MAX_PATH];
    GetModuleFileNameA(NULL, exePath, MAX_PATH);
    std::string cmd = std::string("\"") + exePath + "\" \"%1\"";

    // Check existing registration
    HKEY hKey;
    bool needsUpdate = true;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\Classes\\gapanext\\shell\\open\\command", 0, KEY_READ, &hKey) ==
        ERROR_SUCCESS)
    {
        char existing[1024];
        DWORD size = sizeof(existing);
        DWORD type;
        if (RegQueryValueExA(hKey, NULL, NULL, &type, (LPBYTE)existing, &size) == ERROR_SUCCESS)
        {
            if (type == REG_SZ && cmd == std::string(existing))
                needsUpdate = false;
        }
        RegCloseKey(hKey);
    }

    if (!needsUpdate)
        return;

    std::cout << "Registering gapanext:// URI scheme..." << std::endl;

    if (RegCreateKeyExA(HKEY_CURRENT_USER, "Software\\Classes\\gapanext", 0, NULL, 0, KEY_WRITE, NULL, &hKey, NULL) ==
        ERROR_SUCCESS)
    {
        const char* desc = "URL:gapaNEXT Protocol";
        RegSetValueExA(hKey, NULL, 0, REG_SZ, (LPBYTE)desc, (DWORD)strlen(desc) + 1);
        RegSetValueExA(hKey, "URL Protocol", 0, REG_SZ, (LPBYTE) "", 1);
        RegCloseKey(hKey);
    }

    if (RegCreateKeyExA(HKEY_CURRENT_USER, "Software\\Classes\\gapanext\\shell\\open\\command", 0, NULL, 0, KEY_WRITE,
                        NULL, &hKey, NULL) == ERROR_SUCCESS)
    {
        RegSetValueExA(hKey, NULL, 0, REG_SZ, (LPBYTE)cmd.c_str(), (DWORD)cmd.size() + 1);
        RegCloseKey(hKey);
    }
}

int main(int argc, char* argv[])
{
    // Ensure CWD is the exe's directory (URI launches may inherit wrong CWD)
    char exePath[MAX_PATH];
    GetModuleFileNameA(NULL, exePath, MAX_PATH);
    std::string exeDir(exePath);
    exeDir.resize(exeDir.rfind('\\'));
    SetCurrentDirectoryA(exeDir.c_str());

    int port = 9980;
    bool launchedFromUri = false;

    if (argc >= 2)
    {
        if (strncmp(argv[1], "gapanext://", 11) == 0)
            launchedFromUri = true;
        else
            port = atoi(argv[1]);
    }
    if (port < 1 || port > 65535)
        port = 9980;

    HANDLE hMutex = CreateMutexA(NULL, FALSE, "gapaNEXT_SingleInstance");
    if (GetLastError() == ERROR_ALREADY_EXISTS)
    {
        if (!launchedFromUri)
            OpenWebUI(port);
        CloseHandle(hMutex);
        return 0;
    }
    RegisterUriScheme();

    gamma_panel::instance()->apply_shortkeys();
    RunTrayMenu(port);

    if (!launchedFromUri)
    {
        std::thread(
            [port]()
            {
                Sleep(800);
                OpenWebUI(port);
            })
            .detach();
    }

#ifdef GAPA_REPL
    std::thread webThread([port]() { RunWebServer(port); });
    RunREPL();
    StopWebServer();
    webThread.join();
#else
    RunWebServer(port);
#endif
    StopTrayMenu();

    std::cout << "Shutting down safely... ";
    gamma_panel::release();
    std::cout << "OK." << std::endl;

    return 0;
}
