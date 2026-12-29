#include "tray.h"
#include "gamma.h"
#include "foreground.h"
#include "repl.h"
#include "resource.h"
#include "websvr.h"

#include <windows.h>
#include <shellapi.h>
#include <thread>
#include <atomic>
#include <string>
#include <vector>
#include <map>
#include <iostream>

#define IDM_RESET_ALL 1001
#define IDM_RESET_DISP 2000  // + idx into s_displayIndices
#define IDM_PRESET_ALL 3000  // + preset_index
#define IDM_PRESET_DISP 4000 // + preset_index * 100 + idx into s_displayIndices
#define IDM_OPEN_WEBUI 5001
#define IDM_QUIT 5002
#define WM_TRAYMSG (WM_APP + 1)
#define WM_RELOAD_FOREGROUND (WM_APP + 2)

namespace
{

// ---- thread state ----
std::thread s_thread;
std::atomic<bool> s_running{false};
std::atomic<HWND> s_hwnd{nullptr};
int s_port = 9980;
UINT s_taskbarCreated = 0;

// ---- cached state for menu dispatch ----
std::vector<int> s_displayIndices;

// Only the tray thread changes the active rule and its transition state. A timer
// also catches title changes within one HWND (e.g. switching browser tabs).
constexpr UINT_PTR foregroundTimer = 1;
foreground_rule s_rule;
bool s_matched = false;

void UpdateForeground()
{
    bool matched = s_rule.enabled && s_rule.matches_foreground();
    if (matched == s_matched)
        return;
    s_matched = matched;
    auto* panel = gamma_panel::instance();
    if (matched)
        panel->apply_foreground(PresetPath(s_rule.preset), s_rule.display);
    else
        panel->restore_foreground();
}

void ConfigureForeground(HWND hwnd)
{
    KillTimer(hwnd, foregroundTimer);
    if (s_matched)
        gamma_panel::instance()->restore_foreground();
    s_matched = false;
    s_rule = foreground_rule::load();
    if (s_rule.enabled && SetTimer(hwnd, foregroundTimer, 250, nullptr))
        UpdateForeground();
}

// ---- narrow-to-wide helper ----
std::wstring ToWide(const std::string& s, UINT cp = CP_ACP)
{
    if (s.empty())
        return {};
    int len = MultiByteToWideChar(cp, 0, s.c_str(), (int)s.size(), NULL, 0);
    if (len <= 0)
        return {};
    std::wstring ws(len, L'\0');
    MultiByteToWideChar(cp, 0, s.c_str(), (int)s.size(), &ws[0], len);
    return ws;
}

// ---- lang ----
bool IsZhCn()
{
    LANGID id = GetUserDefaultUILanguage();
    return PRIMARYLANGID(id) == LANG_CHINESE;
}

const wchar_t* Tr(const char* key)
{
    static const std::map<std::string, std::pair<const wchar_t*, const wchar_t*>> tbl = {
        {"reset", {L"重置 ", L"Reset "}},
        {"reset_menu", {L"重置", L"Reset"}},
        {"all", {L"全部", L"All"}},
        {"no_presets", {L"没有预设", L"No Presets"}},
        {"open_webui", {L"打开网页界面", L"Open WebUI"}},
        {"quit", {L"退出", L"Quit"}},
    };
    auto it = tbl.find(key);
    if (it == tbl.end())
        return L"?";
    return IsZhCn() ? it->second.first : it->second.second;
}

// ---- tray icon ----
HICON LoadTrayIcon()
{
    HICON h = (HICON)LoadImageW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(IDI_TRAYICON),
                                 IMAGE_ICON, 0, 0, 0);
    return h ? h : LoadIcon(NULL, IDI_APPLICATION);
}

void AddTrayIcon(HWND hwnd)
{
    HICON hIcon = LoadTrayIcon();

    NOTIFYICONDATAW nid = {};
    nid.cbSize = sizeof(nid);
    nid.hWnd = hwnd;
    nid.uID = 1;
    nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    nid.uCallbackMessage = WM_TRAYMSG;
    nid.hIcon = hIcon;
    wcscpy_s(nid.szTip, L"gapaNEXT");

    Shell_NotifyIconW(NIM_ADD, &nid);
    if (hIcon && hIcon != LoadIcon(NULL, IDI_APPLICATION))
        DestroyIcon(hIcon);
}

