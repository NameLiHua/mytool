#include "selftest.h"
#include "config.h"
#include "everything.h"
#include "search_engine.h"
#include "fuzzy.h"

#include <psapi.h>

#pragma comment(lib, "psapi.lib")

namespace
{
    struct MemSample
    {
        SIZE_T ws = 0;
        SIZE_T priv = 0;
        DWORD handles = 0;
        SIZE_T peb = 0;
        SIZE_T pages = 0;
    };

    MemSample SampleMemory()
    {
        PROCESS_MEMORY_COUNTERS_EX pmc = {};
        pmc.cb = sizeof(pmc);
        MemSample s;
        if (GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&pmc, sizeof(pmc)))
        {
            s.ws = pmc.WorkingSetSize;
            s.priv = pmc.PrivateUsage;
            s.pages = pmc.PagefileUsage;
        }
        GetProcessHandleCount(GetCurrentProcess(), &s.handles);
        return s;
    }

    double MB(SIZE_T bytes) { return (double)bytes / (1024.0 * 1024.0); }

    std::wstring JoinTitles(const std::vector<ResultItem>& items, int n)
    {
        std::wstring s;
        for (int i = 0; i < (int)items.size() && i < n; i++)
        {
            if (!s.empty()) s += L" | ";
            s += items[i].title;
            s += L"[";
            s += KindLabel(items[i].kind);
            s += L"]";
        }
        return s;
    }

    std::wstring BaseName(const std::wstring& path)
    {
        size_t slash = path.find_last_of(L"\\/");
        return slash == std::wstring::npos ? path : path.substr(slash + 1);
    }

    bool ContainsNoCase(const std::wstring& hay, const std::wstring& needle)
    {
        return ToLowerW(hay).find(ToLowerW(needle)) != std::wstring::npos;
    }
}

