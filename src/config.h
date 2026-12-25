#pragma once

#include "common.h"
#include <functional>
#include <mutex>

struct AppConfig
{
    std::wstring hotkey = L"Alt+Q";
    int maxRows = 8;
    bool autostart = true;
    std::wstring theme = L"dark"; // "dark" / "light"

    static AppConfig Load();
    bool Save() const;

    static bool GetAutostart();
    static void SetAutostart(bool enabled);
};

// %LOCALAPPDATA%\MyLauncher\usage.json : { "launchPath": count, ... }
class UsageStore
{
public:
    static UsageStore& Instance();
    int GetCount(const std::wstring& key);
    void Bump(const std::wstring& key);

private:
    UsageStore();
    void Load();
    void SaveLocked();
    std::mutex _mutex;
    bool _loaded = false;
    std::vector<std::pair<std::wstring, int>> _items;
};

// Minimal flat JSON object helpers (string/number/bool values only).
struct JsonScalar
{
    int type = 0; // 1=string, 2=number, 3=bool
    std::wstring str;
    long long num = 0;
    bool boolean = false;
};
bool ParseFlatJsonObject(const std::string& text, std::vector<std::pair<std::string, JsonScalar>>& out);
std::string JsonEscapeUtf8(const std::string& utf8);