#pragma once

#include "common.h"

enum class ResultKind
{
    App = 0,
    Setting = 1,
    Tool = 2,
    File = 3,
    Hint = 4
};

enum class TargetType
{
    App = 0,
    Path = 1,
    Uri = 2,
    Shell = 3,
    Rundll32 = 4,
    StartEverything = 5
};

struct ResultItem
{
    ResultKind kind = ResultKind::App;
    TargetType targetType = TargetType::App;
    std::wstring title;
    std::wstring subtitle;
    std::wstring stableId;
    std::wstring target;
    std::wstring args;
    std::wstring workingDir;
    std::wstring iconPath;
    int score = 0;
};

inline const wchar_t* KindLabel(ResultKind kind)
{
    switch (kind)
    {
        case ResultKind::App: return L"应用";
        case ResultKind::Setting: return L"系统设置";
        case ResultKind::Tool: return L"系统工具";
        case ResultKind::File: return L"文件";
        case ResultKind::Hint: return L"提示";
    }
    return L"";
}