void RemoveTrayIcon(HWND hwnd)
{
    NOTIFYICONDATAW nid = {};
    nid.cbSize = sizeof(nid);
    nid.hWnd = hwnd;
    nid.uID = 1;
    Shell_NotifyIconW(NIM_DELETE, &nid);
}

// ---- context menu ----
void ShowContextMenu(HWND hwnd)
{
    auto* panel = gamma_panel::instance();
    auto displays = panel->displays();
    auto presets = panel->presets();

    s_displayIndices.clear();
    for (auto& d : displays)
        s_displayIndices.push_back(d.index);
    int ndisp = (int)displays.size();

    HMENU hMenu = CreatePopupMenu();
    int pos = 0;

    // ---- Reset submenu ----
    HMENU hResetSub = CreatePopupMenu();
    InsertMenuW(hResetSub, 0, MF_BYPOSITION | MF_STRING, IDM_RESET_ALL, Tr("all"));
    for (int i = 0; i < ndisp; i++)
    {
        std::wstring label = ToWide(displays[i].name);
        InsertMenuW(hResetSub, i + 1, MF_BYPOSITION | MF_STRING, IDM_RESET_DISP + i, label.c_str());
    }
    InsertMenuW(hMenu, pos++, MF_BYPOSITION | MF_STRING | MF_POPUP, (UINT_PTR)hResetSub, Tr("reset_menu"));

    // ---- separator ----
    InsertMenuW(hMenu, pos++, MF_BYPOSITION | MF_SEPARATOR, 0, NULL);

    // ---- Presets ----
    if (presets.empty())
    {
        InsertMenuW(hMenu, pos++, MF_BYPOSITION | MF_STRING | MF_GRAYED, 0, Tr("no_presets"));
    }
    else if (ndisp <= 1)
    {
        // ≤1 display: direct preset items apply to all
        for (size_t i = 0; i < presets.size(); i++)
        {
            std::wstring name = presets[i].stem().wstring();
            InsertMenuW(hMenu, pos++, MF_BYPOSITION | MF_STRING, IDM_PRESET_ALL + (int)i, name.c_str());
        }
    }
    else
    {
        // >1 display: each preset is a submenu with display choices
        for (size_t i = 0; i < presets.size(); i++)
        {
            HMENU hPresetSub = CreatePopupMenu();
            std::wstring name = presets[i].stem().wstring();

            InsertMenuW(hPresetSub, 0, MF_BYPOSITION | MF_STRING, IDM_PRESET_ALL + (int)i, Tr("all"));
            for (int j = 0; j < ndisp; j++)
            {
                std::wstring label = ToWide(displays[j].name);
                InsertMenuW(hPresetSub, j + 1, MF_BYPOSITION | MF_STRING, IDM_PRESET_DISP + (int)i * 100 + j,
                            label.c_str());
            }
            InsertMenuW(hMenu, pos++, MF_BYPOSITION | MF_STRING | MF_POPUP, (UINT_PTR)hPresetSub, name.c_str());
        }
    }

    // ---- separator ----
    InsertMenuW(hMenu, pos++, MF_BYPOSITION | MF_SEPARATOR, 0, NULL);

    // ---- Open WebUI ----
    InsertMenuW(hMenu, pos++, MF_BYPOSITION | MF_STRING, IDM_OPEN_WEBUI, Tr("open_webui"));

    // ---- Quit ----
    InsertMenuW(hMenu, pos++, MF_BYPOSITION | MF_STRING, IDM_QUIT, Tr("quit"));

    // Show
    POINT pt;
    GetCursorPos(&pt);
    SetForegroundWindow(hwnd);
    TrackPopupMenu(hMenu, TPM_LEFTALIGN | TPM_BOTTOMALIGN, pt.x, pt.y, 0, hwnd, NULL);
    DestroyMenu(hMenu);
}

void OpenWebUI()
{
    if (TryLaunchPWA()) return;
    std::wstring url = L"http://localhost:" + std::to_wstring(s_port);
    ShellExecuteW(NULL, L"open", url.c_str(), NULL, NULL, SW_SHOW);
}

