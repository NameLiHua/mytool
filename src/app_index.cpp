#include "app_index.h"
#include "fuzzy.h"
#include "config.h"

#include <filesystem>
#include <unordered_set>
#include <shobjidl.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <winver.h>

namespace fs = std::filesystem;

static AppItem BuildAppItem(const std::wstring& name, const std::wstring& launchPath,
                            const std::wstring& displaySub, const std::wstring& workingDir)
{
    AppItem item;
    item.name = name;
    item.launchPath = launchPath;
    item.displaySub = displaySub;
    item.workingDir = workingDir;
    PinyinFields py = BuildPinyinFields(name);
    item.fullPinyin = py.full;
    item.initials = py.initials;
    return item;
}

static std::wstring FileDescriptionOf(const std::wstring& exePath)
{
    DWORD dummy = 0;
    DWORD size = GetFileVersionInfoSizeW(exePath.c_str(), &dummy);
    if (size == 0) return std::wstring();
    std::vector<BYTE> data(size);
    if (!GetFileVersionInfoW(exePath.c_str(), 0, size, data.data())) return std::wstring();

    struct Translation { WORD lang; WORD codepage; };
    Translation* tr = nullptr;
    UINT trLen = 0;
    std::wstring desc;
    if (VerQueryValueW(data.data(), L"\\VarFileInfo\\Translation", (LPVOID*)&tr, &trLen) && tr && trLen >= sizeof(Translation))
    {
        wchar_t sub[64];
        swprintf_s(sub, L"\\StringFileInfo\\%04x%04x\\FileDescription", tr[0].lang, tr[0].codepage);
        wchar_t* val = nullptr;
        UINT len = 0;
        if (VerQueryValueW(data.data(), sub, (LPVOID*)&val, &len) && val && len > 0)
        {
            desc.assign(val);
            desc = TrimW(desc);
        }
    }
    return desc;
}

AppIndex::~AppIndex()
{
    Stop();
}

void AppIndex::Start(HWND notifyHwnd, UINT indexChangedMsg)
{
    if (_worker.joinable()) return;
    _notifyHwnd = notifyHwnd;
    _notifyMsg = indexChangedMsg;
    _stopping = false;
    _stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    _worker = std::thread(&AppIndex::WorkerLoop, this);
}

void AppIndex::Stop()
{
    _stopping = true;
    if (_stopEvent) SetEvent(_stopEvent);
    if (_worker.joinable()) _worker.join();
    if (_stopEvent) { CloseHandle(_stopEvent); _stopEvent = nullptr; }
}

std::shared_ptr<const std::vector<AppItem>> AppIndex::Snapshot() const
{
    std::lock_guard<std::mutex> lock(_mutex);
    return _snapshot;
}

std::vector<AppItem> AppIndex::Search(const std::wstring& query, int take) const
{
    auto snap = Snapshot();
    std::vector<std::pair<const AppItem*, int>> scored;
    if (!snap) return {};
    scored.reserve(snap->size());
    for (const auto& app : *snap)
    {
        int s = FuzzyScoreApp(app.name, app.fullPinyin, app.initials, query);
        if (s > 0) scored.emplace_back(&app, s);
    }
    std::sort(scored.begin(), scored.end(), [](const auto& a, const auto& b)
    {
        if (a.second != b.second) return a.second > b.second;
        int c = _wcsicmp(a.first->name.c_str(), b.first->name.c_str());
        if (c != 0) return c < 0;
        return false;
    });
    std::vector<AppItem> out;
    for (int i = 0; i < (int)scored.size() && i < take; i++) out.push_back(*scored[i].first);
    return out;
}

std::vector<AppItem> AppIndex::TopUsed(int take) const
{
    auto snap = Snapshot();
    if (!snap) return {};
    std::vector<std::pair<const AppItem*, int>> scored;
    scored.reserve(snap->size());
    for (const auto& app : *snap)
        scored.emplace_back(&app, UsageStore::Instance().GetCount(app.launchPath));
    std::sort(scored.begin(), scored.end(), [](const auto& a, const auto& b)
    {
        if (a.second != b.second) return a.second > b.second;
        return _wcsicmp(a.first->name.c_str(), b.first->name.c_str()) < 0;
    });
    std::vector<AppItem> out;
    for (int i = 0; i < (int)scored.size() && i < take; i++) out.push_back(*scored[i].first);
    return out;
}

