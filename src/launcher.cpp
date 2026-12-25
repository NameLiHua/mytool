#include "launcher.h"
#include "config.h"
#include "everything.h"
#include <shellapi.h>

bool ResolveSystemTarget(const std::wstring& raw, std::wstring& fullPath)
{
    if (raw.empty()) return false;
    std::wstring s = ExpandEnv(raw);
    // Paths with a directory component
    if (s.find(L'\\') != std::wstring::npos || s.find(L'/') != std::wstring::npos)
    {
        if (FileExistsW(s) || DirExistsW(s))
        {
            fullPath = s;
            return true;
        }
        return false;
    }

    // Bare names: search PATH, System32, Windows dir
    wchar_t found[MAX_PATH * 2] = {};
    DWORD n = SearchPathW(nullptr, s.c_str(), nullptr, _countof(found), found, nullptr);
    if (n > 0 && n < _countof(found) && FileExistsW(found))
    {
        fullPath = found;
        return true;
    }
    wchar_t winDir[MAX_PATH] = {};
    GetWindowsDirectoryW(winDir, MAX_PATH);
    const wchar_t* candidates[] = { L"\\System32\\", L"\\", L"\\System32\\WindowsPowerShell\\v1.0\\", L"\\SysWOW64\\" };
    for (const wchar_t* sub : candidates)
    {
        std::wstring p = std::wstring(winDir) + sub + s;
        if (FileExistsW(p)) { fullPath = p; return true; }
        if (s.find(L'.') == std::wstring::npos)
        {
            std::wstring pe = p + L".exe";
            if (FileExistsW(pe)) { fullPath = pe; return true; }
        }
    }
    return false;
}

