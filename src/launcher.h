#pragma once

#include "result.h"

// Resolve a bare exe/cpl/msc name or env-var path to an existing file path.
bool ResolveSystemTarget(const std::wstring& raw, std::wstring& fullPath);

// Execute a search result. If locate==true, open Explorer with the file selected.
bool ExecuteResult(const ResultItem& item, bool locate);

// Locate an installed Everything.exe, or empty if not found.
std::wstring FindEverythingExe();