void AppIndex::WorkerLoop()
{
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    Rebuild();
    if (_notifyHwnd) PostMessageW(_notifyHwnd, _notifyMsg, 0, 0);

    std::vector<HANDLE> handles;
    handles.push_back(_stopEvent);
    std::vector<std::wstring> dirs = {
        std::wstring(ExpandEnv(L"%APPDATA%\\Microsoft\\Windows\\Start Menu\\Programs")),
        std::wstring(ExpandEnv(L"%ProgramData%\\Microsoft\\Windows\\Start Menu\\Programs")),
    };
    for (const auto& dir : dirs)
    {
        if (!DirExistsW(dir)) continue;
        HANDLE h = FindFirstChangeNotificationW(dir.c_str(), TRUE,
            FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME | FILE_NOTIFY_CHANGE_LAST_WRITE);
        if (h != INVALID_HANDLE_VALUE) handles.push_back(h);
    }

    if (handles.size() > 1)
    {
        while (!_stopping)
        {
            DWORD w = WaitForMultipleObjects((DWORD)handles.size(), handles.data(), FALSE, INFINITE);
            if (w == WAIT_OBJECT_0) break; // stop event
            if (w < WAIT_OBJECT_0 || w >= WAIT_OBJECT_0 + handles.size()) break;
            size_t changed = (size_t)(w - WAIT_OBJECT_0);
            // debounce bulk changes
            if (WaitForSingleObject(_stopEvent, 1500) == WAIT_OBJECT_0) break;
            Rebuild();
            if (_notifyHwnd) PostMessageW(_notifyHwnd, _notifyMsg, 0, 0);
            if (changed < handles.size())
            {
                if (!FindNextChangeNotification(handles[changed]))
                {
                    // Keep waiting; skip dead notification by closing it and replacing with stop? Simpler: leave handle unsignaled.
                }
            }
        }
    }
    else
    {
        WaitForSingleObject(_stopEvent, INFINITE);
    }

    for (size_t i = 1; i < handles.size(); i++) FindCloseChangeNotification(handles[i]);
    CoUninitialize();
}

void AppIndex::Rebuild()
{
    std::vector<AppItem> apps;
    std::unordered_set<std::wstring, CiHash, CiEqual> seen;
    EnumerateStartMenu(apps, seen);
    EnumerateAppPaths(apps, seen);
    EnumerateUwp(apps, seen);
    auto snap = std::make_shared<const std::vector<AppItem>>(std::move(apps));
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _snapshot = snap;
    }
}

void AppIndex::EnumerateStartMenu(std::vector<AppItem>& out, std::unordered_set<std::wstring, CiHash, CiEqual>& seen)
{
    std::vector<std::wstring> dirs = {
        ExpandEnv(L"%APPDATA%\\Microsoft\\Windows\\Start Menu\\Programs"),
        ExpandEnv(L"%ProgramData%\\Microsoft\\Windows\\Start Menu\\Programs"),
    };
    for (const auto& dir : dirs)
    {
        std::error_code ec;
        if (!fs::exists(dir, ec)) continue;
        fs::recursive_directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec), end;
        for (; !ec && it != end; it.increment(ec))
        {
            std::error_code ec2;
            if (!it->is_regular_file(ec2)) continue;
            std::wstring path = it->path().wstring();
            std::wstring ext = ToLowerW(it->path().extension().wstring());
            if (ext != L".lnk" && ext != L".appref-ms") continue;
            std::wstring name = it->path().stem().wstring();
            if (name.empty() || StartsWithI(name, L"Uninstall")) continue;
            if (!seen.insert(name).second) continue;
            out.push_back(BuildAppItem(name, path, L"", L""));
        }
    }
}

