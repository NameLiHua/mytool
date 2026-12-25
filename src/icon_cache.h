#pragma once

#include "common.h"
#include <windows.h>

class IconCache
{
public:
    // App/setting icons keyed by full path. Returned handles are owned by the cache; draw with DrawIconEx.
    static HICON Get(const std::wstring& path);
    // File icons keyed by extension (same icon per extension).
    static HICON GetForFile(const std::wstring& path);
    // Background warm-up of app icons (kept for API compatibility; not used on startup).
    static void Prewarm(const std::vector<std::wstring>& paths);
};