// ---- window proc ----
LRESULT CALLBACK TrayWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case WM_RELOAD_FOREGROUND:
        ConfigureForeground(hwnd);
        return 0;
    case WM_TIMER:
        if (wParam == foregroundTimer)
            UpdateForeground();
        return 0;
    case WM_TRAYMSG:
        if (lParam == WM_LBUTTONUP || lParam == WM_LBUTTONDBLCLK)
        {
            OpenWebUI();
        }
        else if (lParam == WM_RBUTTONUP)
        {
            ShowContextMenu(hwnd);
        }
        return 0;

    case WM_COMMAND:
    {
        int cmd = LOWORD(wParam);
        auto* panel = gamma_panel::instance();

        if (cmd == IDM_QUIT)
        {
            RequestQuit();
        }
        else if (cmd == IDM_OPEN_WEBUI)
        {
            OpenWebUI();
        }
        else if (cmd == IDM_RESET_ALL)
        {
            auto d = panel->displays();
            for (auto& di : d)
                panel->reset_display(di.index);
        }
        else if (cmd >= IDM_RESET_DISP && cmd < IDM_RESET_DISP + 1000)
        {
            int idx = cmd - IDM_RESET_DISP;
            if (idx < (int)s_displayIndices.size())
                panel->reset_display(s_displayIndices[idx]);
        }
        else if (cmd >= IDM_PRESET_DISP && cmd < IDM_PRESET_DISP + 10000)
        {
            int pi = (cmd - IDM_PRESET_DISP) / 100;
            int di = (cmd - IDM_PRESET_DISP) % 100;
            auto p = panel->presets();
            if (pi >= 0 && pi < (int)p.size() && di < (int)s_displayIndices.size())
                panel->apply_preset(std::filesystem::current_path() / "gamma" / p[pi], s_displayIndices[di]);
        }
        else if (cmd >= IDM_PRESET_ALL && cmd < IDM_PRESET_ALL + 1000)
        {
            int pi = cmd - IDM_PRESET_ALL;
            auto p = panel->presets();
            if (pi >= 0 && pi < (int)p.size())
            {
                auto d = panel->displays();
                for (auto& di : d)
                    panel->apply_preset(std::filesystem::current_path() / "gamma" / p[pi], di.index);
            }
        }
        return 0;
    }

    case WM_DESTROY:
        RemoveTrayIcon(hwnd);
        PostQuitMessage(0);
        return 0;

    default:
        if (msg == s_taskbarCreated)
        {
            AddTrayIcon(hwnd);
            return 0;
        }
        break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

} // anonymous namespace

// ---- public API ----

void RunTrayMenu(int port)
{
    if (s_running.exchange(true))
        return;
    s_port = port;

    s_thread = std::thread(
        []()
        {
            s_taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");

            WNDCLASSEXW wc = {};
            wc.cbSize = sizeof(wc);
            wc.lpfnWndProc = TrayWndProc;
            wc.hInstance = GetModuleHandleW(NULL);
            wc.lpszClassName = L"gapaNEXT_Tray";
            RegisterClassExW(&wc);

            s_hwnd = CreateWindowExW(0, L"gapaNEXT_Tray", L"", 0, 0, 0, 0, 0, NULL, NULL, wc.hInstance, NULL);
            AddTrayIcon(s_hwnd);
            ConfigureForeground(s_hwnd);

            MSG msg;
            while (s_running && GetMessageW(&msg, NULL, 0, 0) > 0)
            {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }

            KillTimer(s_hwnd, foregroundTimer);
            gamma_panel::instance()->restore_foreground();
            s_hwnd = nullptr;
        });
}

void ReloadForegroundRule()
{
    if (HWND hwnd = s_hwnd.load())
        PostMessageW(hwnd, WM_RELOAD_FOREGROUND, 0, 0);
}

void StopTrayMenu()
{
    if (!s_running.exchange(false))
        return;

    if (s_hwnd)
        PostMessageW(s_hwnd, WM_QUIT, 0, 0);

    if (s_thread.joinable())
        s_thread.join();
}
