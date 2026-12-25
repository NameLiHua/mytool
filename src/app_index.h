#pragma once

#include "common.h"
#include <memory>
#include <mutex>
#include <thread>
#include <atomic>
#include <unordered_set>

struct AppItem
{
    std::wstring name;
    std::wstring launchPath;
    std::wstring displaySub;
    std::wstring workingDir;
    std::wstring fullPinyin;
    std::wstring initials;
};

struct CiHash
{
    size_t operator()(const std::wstring& s) const noexcept
    {
        size_t h = 1469598103934665603ULL;
        for (wchar_t c : s)
        {
            h ^= (size_t)towlower(c);
            h *= 1099511628211ULL;
        }
        return h;
    }
};

struct CiEqual
{
    bool operator()(const std::wstring& a, const std::wstring& b) const noexcept
    {
        return _wcsicmp(a.c_str(), b.c_str()) == 0;
    }
};

class AppIndex
{
public:
    AppIndex() = default;
    ~AppIndex();
    AppIndex(const AppIndex&) = delete;
    AppIndex& operator=(const AppIndex&) = delete;

    void Start(HWND notifyHwnd, UINT indexChangedMsg);
    void Stop();

    std::shared_ptr<const std::vector<AppItem>> Snapshot() const;
    std::vector<AppItem> Search(const std::wstring& query, int take) const;
    std::vector<AppItem> TopUsed(int take) const;

private:
    void WorkerLoop();
    void Rebuild();
    static void EnumerateStartMenu(std::vector<AppItem>& out, std::unordered_set<std::wstring, CiHash, CiEqual>& seen);
    static void EnumerateAppPaths(std::vector<AppItem>& out, std::unordered_set<std::wstring, CiHash, CiEqual>& seen);
    static void EnumerateUwp(std::vector<AppItem>& out, std::unordered_set<std::wstring, CiHash, CiEqual>& seen);

    mutable std::mutex _mutex;
    std::shared_ptr<const std::vector<AppItem>> _snapshot;
    std::thread _worker;
    HANDLE _stopEvent = nullptr;
    HWND _notifyHwnd = nullptr;
    UINT _notifyMsg = 0;
    std::atomic<bool> _stopping{false};
};