#include "common.h"

#include <shlobj.h>
#include <mutex>
#include <cstdio>

std::wstring Utf8ToWide(const std::string& s)
{
    if (s.empty()) return std::wstring();
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    if (n <= 0) return std::wstring();
    std::wstring out((size_t)n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &out[0], n);
    return out;
}

std::string WideToUtf8(const std::wstring& s)
{
    if (s.empty()) return std::string();
    int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return std::string();
    std::string out((size_t)n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), &out[0], n, nullptr, nullptr);
    return out;
}

std::wstring ToLowerW(std::wstring s)
{
    for (auto& c : s) c = (wchar_t)towlower(c);
    return s;
}

std::wstring TrimW(const std::wstring& s)
{
    size_t a = 0, b = s.size();
    while (a < b && iswspace(s[a])) a++;
    while (b > a && iswspace(s[b - 1])) b--;
    return s.substr(a, b - a);
}

bool StartsWithI(const std::wstring& s, const std::wstring& prefix)
{
    if (prefix.size() > s.size()) return false;
    return _wcsnicmp(s.c_str(), prefix.c_str(), prefix.size()) == 0;
}

bool EndsWithI(const std::wstring& s, const std::wstring& suffix)
{
    if (suffix.size() > s.size()) return false;
    return _wcsnicmp(s.c_str() + s.size() - suffix.size(), suffix.c_str(), suffix.size()) == 0;
}

bool EqualsI(const std::wstring& a, const std::wstring& b)
{
    return a.size() == b.size() && _wcsnicmp(a.c_str(), b.c_str(), a.size()) == 0;
}

std::wstring ExpandEnv(const std::wstring& s)
{
    if (s.find(L'%') == std::wstring::npos) return s;
    DWORD n = ExpandEnvironmentStringsW(s.c_str(), nullptr, 0);
    if (n == 0) return s;
    std::wstring out(n, L'\0');
    DWORD got = ExpandEnvironmentStringsW(s.c_str(), &out[0], n);
    if (got == 0) return s;
    while (!out.empty() && out.back() == L'\0') out.pop_back();
    return out;
}

std::wstring ConfigDir()
{
    wchar_t buf[MAX_PATH] = {};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA | CSIDL_FLAG_CREATE, nullptr, 0, buf)) && buf[0])
        return std::wstring(buf) + L"\\MyLauncher";
    wchar_t env[MAX_PATH] = {};
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", env, MAX_PATH);
    if (n > 0 && n < MAX_PATH) return std::wstring(env) + L"\\MyLauncher";
    return L".";
}

std::wstring GetExePath()
{
    std::wstring buf(MAX_PATH, L'\0');
    for (;;)
    {
        DWORD n = GetModuleFileNameW(nullptr, &buf[0], (DWORD)buf.size());
        if (n == 0) return std::wstring();
        if (n < buf.size() - 1)
        {
            buf.resize(n);
            return buf;
        }
        buf.resize(buf.size() * 2);
    }
}

void EnsureDirectory(const std::wstring& dir)
{
    if (dir.empty()) return;
    CreateDirectoryW(dir.c_str(), nullptr);
}

