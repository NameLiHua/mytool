#include "search_engine.h"
#include "fuzzy.h"

void SearchEngine::Init(HWND notifyHwnd, UINT indexChangedMsg)
{
    _system.Init();
    _apps.Start(notifyHwnd, indexChangedMsg);
}

void SearchEngine::Stop()
{
    _apps.Stop();
}

ResultItem SearchEngine::MakeAppItem(const AppItem& app, const std::wstring& query)
{
    ResultItem item;
    item.kind = ResultKind::App;
    item.targetType = TargetType::App;
    item.title = app.name;
    item.subtitle = app.displaySub;
    item.stableId = app.launchPath;
    item.target = app.launchPath;
    item.workingDir = app.workingDir;
    if (!StartsWithI(app.launchPath, L"shell:")) item.iconPath = app.launchPath;
    if (!query.empty())
    {
        int s = FuzzyScoreApp(app.name, app.fullPinyin, app.initials, query);
        if (EqualsI(app.name, query)) s = std::max(s, 1300);
        item.score = s + 100; // app kind weight
    }
    return item;
}

ResultItem SearchEngine::MakeFileItem(const std::wstring& path, int score)
{
    ResultItem item;
    item.kind = ResultKind::File;
    item.targetType = TargetType::Path;
    item.title = path;
    size_t slash = path.find_last_of(L"\\/");
    if (slash != std::wstring::npos) item.title = path.substr(slash + 1);
    item.subtitle = path;
    item.stableId = L"file:" + path;
    item.target = path;
    item.iconPath = path;
    item.score = score;
    return item;
}

std::vector<ResultItem> SearchEngine::SearchInMemory(const std::wstring& query, int maxRows) const
{
    std::vector<ResultItem> out;
    if (query.empty())
    {
        for (const auto& app : _apps.TopUsed(maxRows))
        {
            ResultItem item = MakeAppItem(app, L"");
            item.score = 0;
            out.push_back(std::move(item));
        }
        return out;
    }

    auto snap = _apps.Snapshot();
    if (snap)
    {
        for (const auto& app : *snap)
        {
            int s = FuzzyScoreApp(app.name, app.fullPinyin, app.initials, query);
            if (s <= 0) continue;
            ResultItem item = MakeAppItem(app, query);
            out.push_back(std::move(item));
        }
    }

    auto settings = _system.Search(query, maxRows + 12);
    for (auto& s : settings)
        out.push_back(std::move(s));

    std::sort(out.begin(), out.end(), [](const ResultItem& a, const ResultItem& b)
    {
        if (a.score != b.score) return a.score > b.score;
        if (a.kind != b.kind) return (int)a.kind < (int)b.kind;
        int c = _wcsicmp(a.title.c_str(), b.title.c_str());
        if (c != 0) return c < 0;
        return a.stableId < b.stableId;
    });
    if ((int)out.size() > maxRows) out.resize((size_t)maxRows);
    return out;
}

std::vector<ResultItem> SearchEngine::RankFiles(const std::vector<std::wstring>& paths,
                                                const std::wstring& query, int take)
{
    std::vector<std::pair<const std::wstring*, int>> scored;
    scored.reserve(paths.size());
    for (const auto& path : paths)
    {
        size_t slash = path.find_last_of(L"\\/");
        std::wstring name = slash == std::wstring::npos ? path : path.substr(slash + 1);
        int s = FuzzyScore(name, query);
        if (s > 0) scored.emplace_back(&path, s);
    }
    std::sort(scored.begin(), scored.end(), [](const auto& a, const auto& b)
    {
        if (a.second != b.second) return a.second > b.second;
        if (a.first->size() != b.first->size()) return a.first->size() < b.first->size();
        return *a.first < *b.first;
    });
    std::vector<ResultItem> out;
    for (int i = 0; i < (int)scored.size() && i < take; i++)
        out.push_back(MakeFileItem(*scored[i].first, scored[i].second));
    return out;
}