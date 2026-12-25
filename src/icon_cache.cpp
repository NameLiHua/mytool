#include "icon_cache.h"

#include <algorithm>
#include <mutex>
#include <unordered_map>
#include <atomic>
#include <thread>
#include <shellapi.h>

using std::min;
using std::max;

#pragma comment(lib, "shell32.lib")

static std::mutex g_iconMutex;
static std::unordered_map<std::wstring, HICON> g_icons;
static std::atomic<bool> g_prewarming{false};

static HICON ExtractIcon(const std::wstring& path)
{
    SHFILEINFOW sfi = {};
    if (SHGetFileInfoW(path.c_str(), 0, &sfi, sizeof(sfi), SHGFI_ICON | SHGFI_LARGEICON) == 0 || !sfi.hIcon)
        return nullptr;
    return sfi.hIcon;
}

static HICON GetInternal(const std::wstring& rawPath, const std::wstring& key, bool isExt)
{
    (void)isExt;
    if (rawPath.empty()) return nullptr;
    std::wstring path = ExpandEnv(rawPath);
    if (StartsWithI(path, L"shell:")) return nullptr;

    std::lock_guard<std::mutex> lock(g_iconMutex);
    auto it = g_icons.find(key);
    if (it != g_icons.end()) return it->second;
    if (g_icons.size() >= 56)
    {
        // Bound memory: release cached icon handles when the cap is reached.
        for (auto& kv : g_icons) if (kv.second) DestroyIcon(kv.second);
        g_icons.clear();
    }
    HICON ico = ExtractIcon(path);
    if (ico) g_icons.emplace(key, ico);
    return ico;
}

HICON IconCache::Get(const std::wstring& path)
{
    if (path.empty()) return nullptr;
    std::wstring key = L"p:" + ToLowerW(ExpandEnv(path));
    return GetInternal(path, key, false);
}

HICON IconCache::GetForFile(const std::wstring& path)
{
    size_t slash = path.find_last_of(L"\\/");
    size_t dot = path.find_last_of(L'.');
    if (dot == std::wstring::npos || (slash != std::wstring::npos && dot < slash) || path.size() - dot > 16)
        return Get(path);
    std::wstring ext = ToLowerW(path.substr(dot));
    std::wstring key = L"e:" + ext;
    return GetInternal(path, key, true);
}

void IconCache::Prewarm(const std::vector<std::wstring>& paths)
{
    if (g_prewarming.exchange(true)) return;
    std::vector<std::wstring> copy = paths;
    std::thread([copy]()
    {
        for (const auto& p : copy)
        {
            if (StartsWithI(p, L"shell:")) continue;
            IconCache::Get(p);
        }
        g_prewarming.store(false);
    }).detach();
}