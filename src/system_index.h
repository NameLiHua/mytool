#pragma once

#include "result.h"
#include "fuzzy.h"

class SystemIndex
{
public:
    void Init();
    std::vector<ResultItem> Search(const std::wstring& query, int take) const;
    size_t Count() const { return _entries.size(); }
    std::vector<std::wstring> Categories() const;

private:
    struct Term
    {
        std::wstring text;
        PinyinFields py;
    };
    struct Entry
    {
        std::wstring id;
        std::wstring title;
        std::wstring category;
        ResultKind kind = ResultKind::Setting;
        TargetType targetType = TargetType::Uri;
        std::wstring target;
        std::wstring args;
        std::wstring iconPath;
        int priority = 0;
        std::vector<Term> terms; // title first (1.0), then aliases (0.95)
    };
    std::vector<Entry> _entries;
};