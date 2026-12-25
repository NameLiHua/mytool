#include "everything.h"
#include "resource.h"
#include <mutex>

namespace
{
    HMODULE g_dll = nullptr;
    std::mutex g_queryMutex;

    typedef void (WINAPI* fnSetSearchW)(LPCWSTR);
    typedef void (WINAPI* fnSetMax)(DWORD);
    typedef void (WINAPI* fnSetRequestFlags)(DWORD);
    typedef BOOL (WINAPI* fnQueryW)(BOOL);
    typedef DWORD (WINAPI* fnGetNumResults)();
    typedef DWORD (WINAPI* fnGetLastError)();
    typedef DWORD (WINAPI* fnGetResultFullPathNameW)(DWORD, LPWSTR, DWORD);
    typedef void (WINAPI* fnReset)();
    typedef void (WINAPI* fnSetBool)(BOOL);

    fnSetSearchW pSetSearchW = nullptr;
    fnSetMax pSetMax = nullptr;
    fnSetRequestFlags pSetRequestFlags = nullptr;
    fnQueryW pQueryW = nullptr;
    fnGetNumResults pGetNumResults = nullptr;
    fnGetLastError pGetLastError = nullptr;
    fnGetResultFullPathNameW pGetResultFullPathNameW = nullptr;
    fnReset pReset = nullptr;
    fnSetBool pSetMatchPath = nullptr;
    fnSetBool pSetMatchWholeWord = nullptr;
    fnSetBool pSetRegex = nullptr;

    bool ExtractEmbeddedDll(const std::wstring& outPath)
    {
        HINSTANCE hInst = GetModuleHandleW(nullptr);
        HRSRC res = FindResourceW(hInst, MAKEINTRESOURCEW(IDR_EVERYTHING_DLL), RT_RCDATA);
        if (!res) return false;
        DWORD size = SizeofResource(hInst, res);
        HGLOBAL data = LoadResource(hInst, res);
        if (!data || size == 0) return false;
        const void* ptr = LockResource(data);
        if (!ptr) return false;

        WIN32_FILE_ATTRIBUTE_DATA attr = {};
        if (GetFileAttributesExW(outPath.c_str(), GetFileExInfoStandard, &attr) &&
            attr.nFileSizeLow == size && attr.nFileSizeHigh == 0)
        {
            return true; // already extracted (same size)
        }
        EnsureDirectory(ConfigDir());
        HANDLE h = CreateFileW(outPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE) return false;
        DWORD written = 0;
        BOOL ok = WriteFile(h, ptr, size, &written, nullptr);
        CloseHandle(h);
        return ok && written == size;
    }

    template <typename T>
    bool Resolve(const char* name, T& fn)
    {
        fn = reinterpret_cast<T>(GetProcAddress(g_dll, name));
        return fn != nullptr;
    }
}

std::wstring EverythingApi::BuildLiteralPhrase(const std::wstring& input)
{
    std::wstring s = TrimW(input);
    // Everything treats quotes as phrase delimiters; a literal quote cannot be searched reliably.
    for (auto& c : s)
        if (c == L'"') c = L' ';
    return L"\"" + s + L"\"";
}

bool EverythingApi::Init()
{
    if (g_dll) return true;
    std::wstring dllPath = ConfigDir() + L"\\Everything.dll";
    if (!ExtractEmbeddedDll(dllPath)) return false;
    HMODULE mod = LoadLibraryW(dllPath.c_str());
    if (!mod) return false;
    g_dll = mod;
    bool ok = Resolve("Everything_SetSearchW", pSetSearchW) &&
              Resolve("Everything_SetMax", pSetMax) &&
              Resolve("Everything_SetRequestFlags", pSetRequestFlags) &&
              Resolve("Everything_QueryW", pQueryW) &&
              Resolve("Everything_GetNumResults", pGetNumResults) &&
              Resolve("Everything_GetLastError", pGetLastError) &&
              Resolve("Everything_GetResultFullPathNameW", pGetResultFullPathNameW) &&
              Resolve("Everything_Reset", pReset);
    Resolve("Everything_SetMatchPath", pSetMatchPath);
    Resolve("Everything_SetMatchWholeWord", pSetMatchWholeWord);
    Resolve("Everything_SetRegex", pSetRegex);
    if (!ok)
    {
        FreeLibrary(g_dll);
        g_dll = nullptr;
        return false;
    }
    return true;
}

bool EverythingApi::Available()
{
    return g_dll != nullptr;
}

bool EverythingApi::IsRunning()
{
    return FindWindowW(L"EVERYTHING_TASKBAR_NOTIFICATION", nullptr) != nullptr;
}

bool EverythingApi::QueryRaw(const std::wstring& search, uint32_t maxResults, std::vector<std::wstring>& out)
{
    out.clear();
    if (!g_dll || search.empty()) return false;
    std::lock_guard<std::mutex> lock(g_queryMutex);
    pReset();
    pSetRequestFlags(0x00000001 | 0x00000002); // PATH | FILE_NAME
    pSetMax(maxResults);
    if (pSetMatchPath) pSetMatchPath(FALSE);
    if (pSetMatchWholeWord) pSetMatchWholeWord(FALSE);
    if (pSetRegex) pSetRegex(FALSE);
    pSetSearchW(search.c_str());
    if (!pQueryW(TRUE)) return false;
    DWORD count = pGetNumResults();
    if (count > maxResults) count = maxResults;
    std::vector<wchar_t> buf(2048);
    for (DWORD i = 0; i < count; i++)
    {
        buf[0] = L'\0';
        DWORD n = pGetResultFullPathNameW(i, buf.data(), (DWORD)buf.size());
        if (n == 0 || buf[0] == L'\0') continue;
        if (n >= buf.size())
        {
            buf.resize(n + 2);
            pGetResultFullPathNameW(i, buf.data(), (DWORD)buf.size());
        }
        out.emplace_back(buf.data());
    }
    return true;
}

bool EverythingApi::QueryLiteral(const std::wstring& literal, uint32_t maxResults, std::vector<std::wstring>& out)
{
    out.clear();
    if (literal.empty()) return true;
    // A literal filename substring can never contain characters that Windows forbids in file names.
    // Treating them as "no match" also guarantees Everything operators / wildcards are never applied.
    for (wchar_t c : literal)
    {
        if (c == L'<' || c == L'>' || c == L':' || c == L'"' || c == L'/' || c == L'\\' ||
            c == L'|' || c == L'?' || c == L'*' || c < 0x20)
        {
            return true;
        }
    }
    std::wstring phrase = BuildLiteralPhrase(literal);
    if (phrase.size() <= 2) { out.clear(); return true; }
    return QueryRaw(phrase, maxResults, out);
}