bool FileExistsW(const std::wstring& path)
{
    DWORD a = GetFileAttributesW(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

bool DirExistsW(const std::wstring& path)
{
    DWORD a = GetFileAttributesW(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

bool ReadFileUtf8(const std::wstring& path, std::string& out)
{
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size;
    if (!GetFileSizeEx(h, &size) || size.QuadPart > 16 * 1024 * 1024)
    {
        CloseHandle(h);
        return false;
    }
    out.resize((size_t)size.QuadPart);
    DWORD read = 0;
    BOOL ok = out.empty() ? TRUE : ReadFile(h, &out[0], (DWORD)out.size(), &read, nullptr);
    CloseHandle(h);
    if (!ok) return false;
    out.resize(read);
    if (out.size() >= 3 && (unsigned char)out[0] == 0xEF && (unsigned char)out[1] == 0xBB && (unsigned char)out[2] == 0xBF)
        out.erase(0, 3);
    return true;
}

bool WriteFileUtf8(const std::wstring& path, const std::string& data)
{
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    BOOL ok = data.empty() ? TRUE : WriteFile(h, data.data(), (DWORD)data.size(), &written, nullptr);
    CloseHandle(h);
    return ok && (data.empty() || written == data.size());
}

uint64_t NowMs()
{
    return GetTickCount64();
}

std::wstring NowHmsMs()
{
    SYSTEMTIME st;
    GetLocalTime(&st);
    return StrFormat(L"%02u:%02u:%02u.%03u", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
}

static std::mutex g_logMutex;

void TimingLog(const std::wstring& line)
{
    std::lock_guard<std::mutex> lock(g_logMutex);
    std::wstring dir = ConfigDir();
    EnsureDirectory(dir);
    std::wstring path = dir + L"\\timing.log";
    HANDLE h = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    std::string data = WideToUtf8(NowHmsMs() + L" " + line + L"\r\n");
    DWORD written = 0;
    WriteFile(h, data.data(), (DWORD)data.size(), &written, nullptr);
    CloseHandle(h);
}

bool IsCjk(wchar_t c)
{
    return (c >= 0x4E00 && c <= 0x9FFF) || (c >= 0x3400 && c <= 0x4DBF) || (c >= 0xF900 && c <= 0xFAFF);
}

bool IsLetterOrDigitW(wchar_t c)
{
    if ((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9')) return true;
    return IsCjk(c);
}

std::wstring StrFormat(const wchar_t* fmt, ...)
{
    wchar_t stackBuf[1024];
    va_list ap;
    va_start(ap, fmt);
    int n = _vsnwprintf_s(stackBuf, _countof(stackBuf), _TRUNCATE, fmt, ap);
    va_end(ap);
    if (n >= 0) return std::wstring(stackBuf, (size_t)n);
    std::vector<wchar_t> buf(4096);
    va_start(ap, fmt);
    n = _vsnwprintf_s(buf.data(), buf.size(), _TRUNCATE, fmt, ap);
    va_end(ap);
    if (n < 0) return std::wstring();
    return std::wstring(buf.data(), (size_t)n);
}

bool ParseHotkeyText(const std::wstring& text, ParsedHotkey& out)
{
    out = ParsedHotkey();
    if (TrimW(text).empty()) return false;
    std::wstring key;
    size_t pos = 0;
    while (pos <= text.size())
    {
        size_t next = text.find(L'+', pos);
        if (next == std::wstring::npos) next = text.size();
        std::wstring raw = TrimW(text.substr(pos, next - pos));
        if (!raw.empty())
        {
            std::wstring low = ToLowerW(raw);
            if (low == L"alt") out.mods |= MOD_ALT;
            else if (low == L"ctrl" || low == L"control") out.mods |= MOD_CONTROL;
            else if (low == L"shift") out.mods |= MOD_SHIFT;
            else if (low == L"win") out.mods |= MOD_WIN;
            else
            {
                if (!key.empty()) return false;
                key = raw;
            }
        }
        if (next == text.size()) break;
        pos = next + 1;
    }
    if (key.empty() || out.mods == 0) return false;
    std::wstring up = key;
    for (auto& c : up) c = (wchar_t)towupper(c);
    if (up == L"SPACE" || up == L"空格") out.vk = VK_SPACE;
    else if (up == L"TAB") out.vk = VK_TAB;
    else if (up.size() == 1 && ((up[0] >= L'A' && up[0] <= L'Z') || (up[0] >= L'0' && up[0] <= L'9'))) out.vk = (uint32_t)up[0];
    else if (up.size() >= 2 && up[0] == L'F')
    {
        int f = _wtoi(up.c_str() + 1);
        if (f >= 1 && f <= 12) out.vk = VK_F1 + (uint32_t)(f - 1);
        else return false;
    }
    else return false;
    return out.vk != 0;
}

bool IsCapturableHotkeyVk(uint32_t vk)
{
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) return true;
    if (vk >= VK_F1 && vk <= VK_F12) return true;
    return vk == VK_SPACE || vk == VK_TAB;
}

std::wstring HotkeyToText(uint32_t mods, uint32_t vk)
{
    std::wstring s;
    if (mods & MOD_CONTROL) s += L"Ctrl+";
    if (mods & MOD_ALT) s += L"Alt+";
    if (mods & MOD_SHIFT) s += L"Shift+";
    if (mods & MOD_WIN) s += L"Win+";
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9'))
    {
        s.push_back((wchar_t)vk);
    }
    else if (vk >= VK_F1 && vk <= VK_F12)
    {
        s += StrFormat(L"F%u", vk - VK_F1 + 1);
    }
    else if (vk == VK_SPACE) s += L"Space";
    else if (vk == VK_TAB) s += L"Tab";
    return s;
}

std::wstring GetWindowTextString(HWND hwnd)
{
    int n = GetWindowTextLengthW(hwnd);
    if (n <= 0) return std::wstring();
    std::wstring s((size_t)n + 1, L'\0');
    int got = GetWindowTextW(hwnd, &s[0], n + 1);
    s.resize((size_t)got);
    return s;
}

void SetWindowTextString(HWND hwnd, const std::wstring& text)
{
    SetWindowTextW(hwnd, text.c_str());
}