bool ExecuteResult(const ResultItem& item, bool locate)
{
    if (item.targetType == TargetType::StartEverything)
    {
        std::wstring exe = FindEverythingExe();
        if (!exe.empty())
            ShellExecuteW(nullptr, L"open", exe.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        return !exe.empty();
    }

    if (locate)
    {
        std::wstring path = ExpandEnv(item.target);
        if (path.empty()) return false;
        if (item.targetType == TargetType::Uri || item.targetType == TargetType::Shell || item.targetType == TargetType::Rundll32)
            return false;
        if (!FileExistsW(path) && !DirExistsW(path)) return false;
        std::wstring args = L"/select,\"" + path + L"\"";
        ShellExecuteW(nullptr, L"open", L"explorer.exe", args.c_str(), nullptr, SW_SHOWNORMAL);
        return true;
    }

    HINSTANCE r = nullptr;
    switch (item.targetType)
    {
        case TargetType::App:
        case TargetType::Path:
        {
            std::wstring target = item.targetType == TargetType::Path ? ExpandEnv(item.target) : item.target;
            const wchar_t* params = item.args.empty() ? nullptr : item.args.c_str();
            const wchar_t* cwd = item.workingDir.empty() ? nullptr : item.workingDir.c_str();
            r = ShellExecuteW(nullptr, L"open", target.c_str(), params, cwd, SW_SHOWNORMAL);
            break;
        }
        case TargetType::Uri:
            r = ShellExecuteW(nullptr, L"open", item.target.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            break;
        case TargetType::Shell:
            r = ShellExecuteW(nullptr, L"open", item.target.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            break;
        case TargetType::Rundll32:
            r = ShellExecuteW(nullptr, L"open", L"rundll32.exe", item.args.c_str(), nullptr, SW_SHOWNORMAL);
            break;
        default:
            break;
    }
    bool ok = (INT_PTR)r > 32;
    if (ok && item.kind == ResultKind::App && item.targetType == TargetType::App)
    {
        UsageStore::Instance().Bump(item.stableId);
    }
    return ok;
}

static std::wstring ReadRegString(HKEY key, const wchar_t* name)
{
    DWORD type = 0, size = 0;
    if (RegQueryValueExW(key, name, nullptr, &type, nullptr, &size) != ERROR_SUCCESS) return std::wstring();
    if ((type != REG_SZ && type != REG_EXPAND_SZ) || size == 0) return std::wstring();
    std::wstring buf(size / sizeof(wchar_t), L'\0');
    if (RegQueryValueExW(key, name, nullptr, &type, (BYTE*)&buf[0], &size) != ERROR_SUCCESS) return std::wstring();
    while (!buf.empty() && buf.back() == L'\0') buf.pop_back();
    return TrimW(buf);
}

static bool EverythingExeFromDir(const std::wstring& rawDir, std::wstring& out)
{
    std::wstring dir = TrimW(rawDir);
    while (!dir.empty() && (dir.back() == L'\\' || dir.back() == L'/' || dir.back() == L'"')) dir.pop_back();
    if (dir.empty()) return false;
    std::wstring exe = dir + L"\\Everything.exe";
    if (FileExistsW(exe)) { out = exe; return true; }
    return false;
}

static bool EverythingExeFromIcon(const std::wstring& rawIcon, std::wstring& out)
{
    std::wstring s = TrimW(rawIcon);
    if (!s.empty() && s.front() == L'"')
    {
        size_t endq = s.find(L'"', 1);
        if (endq != std::wstring::npos) s = s.substr(1, endq - 1);
    }
    else
    {
        size_t comma = s.find(L',');
        if (comma != std::wstring::npos) s = s.substr(0, comma);
        s = TrimW(s);
    }
    if (!s.empty() && FileExistsW(s)) { out = s; return true; }
    return false;
}

std::wstring FindEverythingExe()
{
    wchar_t pf[MAX_PATH] = {}, pf86[MAX_PATH] = {};
    GetEnvironmentVariableW(L"ProgramFiles", pf, MAX_PATH);
    GetEnvironmentVariableW(L"ProgramFiles(x86)", pf86, MAX_PATH);
    const std::wstring candidates[] = {
        std::wstring(pf86) + L"\\Everything\\Everything.exe",
        std::wstring(pf) + L"\\Everything\\Everything.exe",
    };
    for (const auto& c : candidates)
        if (FileExistsW(c)) return c;

    HKEY roots[] = { HKEY_LOCAL_MACHINE, HKEY_CURRENT_USER };

    // App Paths registration
    const wchar_t* appPathKeys[] = {
        L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths\\Everything.exe",
        L"SOFTWARE\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\App Paths\\Everything.exe",
    };
    for (HKEY root : roots)
    {
        for (const wchar_t* sub : appPathKeys)
        {
            HKEY k = nullptr;
            if (RegOpenKeyExW(root, sub, 0, KEY_READ, &k) == ERROR_SUCCESS)
            {
                std::wstring val = ReadRegString(k, nullptr);
                RegCloseKey(k);
                std::wstring exe;
                if (EverythingExeFromIcon(val, exe)) return exe;
            }
        }
    }

    // voidtools install record (also covers portable installs registered by the installer)
    const wchar_t* voidKeys[] = {
        L"SOFTWARE\\voidtools\\Everything",
        L"SOFTWARE\\WOW6432Node\\voidtools\\Everything",
    };
    for (HKEY root : roots)
    {
        for (const wchar_t* sub : voidKeys)
        {
            HKEY k = nullptr;
            if (RegOpenKeyExW(root, sub, 0, KEY_READ, &k) == ERROR_SUCCESS)
            {
                std::wstring loc = ReadRegString(k, L"InstallLocation");
                RegCloseKey(k);
                std::wstring exe;
                if (EverythingExeFromDir(loc, exe)) return exe;
            }
        }
    }

    // Uninstall entries: direct key names and DisplayName scan (skip EverythingToolbar).
    const wchar_t* uninstallKeys[] = {
        L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall",
        L"SOFTWARE\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Uninstall",
    };
    for (HKEY root : roots)
    {
        for (const wchar_t* base : uninstallKeys)
        {
            HKEY parent = nullptr;
            if (RegOpenKeyExW(root, base, 0, KEY_READ | KEY_ENUMERATE_SUB_KEYS, &parent) != ERROR_SUCCESS)
                continue;
            DWORD idx = 0;
            wchar_t nameBuf[512];
            for (;;)
            {
                DWORD len = _countof(nameBuf);
                LONG r = RegEnumKeyExW(parent, idx++, nameBuf, &len, nullptr, nullptr, nullptr, nullptr);
                if (r == ERROR_NO_MORE_ITEMS) break;
                if (r != ERROR_SUCCESS) continue;
                HKEY k = nullptr;
                if (RegOpenKeyExW(parent, nameBuf, 0, KEY_READ, &k) != ERROR_SUCCESS) continue;
                std::wstring display = ReadRegString(k, L"DisplayName");
                std::wstring dnLower = ToLowerW(display);
                bool nameMatch = _wcsicmp(nameBuf, L"Everything") == 0 || _wcsicmp(nameBuf, L"Everything_Is1") == 0 ||
                                 _wcsnicmp(nameBuf, L"Everything_", 11) == 0;
                bool dispMatch = dnLower.find(L"everything") != std::wstring::npos;
                if ((nameMatch || dispMatch) && dnLower.find(L"toolbar") == std::wstring::npos)
                {
                    std::wstring exe;
                    std::wstring loc = ReadRegString(k, L"InstallLocation");
                    if (EverythingExeFromDir(loc, exe)) { RegCloseKey(k); RegCloseKey(parent); return exe; }
                    std::wstring icon = ReadRegString(k, L"DisplayIcon");
                    if (EverythingExeFromIcon(icon, exe)) { RegCloseKey(k); RegCloseKey(parent); return exe; }
                }
                RegCloseKey(k);
            }
            RegCloseKey(parent);
        }
    }
    return std::wstring();
}