int RunSelfTest(const std::wstring& outPath)
{
    std::wstring report;
    int fails = 0;
    int passes = 0;

    auto Add = [&](bool pass, const std::wstring& name, const std::wstring& detail)
    {
        report += pass ? L"[PASS] " : L"[FAIL] ";
        report += name;
        report += L" | ";
        report += detail;
        report += L"\r\n";
        if (pass) passes++; else fails++;
    };
    auto Info = [&](const std::wstring& text)
    {
        report += L"[INFO] " + text + L"\r\n";
    };

    EverythingApi::Init();

    MemSample mBase = SampleMemory();
    Info(StrFormat(L"selftest start WS=%.2fMB Private=%.2fMB Handles=%lu",
                   MB(mBase.ws), MB(mBase.priv), (unsigned long)mBase.handles));

    SearchEngine engine;
    engine.Init(nullptr, 0);
    uint64_t waitStart = NowMs();
    while (!engine.Apps().Snapshot() && NowMs() - waitStart < 15000) Sleep(20);
    auto snap = engine.Apps().Snapshot();
    size_t appCount = snap ? snap->size() : 0;
    uint64_t indexMs = NowMs() - waitStart;
    Add(appCount > 0, L"B2.app_index", StrFormat(L"appCount=%d indexMs=%llu", (int)appCount, (unsigned long long)indexMs));

    // -------- B3 catalog --------
    size_t catCount = engine.SettingCount();
    Add(catCount >= 80, L"B3.catalog_count", StrFormat(L"count=%d (>=80)", (int)catCount));
    std::vector<std::wstring> cats = engine.SettingCategories();
    const wchar_t* expectedCats[] = { L"系统", L"网络", L"显示与声音", L"个性化", L"账户", L"时间与语言", L"应用", L"隐私与安全", L"硬件", L"文件夹", L"高级工具" };
    std::wstring missingCats;
    for (const wchar_t* c : expectedCats)
    {
        if (std::find(cats.begin(), cats.end(), c) == cats.end())
        {
            if (!missingCats.empty()) missingCats += L",";
            missingCats += c;
        }
    }
    std::wstring catList;
    for (const auto& c : cats) { if (!catList.empty()) catList += L","; catList += c; }
    Add(missingCats.empty() && cats.size() == 11, L"B3.catalog_categories",
        StrFormat(L"categories=%d [%ls] missing=[%ls]", (int)cats.size(), catList.c_str(), missingCats.c_str()));

    bool hasGpeditFile = FileExistsW(ExpandEnv(L"%SystemRoot%\\System32\\gpedit.msc"));
    auto gpeditRes = engine.SearchInMemory(L"组策略", 6);
    bool gpeditShown = false;
    for (const auto& r : gpeditRes) if (r.title == L"组策略") gpeditShown = true;
    if (!hasGpeditFile)
        Add(!gpeditShown, L"B3.hide_missing_gpedit", L"gpedit.msc absent -> hidden; results: " + JoinTitles(gpeditRes, 3));
    else
        Info(L"gpedit.msc exists on this machine, skip hide check");

    // -------- B4 env shortcut --------
    const wchar_t* envQueries[] = { L"环境", L"环境变量", L"env", L"path", L"huanjing", L"hj" };
    for (const wchar_t* q : envQueries)
    {
        auto r = engine.SearchInMemory(q, 6);
        std::wstring detail = L"top: " + JoinTitles(r, 3);
        bool ok = !r.empty() && r[0].title == L"环境变量" && r[0].kind == ResultKind::Setting &&
                  r[0].targetType == TargetType::Rundll32 &&
                  r[0].subtitle.find(L"系统设置") != std::wstring::npos &&
                  r[0].args.find(L"EditEnvironmentVariables") != std::wstring::npos &&
                  r[0].target.find(L"rundll32") != std::wstring::npos;
        if (ok)
        {
            detail += L" ; target=" + r[0].target + L" args=" + r[0].args;
        }
        Add(ok, std::wstring(L"B4.env_query ") + q, detail);
    }

    // -------- B5 spot checks --------
    struct Expect { const wchar_t* q; const wchar_t* title; };
    const Expect spots[] = {
        { L"服务", L"服务" },
        { L"代理", L"代理" },
        { L"网络连接", L"网络连接" },
        { L"设备管理器", L"设备管理器" },
        { L"蓝牙", L"蓝牙" },
        { L"回收站", L"回收站" },
        { L"任务管理器", L"任务管理器" },
        { L"默认应用", L"默认应用" },
        { L"启动文件夹", L"启动文件夹" },
        { L"启动", L"启动文件夹" },
        { L"设置", L"Windows 设置" },
        { L"鼠标", L"鼠标和触摸板" },
        { L"系统信息", L"系统信息" },
        { L"记事本", L"记事本" },
        { L"cmd", L"命令提示符" },
        { L"powershell", L"Windows PowerShell" },
    };
    for (const auto& sp : spots)
    {
        auto r = engine.SearchInMemory(sp.q, 6);
        bool ok = !r.empty() && r[0].title == sp.title;
        Add(ok, std::wstring(L"B5.spot ") + sp.q,
            std::wstring(L"expect=") + sp.title + L" ; got: " + JoinTitles(r, 3));
    }

    // Verify targets exist for env entry pieces
    ResultItem envItem;
    {
        auto r = engine.SearchInMemory(L"环境", 3);
        if (!r.empty()) envItem = r[0];
    }
    if (!envItem.title.empty())
    {
        std::wstring sysdm = ExpandEnv(L"%SystemRoot%\\System32\\sysdm.cpl");
        Add(FileExistsW(envItem.target) && FileExistsW(sysdm), L"B4.env_targets",
            L"rundll32=" + envItem.target + L" sysdm=" + sysdm);
    }

    // -------- B2 fuzzy ordering unit + pinyin --------
    int sPrefix = FuzzyScore(L"abc", L"ab");
    int sBoundary = FuzzyScore(L"x_ab", L"ab");
    int sSubseq = FuzzyScore(L"xaxb", L"ab");
    Add(sPrefix > sBoundary && sBoundary > sSubseq, L"B2.fuzzy_order",
        StrFormat(L"prefix=%d boundary=%d subsequence=%d", sPrefix, sBoundary, sSubseq));

    if (snap)
    {
        int tested = 0;
        for (const auto& app : *snap)
        {
            bool hasCjk = false;
            for (wchar_t c : app.name) if (IsCjk(c)) { hasCjk = true; break; }
            if (!hasCjk || app.fullPinyin.size() < 2 || app.initials.size() < 2) continue;
            auto r1 = engine.SearchInMemory(app.fullPinyin, 80);
            auto r2 = engine.SearchInMemory(app.initials, 80);
            bool f1 = false, f2 = false;
            for (const auto& x : r1) if (x.kind == ResultKind::App && x.title == app.name) f1 = true;
            for (const auto& x : r2) if (x.kind == ResultKind::App && x.title == app.name) f2 = true;
            Add(f1 && f2, StrFormat(L"B2.pinyin %ls", app.name.c_str()),
                StrFormat(L"full=%ls(%d) initials=%ls(%d)", app.fullPinyin.c_str(), f1 ? 1 : 0,
                          app.initials.c_str(), f2 ? 1 : 0));
            if (++tested >= 3) break;
        }
        if (tested == 0) Add(false, L"B2.pinyin", L"no CJK/full-pinyin app found in index");
    }
    else
    {
        Add(false, L"B2.pinyin", L"app index snapshot null");
    }

    auto hotRes = engine.SearchInMemory(L"", 6);
    Add(hotRes.empty() || hotRes[0].kind == ResultKind::App, L"B2.empty_query",
        L"top: " + JoinTitles(hotRes, 6));

    // -------- B6 flat mixed kinds --------
    auto mix = engine.SearchInMemory(L"设置", 12);
    bool hasSetting = false, hasApp = false;
    std::wstring kinds;
    for (const auto& r : mix)
    {
        if (r.kind == ResultKind::Setting) hasSetting = true;
        if (r.kind == ResultKind::App) hasApp = true;
        if (!kinds.empty()) kinds += L",";
        kinds += KindLabel(r.kind);
    }
    Add(hasSetting, L"B6.kind_mix", L"setting=" + std::wstring(hasSetting ? L"1" : L"0") +
        L" app=" + std::wstring(hasApp ? L"1" : L"0") + L" kinds=[" + kinds + L"]");

    // -------- B7 file ranking + Everything literal --------
    {
        std::vector<std::wstring> testPaths = {
            L"C:\\zz\\zzzzzzzz环境.txt",
            L"C:\\aa\\环境.txt",
            L"C:\\bb\\我的环境配置.txt",
            L"C:\\cc\\other.txt",
        };
        auto ranked = SearchEngine::RankFiles(testPaths, L"环境", 10);
        bool ok = ranked.size() == 3 && ranked[0].title == L"环境.txt" && ranked[1].title == L"我的环境配置.txt";
        Add(ok, L"B7.file_rank", L"order: " + JoinTitles(ranked, 5));
    }

    bool evRunning = EverythingApi::IsRunning();
    bool evAvail = EverythingApi::Available();
    Add(evAvail, L"B7.everything_dll", evAvail ? L"embedded Everything.dll loaded" : L"failed to load embedded Everything.dll");
    Add(evRunning, L"B7.everything_running", evRunning ? L"EVERYTHING_TASKBAR_NOTIFICATION found" : L"Everything not running");

    if (evAvail && evRunning)
    {
        const wchar_t* illegalNames[] = { L"ext:txt", L"a|b", L"*.txt" };
        for (const wchar_t* tok : illegalNames)
        {
            std::vector<std::wstring> raw, lit;
            bool rok = EverythingApi::QueryRaw(tok, 30, raw);
            bool lok = EverythingApi::QueryLiteral(tok, 30, lit);
            std::wstring first;
            if (!lit.empty()) first = BaseName(lit[0]);
            bool ok = rok && lok && raw.size() > 0 && lit.empty();
            Add(ok, std::wstring(L"B7.literal_escape ") + tok,
                StrFormat(L"raw=%d literal=%d firstLiteral=%ls", (int)raw.size(), (int)lit.size(), first.c_str()));
        }
        {
            std::vector<std::wstring> lit;
            bool lok = EverythingApi::QueryLiteral(L"report final", 30, lit);
            bool allContain = true;
            for (const auto& p : lit) if (!ContainsNoCase(BaseName(p), L"report final")) allContain = false;
            Add(lok && allContain, L"B7.literal_phrase_space",
                StrFormat(L"literal=%d allContainPhrase=%d", (int)lit.size(), allContain ? 1 : 0));
        }
        {
            std::vector<std::wstring> lit;
            bool lok = EverythingApi::QueryLiteral(L"环境", 200, lit);
            bool allContain = true;
            for (const auto& p : lit) if (!ContainsNoCase(BaseName(p), L"环境")) allContain = false;
            auto ranked = SearchEngine::RankFiles(lit, L"环境", 12);
            Add(lok && !lit.empty() && allContain, L"B7.literal_cjk",
                StrFormat(L"raw=%d ranked=%d top=%ls", (int)lit.size(), (int)ranked.size(),
                          !ranked.empty() ? ranked[0].title.c_str() : L"(none)"));
        }
    }

    // -------- C2/C6 500 queries stability --------
    {
        std::vector<std::wstring> qs = { L"环境", L"服务", L"代理", L"设置", L"env", L"hj", L"网络连接", L"蓝牙", L"回收站", L"任务管理器" };
        int emptyCount = 0;
        MemSample before = SampleMemory();
        for (int i = 0; i < 500; i++)
        {
            auto r = engine.SearchInMemory(qs[(size_t)i % qs.size()], 12);
            if (r.empty()) emptyCount++;
        }
        MemSample after = SampleMemory();
        double growth = after.ws > before.ws ? MB(after.ws - before.ws) : 0.0;
        Add(emptyCount == 0 && growth <= 5.0, L"C6.500_queries",
            StrFormat(L"empty=%d WS %.2f -> %.2f MB (growth %.2f MB) Private %.2f -> %.2f MB handles %lu -> %lu",
                      emptyCount, MB(before.ws), MB(after.ws), growth, MB(before.priv), MB(after.priv),
                      (unsigned long)before.handles, (unsigned long)after.handles));
    }

    // -------- config load --------
    {
        AppConfig cfg = AppConfig::Load();
        ParsedHotkey hk;
        bool parsed = ParseHotkeyText(cfg.hotkey, hk);
        Add(parsed, L"B1.config_load",
            StrFormat(L"hotkey=%ls mods=0x%X vk=0x%X maxRows=%d autostart=%d theme=%ls", cfg.hotkey.c_str(), hk.mods, hk.vk,
                      cfg.maxRows, cfg.autostart ? 1 : 0, cfg.theme.c_str()));
    }

    MemSample mEnd = SampleMemory();
    Info(StrFormat(L"selftest end WS=%.2fMB Private=%.2fMB Handles=%lu", MB(mEnd.ws), MB(mEnd.priv), (unsigned long)mEnd.handles));
    report += StrFormat(L"SUMMARY passes=%d fails=%d\r\n", passes, fails);

    engine.Stop();
    WriteFileUtf8(outPath, WideToUtf8(report));
    return fails == 0 ? 0 : 1;
}