void AppIndex::EnumerateAppPaths(std::vector<AppItem>& out, std::unordered_set<std::wstring, CiHash, CiEqual>& seen)
{
    const wchar_t* roots[] = {
        L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths",
        L"SOFTWARE\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\App Paths",
    };
    for (const wchar_t* root : roots)
    {
        HKEY rootKey = nullptr;
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, root, 0, KEY_READ | KEY_WOW64_64KEY, &rootKey) != ERROR_SUCCESS) continue;
        DWORD index = 0;
        wchar_t subName[512];
        for (;;)
        {
            DWORD len = _countof(subName);
            LSTATUS st = RegEnumKeyExW(rootKey, index++, subName, &len, nullptr, nullptr, nullptr, nullptr);
            if (st != ERROR_SUCCESS) break;
            HKEY sub = nullptr;
            if (RegOpenKeyExW(rootKey, subName, 0, KEY_READ | KEY_WOW64_64KEY, &sub) != ERROR_SUCCESS) continue;
            wchar_t exeBuf[MAX_PATH * 2] = {};
            DWORD size = sizeof(exeBuf), type = 0;
            LSTATUS vs = RegQueryValueExW(sub, nullptr, nullptr, &type, (BYTE*)exeBuf, &size);
            RegCloseKey(sub);
            if (vs != ERROR_SUCCESS || type != REG_SZ) continue;
            std::wstring exe = TrimW(ExpandEnv(exeBuf));
            if (exe.size() >= 2 && exe.front() == L'"' && exe.back() == L'"') exe = exe.substr(1, exe.size() - 2);
            if (!FileExistsW(exe)) continue;

            std::wstring name = fs::path(subName).stem().wstring();
            std::wstring desc = FileDescriptionOf(exe);
            if (!desc.empty()) name = desc;
            if (name.empty() || !seen.insert(name).second) continue;
            std::wstring dir = fs::path(exe).parent_path().wstring();
            out.push_back(BuildAppItem(name, exe, dir, dir));
        }
        RegCloseKey(rootKey);
    }
}

void AppIndex::EnumerateUwp(std::vector<AppItem>& out, std::unordered_set<std::wstring, CiHash, CiEqual>& seen)
{
    IShellFolder* desktop = nullptr;
    if (FAILED(SHGetDesktopFolder(&desktop)) || !desktop) return;
    PIDLIST_ABSOLUTE appsPidl = nullptr;
    ULONG eaten = 0;
    HRESULT hr = desktop->ParseDisplayName(nullptr, nullptr,
        L"shell:::{4234d49b-0245-4df3-b780-3893943456e1}", &eaten, &appsPidl, nullptr);
    IShellFolder* apps = nullptr;
    if (SUCCEEDED(hr) && appsPidl)
        hr = desktop->BindToObject(appsPidl, nullptr, IID_IShellFolder, (void**)&apps);

    if (SUCCEEDED(hr) && apps)
    {
        IEnumIDList* en = nullptr;
        if (SUCCEEDED(apps->EnumObjects(nullptr, SHCONTF_FOLDERS | SHCONTF_NONFOLDERS, &en)) && en)
        {
            LPITEMIDLIST pidl = nullptr;
            ULONG fetched = 0;
            while (en->Next(1, &pidl, &fetched) == S_OK && fetched == 1 && pidl)
            {
                wchar_t aumid[520] = {};
                wchar_t display[520] = {};
                STRRET sr = {};
                if (SUCCEEDED(apps->GetDisplayNameOf(pidl, SHGDN_INFOLDER | SHGDN_FORPARSING, &sr)) &&
                    SUCCEEDED(StrRetToBufW(&sr, pidl, aumid, _countof(aumid))))
                {
                    STRRET sr2 = {};
                    if (SUCCEEDED(apps->GetDisplayNameOf(pidl, SHGDN_INFOLDER, &sr2)) &&
                        SUCCEEDED(StrRetToBufW(&sr2, pidl, display, _countof(display))))
                    {
                        if (aumid[0] && display[0])
                        {
                            std::wstring name = display;
                            if (seen.insert(name).second)
                            {
                                std::wstring launch = std::wstring(L"shell:appsFolder\\") + aumid;
                                out.push_back(BuildAppItem(name, launch, L"UWP 应用", L""));
                            }
                        }
                    }
                }
                CoTaskMemFree(pidl);
                pidl = nullptr;
                fetched = 0;
            }
            en->Release();
        }
        apps->Release();
    }
    if (appsPidl) CoTaskMemFree(appsPidl);
    desktop->Release();
}