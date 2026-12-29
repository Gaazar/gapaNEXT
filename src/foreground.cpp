#include "foreground.h"
#include "crow/json.h"
#include <windows.h>
#include <filesystem>
#include <fstream>

namespace
{
std::wstring Wide(const std::string& text)
{
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), (int)text.size(), nullptr, 0);
    std::wstring result(n, L'\0');
    if (n)
        MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), (int)text.size(), result.data(), n);
    return result;
}

std::string Utf8(const std::wstring& text)
{
    int n = WideCharToMultiByte(CP_UTF8, 0, text.data(), (int)text.size(), nullptr, 0, nullptr, nullptr);
    std::string result(n, '\0');
    if (n)
        WideCharToMultiByte(CP_UTF8, 0, text.data(), (int)text.size(), result.data(), n, nullptr, nullptr);
    return result;
}

std::wstring ProcessName(HWND hwnd)
{
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process)
        return {};
    wchar_t path[32768];
    DWORD size = ARRAYSIZE(path);
    BOOL ok = QueryFullProcessImageNameW(process, 0, path, &size);
    CloseHandle(process);
    return ok ? std::filesystem::path(path).filename().wstring() : L"";
}

std::wstring Caption(HWND hwnd)
{
    wchar_t title[1025];
    int length = GetWindowTextW(hwnd, title, ARRAYSIZE(title));
    return {title, static_cast<size_t>(length)};
}
} // namespace

std::optional<foreground_rule> foreground_rule::parse(const crow::json::rvalue& j)
{
    using crow::json::type;
    if (!j || j.t() != type::Object || !j.has("enabled") ||
        (j["enabled"].t() != type::True && j["enabled"].t() != type::False))
        return {};

    foreground_rule rule;
    rule.enabled = j["enabled"].b();
    auto read = [&](const char* key, std::string& value, size_t limit)
    {
        if (!j.has(key))
            return true;
        if (j[key].t() != type::String)
            return false;
        value = j[key].s();
        if (value.empty())
            return true;
        auto wide = Wide(value);
        return !wide.empty() && wide.size() <= limit && value.find('\0') == std::string::npos &&
               value.find_first_not_of(" \t\r\n") != std::string::npos;
    };
    if (!read("process", rule.process, 255) || !read("title", rule.title, 1024) || !read("preset", rule.preset, 255))
        return {};
    if (j.has("display"))
    {
        if (j["display"].t() != type::Number)
            return {};
        double index = j["display"].d();
        if (!(index >= 0 && index <= 256) || index != (int)index)
            return {};
        rule.display = (int)index;
    }
    if (rule.enabled && ((rule.process.empty() && rule.title.empty()) || rule.preset.empty()))
        return {};
    if (!rule.preset.empty() && (!rule.preset.ends_with(".gmd") || rule.preset.find_first_of("/\\:") != std::string::npos))
        return {};
    return rule;
}

foreground_rule foreground_rule::load()
{
    std::ifstream file("gapa.json");
    std::string text((std::istreambuf_iterator<char>(file)), {});
    auto config = crow::json::load(text);
    if (config && config.t() == crow::json::type::Object && config.has("foreground"))
        return parse(config["foreground"]).value_or(foreground_rule{});
    return {};
}

crow::json::wvalue foreground_rule::json() const
{
    crow::json::wvalue j;
    j["enabled"] = enabled;
    j["process"] = process;
    j["title"] = title;
    j["preset"] = preset;
    j["display"] = display;
    return j;
}

bool foreground_rule::matches(const std::wstring& exe, const std::wstring& caption) const
{
    if (!enabled || (process.empty() && title.empty()))
        return false;
    if (!process.empty() && CompareStringOrdinal(exe.c_str(), -1, Wide(process).c_str(), -1, TRUE) != CSTR_EQUAL)
        return false;
    return title.empty() || FindStringOrdinal(FIND_FROMSTART, caption.c_str(), -1, Wide(title).c_str(), -1, TRUE) >= 0;
}

bool foreground_rule::matches_foreground() const
{
    HWND hwnd = GetForegroundWindow();
    return hwnd && IsWindowVisible(hwnd) && !IsIconic(hwnd) &&
           matches(process.empty() ? L"" : ProcessName(hwnd), title.empty() ? L"" : Caption(hwnd));
}

crow::json::wvalue ListWindows()
{
    crow::json::wvalue::list windows;
    EnumWindows([](HWND hwnd, LPARAM data) -> BOOL
    {
        if (!IsWindowVisible(hwnd) || (GetWindowLongPtrW(hwnd, GWL_EXSTYLE) & WS_EX_TOOLWINDOW))
            return TRUE;
        auto title = Caption(hwnd);
        if (title.empty())
            return TRUE;
        auto& entry = reinterpret_cast<crow::json::wvalue::list*>(data)->emplace_back();
        entry["title"] = Utf8(title);
        entry["process"] = Utf8(ProcessName(hwnd));
        return TRUE;
    }, reinterpret_cast<LPARAM>(&windows));
    return windows;
}
