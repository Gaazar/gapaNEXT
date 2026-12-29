#pragma once

#include <optional>
#include <string>

namespace crow::json
{
class rvalue;
class wvalue;
}

struct foreground_rule
{
    bool enabled = false;
    std::string process;
    std::string title;
    std::string preset;
    int display = 0; // 0 = all, otherwise one-based like the Web UI

    static std::optional<foreground_rule> parse(const crow::json::rvalue& json);
    static foreground_rule load();
    crow::json::wvalue json() const;
    bool matches(const std::wstring& exe, const std::wstring& caption) const;
    bool matches_foreground() const;
};

crow::json::wvalue ListWindows();
