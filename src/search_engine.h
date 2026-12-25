#pragma once

#include "result.h"
#include "app_index.h"
#include "system_index.h"

class SearchEngine
{
public:
    void Init(HWND notifyHwnd, UINT indexChangedMsg);
    void Stop();

    // Apps + system settings/tools (empty query => frequently used apps).
    std::vector<ResultItem> SearchInMemory(const std::wstring& query, int maxRows) const;

    // Re-rank Everything results by filename fuzzy relevance.
    static std::vector<ResultItem> RankFiles(const std::vector<std::wstring>& paths,
                                             const std::wstring& query, int take);

    static ResultItem MakeAppItem(const AppItem& app, const std::wstring& query);
    static ResultItem MakeFileItem(const std::wstring& path, int score);

    const AppIndex& Apps() const { return _apps; }
    size_t SettingCount() const { return _system.Count(); }
    std::vector<std::wstring> SettingCategories() const { return _system.Categories(); }

private:
    AppIndex _apps;
    SystemIndex _system;
};