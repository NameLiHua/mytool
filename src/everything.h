#pragma once

#include "common.h"

namespace EverythingApi
{
    bool Init();                 // extract embedded Everything.dll and load it
    bool Available();
    bool IsRunning();            // Everything IPC window present?
    // Search by literal filename phrase (operators escaped by quoting). Returns true on a successful IPC query.
    bool QueryLiteral(const std::wstring& literal, uint32_t maxResults, std::vector<std::wstring>& out);
    // Raw query string (only used by self-test).
    bool QueryRaw(const std::wstring& search, uint32_t maxResults, std::vector<std::wstring>& out);
    std::wstring BuildLiteralPhrase(const std::wstring& input);
}