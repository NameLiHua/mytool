#pragma once
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <shlwapi.h>
#include <string>
#include <vector>
#include <algorithm>
#include <cstdint>
#include <cstdarg>
#include <cwctype>

std::wstring Utf8ToWide(const std::string& s);
std::string WideToUtf8(const std::wstring& s);

std::wstring ToLowerW(std::wstring s);
std::wstring TrimW(const std::wstring& s);
bool StartsWithI(const std::wstring& s, const std::wstring& prefix);
bool EndsWithI(const std::wstring& s, const std::wstring& suffix);
bool EqualsI(const std::wstring& a, const std::wstring& b);

std::wstring ExpandEnv(const std::wstring& s);
std::wstring ConfigDir();
std::wstring GetExePath();
void EnsureDirectory(const std::wstring& dir);
bool FileExistsW(const std::wstring& path);
bool DirExistsW(const std::wstring& path);
bool ReadFileUtf8(const std::wstring& path, std::string& out);
bool WriteFileUtf8(const std::wstring& path, const std::string& data);

uint64_t NowMs();
std::wstring NowHmsMs();
void TimingLog(const std::wstring& line);

bool IsCjk(wchar_t c);
bool IsLetterOrDigitW(wchar_t c);

std::wstring StrFormat(const wchar_t* fmt, ...);

// Hotkey capture/edit shared helper
struct ParsedHotkey
{
    uint32_t mods = 0;
    uint32_t vk = 0;
};
bool ParseHotkeyText(const std::wstring& text, ParsedHotkey& out);
std::wstring HotkeyToText(uint32_t mods, uint32_t vk);
bool IsCapturableHotkeyVk(uint32_t vk);

std::wstring GetWindowTextString(HWND hwnd);
void SetWindowTextString(HWND hwnd, const std::wstring& text);