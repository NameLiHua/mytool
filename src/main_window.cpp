#include "main_window.h"
#include "search_engine.h"
#include "icon_cache.h"
#include "everything.h"
#include "launcher.h"

#include <algorithm>
#include <cmath>
#include <thread>
#include <commctrl.h>
#include <imm.h>
#include <windowsx.h>

using std::min;
using std::max;

#include <gdiplus.h>

using namespace Gdiplus;

static const int IDC_EDIT = 1001;
static const UINT_PTR TIMER_PROBE = 1;
static const UINT_PTR TIMER_TRIM = 2;
static const UINT_PTR TIMER_LOG = 3;
static const UINT_PTR TIMER_POST_TRIM = 4;

static double QpcMs()
{
    static LARGE_INTEGER freq = {};
    if (freq.QuadPart == 0) QueryPerformanceFrequency(&freq);
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return (double)now.QuadPart * 1000.0 / (double)freq.QuadPart;
}

static Color Col(COLORREF c, BYTE a = 255)
{
    return Color(a, GetRValue(c), GetGValue(c), GetBValue(c));
}

static void AddRoundRect(GraphicsPath& path, const RectF& r, float radius)
{
    float rad = std::min(radius, std::min(r.Width, r.Height) / 2.0f);
    float d = rad * 2.0f;
    if (d <= 0.0f)
    {
        path.AddRectangle(r);
        return;
    }
    path.AddArc(r.X, r.Y, d, d, 180.0f, 90.0f);
    path.AddArc(r.X + r.Width - d, r.Y, d, d, 270.0f, 90.0f);
    path.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0.0f, 90.0f);
    path.AddArc(r.X, r.Y + r.Height - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
}

static void FillRoundRect(Graphics& g, Brush& brush, const RectF& r, float radius)
{
    GraphicsPath p;
    AddRoundRect(p, r, radius);
    g.FillPath(&brush, &p);
}

static bool IsImeComposing(HWND hwnd)
{
    HIMC himc = ImmGetContext(hwnd);
    if (!himc) return false;
    bool composing = ImmGetCompositionStringW(himc, GCS_COMPSTR, nullptr, 0) > 0;
    ImmReleaseContext(hwnd, himc);
    return composing;
}

MainWindow::MainWindow()
{
}

MainWindow::~MainWindow()
{
    if (_edit) RemoveWindowSubclass(_edit, EditProc, 1);
    if (_editFont) DeleteObject(_editFont);
    if (_editBrush) DeleteObject(_editBrush);
    if (_hwnd && IsWindow(_hwnd))
    {
        SetWindowLongPtrW(_hwnd, GWLP_USERDATA, 0);
        DestroyWindow(_hwnd);
    }
}

LRESULT CALLBACK MainWindow::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    MainWindow* self = nullptr;
    if (msg == WM_NCCREATE)
    {
        CREATESTRUCTW* cs = (CREATESTRUCTW*)lp;
        self = (MainWindow*)cs->lpCreateParams;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)self);
        if (self) self->_hwnd = hwnd;
    }
    else
    {
        self = (MainWindow*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    }
    if (!self) return DefWindowProcW(hwnd, msg, wp, lp);
    self->_hwnd = hwnd;
    return self->HandleMessage(msg, wp, lp);
}

bool MainWindow::Create(HINSTANCE hInst, SearchEngine* engine)
{
    _hInst = hInst;
    _engine = engine;
    _config = AppConfig::Load();

    HDC sdc = GetDC(nullptr);
    _dpi = GetDeviceCaps(sdc, LOGPIXELSX);
    ReleaseDC(nullptr, sdc);
    if (_dpi <= 0) _dpi = 96;
    _scale = (float)_dpi / 96.0f;

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.style = CS_DROPSHADOW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = L"MyLauncherMainWindow";
    RegisterClassExW(&wc);

    int w = (int)std::lround(_width * _scale);
    int h = (int)std::lround((_headerH + _rowH + _footerH + _bottomPad) * _scale);
    _hwnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, L"MyLauncherMainWindow", L"MyLauncher",
                            WS_POPUP | WS_CLIPCHILDREN, 0, 0, w, h, nullptr, nullptr, hInst, this);
    return _hwnd != nullptr;
}

void MainWindow::CreateEditControl()
{
    _edit = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | ES_LEFT,
                            0, 0, 10, 10, _hwnd, (HMENU)(INT_PTR)IDC_EDIT, _hInst, nullptr);
    SendMessageW(_edit, EM_SETCUEBANNER, TRUE, (LPARAM)L"搜索应用、系统设置或文件…");
    SendMessageW(_edit, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, 0);
    _editFont = CreateFontW(-MulDiv(15, _dpi, 96), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
    SendMessageW(_edit, WM_SETFONT, (WPARAM)_editFont, TRUE);
    SetWindowSubclass(_edit, EditProc, 1, (DWORD_PTR)this);
}

void MainWindow::ApplyTheme()
{
    bool dark = EqualsI(_config.theme, L"dark");
    if (dark)
    {
        _bg = RGB(31, 32, 36);
        _fg = RGB(243, 244, 246);
        _subFg = RGB(156, 163, 175);
        _selBg = RGB(47, 49, 56);
        _accent = RGB(96, 165, 250);
        _pillBg = RGB(55, 58, 66);
        _pillFg = RGB(203, 213, 225);
        _border = RGB(58, 60, 68);
        _dim = RGB(120, 126, 138);
    }
    else
    {
        _bg = RGB(255, 255, 255);
        _fg = RGB(17, 24, 39);
        _subFg = RGB(107, 114, 128);
        _selBg = RGB(242, 244, 248);
        _accent = RGB(37, 99, 235);
        _pillBg = RGB(238, 242, 247);
        _pillFg = RGB(71, 85, 105);
        _border = RGB(229, 231, 235);
        _dim = RGB(156, 163, 175);
    }
    if (_editBrush) { DeleteObject(_editBrush); _editBrush = nullptr; }
    _editBrush = CreateSolidBrush(_bg);
    if (!_titleFont)
    {
        float s = _scale;
        _titleFont.reset(new Font(L"Microsoft YaHei UI", 15.0f * s, FontStyleRegular, UnitPixel));
        _subFont.reset(new Font(L"Microsoft YaHei UI", 11.0f * s, FontStyleRegular, UnitPixel));
        _pillFont.reset(new Font(L"Microsoft YaHei UI", 10.0f * s, FontStyleRegular, UnitPixel));
        _footerFont.reset(new Font(L"Microsoft YaHei UI", 10.0f * s, FontStyleRegular, UnitPixel));
        _iconFont.reset(new Font(L"Microsoft YaHei UI", 13.0f * s, FontStyleBold, UnitPixel));
    }
    if (_hwnd) InvalidateRect(_hwnd, nullptr, FALSE);
}

void MainWindow::LayoutWindow()
{
    if (!_edit || !_hwnd) return;
    RECT rc;
    GetClientRect(_hwnd, &rc);
    int x = (int)std::lround(54.0f * _scale);
    int h = (int)std::lround(30.0f * _scale);
    int y = (int)std::lround((_headerH - 30.0f) / 2.0f * _scale);
    int w = std::max(10, (int)rc.right - x - (int)std::lround(20.0f * _scale));
    MoveWindow(_edit, x, y, w, h, TRUE);
}

void MainWindow::UpdateWindowRegion()
{
    if (!_hwnd) return;
    RECT rc;
    GetClientRect(_hwnd, &rc);
    int d = (int)std::lround(28.0f * _scale);
    HRGN rgn = CreateRoundRectRgn(0, 0, rc.right + 1, rc.bottom + 1, d, d);
    SetWindowRgn(_hwnd, rgn, TRUE);
}

int MainWindow::VisibleRowCount() const
{
    int maxRows = std::max(4, std::min(12, _config.maxRows));
    if (_rows.empty()) return 1;
    return std::min((int)_rows.size(), maxRows);
}

void MainWindow::ResizeToContent()
{
    if (!_hwnd) return;
    int rows = VisibleRowCount();
    int w = (int)std::lround(_width * _scale);
    int h = (int)std::lround((_headerH + rows * _rowH + _footerH + _bottomPad) * _scale);
    RECT wr;
    GetWindowRect(_hwnd, &wr);
    int newW = w, newH = h;
    int x = wr.left, y = wr.top;
    if (IsWindowVisible(_hwnd))
    {
        MONITORINFO mi = { sizeof(mi) };
        HMONITOR mon = MonitorFromWindow(_hwnd, MONITOR_DEFAULTTONEAREST);
        if (GetMonitorInfoW(mon, &mi))
        {
            if (y + newH > mi.rcWork.bottom) y = mi.rcWork.bottom - newH;
            if (y < mi.rcWork.top) y = mi.rcWork.top;
            if (x + newW > mi.rcWork.right) x = mi.rcWork.right - newW;
            if (x < mi.rcWork.left) x = mi.rcWork.left;
        }
        SetWindowPos(_hwnd, nullptr, x, y, newW, newH, SWP_NOZORDER | SWP_NOACTIVATE);
    }
    LayoutWindow();
    UpdateWindowRegion();
}

void MainWindow::PositionWindow()
{
    if (!_hwnd) return;
    int rows = VisibleRowCount();
    int w = (int)std::lround(_width * _scale);
    int h = (int)std::lround((_headerH + rows * _rowH + _footerH + _bottomPad) * _scale);
    POINT pt;
    GetCursorPos(&pt);
    HMONITOR mon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi = { sizeof(mi) };
    GetMonitorInfoW(mon, &mi);
    int workW = mi.rcWork.right - mi.rcWork.left;
    int workH = mi.rcWork.bottom - mi.rcWork.top;
    int x = mi.rcWork.left + (workW - w) / 2;
    int centerY = mi.rcWork.top + workH * 18 / 100;
    int y = centerY - h / 2;
    if (y < mi.rcWork.top) y = mi.rcWork.top;
    if (y + h > mi.rcWork.bottom) y = mi.rcWork.bottom - h;
    SetWindowPos(_hwnd, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE);
    LayoutWindow();
    UpdateWindowRegion();
}

void MainWindow::ApplyConfig(const AppConfig& cfg)
{
    _config = cfg;
    if (_config.maxRows < 4) _config.maxRows = 4;
    if (_config.maxRows > 12) _config.maxRows = 12;
    _config.theme = EqualsI(_config.theme, L"dark") ? L"dark" : L"light";
    if (!_hwnd || !_edit) return;
    ApplyTheme();
    RebuildRows(false);
    ResizeToContent();
    InvalidateRect(_hwnd, nullptr, FALSE);
}

void MainWindow::ShowLauncher()
{
    if (!_hwnd) return;
    AppConfig cfg = AppConfig::Load();
    if (cfg.theme != _config.theme || cfg.maxRows != _config.maxRows)
    {
        _config.theme = cfg.theme;
        _config.maxRows = cfg.maxRows;
        ApplyTheme();
    }
    _config = cfg;
    if (_config.maxRows < 4) _config.maxRows = 4;
    if (_config.maxRows > 12) _config.maxRows = 12;
    _config.theme = EqualsI(_config.theme, L"dark") ? L"dark" : L"light";

    KillTimer(_hwnd, TIMER_TRIM);
    _hoverRow = -1;
    if (_rows.empty()) RebuildRows(true);
    _selected = 0;
    _scrollTop = 0;
    PositionWindow();
    ShowWindow(_hwnd, SW_SHOW);
    SetForegroundWindow(_hwnd);
    SetFocus(_edit);
    SendMessageW(_edit, EM_SETSEL, 0, -1);
    InvalidateRect(_hwnd, nullptr, FALSE);

    if (!EverythingApi::IsRunning())
    {
        if (!_fileResults.empty() || _filesPending)
        {
            _filesPending = false;
            _filesPendingGen = -1;
            _fileResults.clear();
            RebuildRows(true);
        }
        SetTimer(_hwnd, TIMER_PROBE, 2000, nullptr);
    }
    else
    {
        if (!_lastQuery.empty() && _fileResults.empty() && !_filesPending)
        {
            _filesPending = true;
            _filesPendingGen = _gen;
            StartFilesQuery(_lastQuery, _gen);
        }
    }
    SetTimer(_hwnd, TIMER_POST_TRIM, 700, nullptr);
}

void MainWindow::HideLauncher()
{
    if (!_hwnd || !IsWindowVisible(_hwnd)) return;
    _hiding = true;
    ShowWindow(_hwnd, SW_HIDE);
    _hiding = false;
    KillTimer(_hwnd, TIMER_PROBE);
    KillTimer(_hwnd, TIMER_LOG);
    KillTimer(_hwnd, TIMER_POST_TRIM);
    SetTimer(_hwnd, TIMER_TRIM, 600000, nullptr);
}

void MainWindow::ToggleLauncher()
{
    if (!_hwnd) return;
    if (IsWindowVisible(_hwnd))
    {
        HideLauncher();
    }
    else
    {
        ShowLauncher();
    }
}

void MainWindow::RefreshAfterIndex()
{
    if (!_engine) return;
    if (_lastQuery.empty())
    {
        _memResults = _engine->SearchInMemory(L"", std::max(4, std::min(12, _config.maxRows)));
        RebuildRows(false);
    }
    else
    {
        RefreshMemoryForCurrentQuery();
    }
    if (!_prewarmed)
    {
        _prewarmed = true;
        // Icons are extracted lazily for visible rows only (keeps commit/WS small).
    }
    if (IsWindowVisible(_hwnd))
        SetTimer(_hwnd, TIMER_POST_TRIM, 450, nullptr);
    else
        SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);
    InvalidateRect(_hwnd, nullptr, FALSE);
}

void MainWindow::RefreshMemoryForCurrentQuery()
{
    if (!_engine) return;
    if (_lastQuery.empty())
    {
        _memResults = _engine->SearchInMemory(L"", std::max(4, std::min(12, _config.maxRows)));
    }
    else
    {
        _memResults = _engine->SearchInMemory(_lastQuery, std::max(4, std::min(12, _config.maxRows)));
    }
    RebuildRows(false);
    if (_hwnd) InvalidateRect(_hwnd, nullptr, FALSE);
}

void MainWindow::OnQueryChanged()
{
    std::wstring q = TrimW(GetWindowTextString(_edit));
    if (q == _lastQuery) return;
    _lastQuery = q;
    _gen++;
    int gen = _gen;
    _filesPending = false;
    _filesPendingGen = -1;
    _fileResults.clear();
    _lastRawCount = 0;
    _lastIpcMs = 0;
    _queryStartMs = NowMs();
    double t0 = QpcMs();
    if (_engine)
        _memResults = _engine->SearchInMemory(q, std::max(4, std::min(12, _config.maxRows)));
    else
        _memResults.clear();
    _memMs = QpcMs() - t0;
    KillTimer(_hwnd, TIMER_LOG);
    KillTimer(_hwnd, TIMER_PROBE);

    if (q.empty())
    {
        RebuildRows(true);
        InvalidateRect(_hwnd, nullptr, FALSE);
        return;
    }

    if (EverythingApi::IsRunning())
    {
        _filesPending = true;
        _filesPendingGen = gen;
        StartFilesQuery(q, gen);
    }
    else
    {
        SetTimer(_hwnd, TIMER_PROBE, 2000, nullptr);
    }

    RebuildRows(true);
    InvalidateRect(_hwnd, nullptr, FALSE);
    SetTimer(_hwnd, TIMER_LOG, 800, nullptr);
}

void MainWindow::StartFilesQuery(const std::wstring& query, int gen)
{
    if (!_hwnd) return;
    HWND hwnd = _hwnd;
    std::thread([hwnd, query, gen]()
    {
        double t0 = QpcMs();
        std::vector<std::wstring> raw;
        bool ok = EverythingApi::QueryLiteral(query, 200, raw);
        FilesMessage* msg = new FilesMessage();
        msg->gen = gen;
        msg->ipcMs = (uint64_t)(QpcMs() - t0);
        msg->rawCount = raw.size();
        if (ok && !raw.empty())
            msg->files = SearchEngine::RankFiles(raw, query, 12);
        if (!PostMessageW(hwnd, WM_APP_FILES, (WPARAM)gen, (LPARAM)msg))
            delete msg;
    }).detach();
}

void MainWindow::OnFilesMessage(FilesMessage* msg)
{
    if (!msg) return;
    int gen = msg->gen;
    uint64_t ipc = msg->ipcMs;
    size_t rawCount = msg->rawCount;
    std::vector<ResultItem> files = std::move(msg->files);
    delete msg;

    if (gen != _gen || _lastQuery.empty()) return;
    if (!_filesPending || _filesPendingGen != gen) return;
    _filesPending = false;
    _lastIpcMs = ipc;
    _lastRawCount = rawCount;
    _fileResults = std::move(files);
    RebuildRows(false);
    if (_hwnd) InvalidateRect(_hwnd, nullptr, FALSE);
    _loggedGen = -1;
    LogTiming();
    if (_hwnd) KillTimer(_hwnd, TIMER_LOG);
    // Release resident pages after each completed search (keeps idle working set tiny).
    SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);
}

void MainWindow::OnEverythingProbe()
{
    if (!_hwnd) return;
    if (!IsWindowVisible(_hwnd))
    {
        KillTimer(_hwnd, TIMER_PROBE);
        return;
    }
    if (!EverythingApi::IsRunning()) return;
    KillTimer(_hwnd, TIMER_PROBE);
    if (!_lastQuery.empty() && _fileResults.empty() && !_filesPending)
    {
        _gen++;
        _filesPending = true;
        _filesPendingGen = _gen;
        _selected = 0;
        _scrollTop = 0;
        StartFilesQuery(_lastQuery, _gen);
    }
    RebuildRows(false);
    InvalidateRect(_hwnd, nullptr, FALSE);
}

void MainWindow::LogTiming()
{
    if (_loggedGen == _gen) return;
    if (_lastQuery.empty()) return;
    _loggedGen = _gen;
    std::wstring q = _lastQuery;
    for (auto& ch : q) if (ch == L'"' || ch == L'\n' || ch == L'\r') ch = L'\'';
    uint64_t total = NowMs() - _queryStartMs;
    std::wstring line = StrFormat(L"q=\"%ls\" mem=%d files=%d raw=%d memMs=%.2f ipcMs=%llu totalMs=%llu",
                                  q.c_str(), (int)_memResults.size(), (int)_fileResults.size(),
                                  (int)_lastRawCount, _memMs, (unsigned long long)_lastIpcMs,
                                  (unsigned long long)total);
    TimingLog(line);
}

void MainWindow::RebuildRows(bool resetSelection)
{
    std::vector<Row> rows;
    int maxRows = std::max(4, std::min(12, _config.maxRows));
    bool evRunning = EverythingApi::IsRunning();

    if (_lastQuery.empty())
    {
        for (const auto& item : _memResults)
            rows.push_back({ item, true });
        if (rows.empty())
        {
            ResultItem hint;
            hint.kind = ResultKind::Hint;
            hint.targetType = TargetType::App;
            hint.title = L"输入关键词开始搜索";
            hint.subtitle = L"可搜索应用、系统设置、系统工具和文件，如：环境变量、代理、服务、hosts";
            hint.stableId = L"hint:empty";
            rows.push_back({ hint, false });
        }
    }
    else
    {
        bool evHint = !evRunning;
        size_t memTake = _memResults.size();
        if (evHint && (int)memTake >= maxRows) memTake = (size_t)std::max(0, maxRows - 1);
        for (size_t i = 0; i < memTake; i++)
            rows.push_back({ _memResults[i], true });

        if (evRunning)
        {
            for (const auto& f : _fileResults)
            {
                if ((int)rows.size() >= maxRows + 18) break;
                rows.push_back({ f, true });
            }
        }

        bool hasActionable = false;
        for (const auto& r : rows) if (r.actionable) { hasActionable = true; break; }
        if (!hasActionable && evRunning && !_filesPending)
        {
            ResultItem hint;
            hint.kind = ResultKind::Hint;
            hint.targetType = TargetType::App;
            hint.title = L"没有找到匹配的结果";
            hint.subtitle = L"换个关键词试试，或检查 Everything 是否已建立索引";
            hint.stableId = L"hint:none";
            rows.push_back({ hint, false });
        }
        if (evHint)
        {
            ResultItem hint;
            hint.kind = ResultKind::Hint;
            hint.targetType = TargetType::StartEverything;
            hint.title = L"Everything 未运行 — 选中本行按 Enter 启动文件搜索";
            hint.subtitle = L"文件搜索依赖 Everything；启动后会自动继续检索当前关键词";
            hint.stableId = L"hint:everything";
            rows.push_back({ hint, true });
        }
    }

    _rows = std::move(rows);
    if (resetSelection) { _selected = 0; _scrollTop = 0; }
    if (_selected >= (int)_rows.size()) _selected = (int)_rows.size() - 1;
    if (_selected < 0) _selected = 0;
    _hoverRow = -1;
    EnsureSelectionVisible();
    ResizeToContent();
}

void MainWindow::EnsureSelectionVisible()
{
    int vis = VisibleRowCount();
    if (_selected < _scrollTop) _scrollTop = _selected;
    if (_selected >= _scrollTop + vis) _scrollTop = _selected - vis + 1;
    int maxScroll = std::max(0, (int)_rows.size() - vis);
    if (_scrollTop > maxScroll) _scrollTop = maxScroll;
    if (_scrollTop < 0) _scrollTop = 0;
}

void MainWindow::MoveSelection(int delta)
{
    if (_rows.empty()) return;
    int n = (int)_rows.size();
    int s = _selected + delta;
    if (s < 0) s = 0;
    if (s >= n) s = n - 1;
    if (s == _selected) return;
    _selected = s;
    EnsureSelectionVisible();
    if (_hwnd) InvalidateRect(_hwnd, nullptr, FALSE);
}

void MainWindow::ActivateSelected(bool locate)
{
    if (_rows.empty()) return;
    if (_selected < 0 || _selected >= (int)_rows.size()) return;
    const Row& row = _rows[(size_t)_selected];
    if (!row.actionable) return;
    if (row.item.kind == ResultKind::Hint)
    {
        if (row.item.targetType == TargetType::StartEverything)
        {
            HideLauncher();
            ExecuteResult(row.item, false);
        }
        return;
    }
    HideLauncher();
    ExecuteResult(row.item, locate);
}

int MainWindow::HitTestRow(int x, int y) const
{
    if (_rows.empty()) return -1;
    float ls = _scale;
    int top = (int)std::lround(_headerH * ls);
    if (y < top) return -1;
    int vis = VisibleRowCount();
    int idx = (int)((y - top) / (_rowH * ls));
    if (idx < 0 || idx >= vis) return -1;
    idx += _scrollTop;
    if (idx < 0 || idx >= (int)_rows.size()) return -1;
    return idx;
}

LRESULT CALLBACK MainWindow::EditProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR ref)
{
    MainWindow* self = (MainWindow*)ref;
    if (!self) return DefSubclassProc(hwnd, msg, wp, lp);
    return self->HandleEditMessage(hwnd, msg, wp, lp);
}

LRESULT MainWindow::HandleEditMessage(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    (void)hwnd;
    if (msg == WM_KEYDOWN)
    {
        UINT vk = (UINT)wp;
        if (IsImeComposing(_edit))
        {
            return DefSubclassProc(_edit, msg, wp, lp);
        }
        bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        switch (vk)
        {
            case VK_DOWN: MoveSelection(1); return 0;
            case VK_UP: MoveSelection(-1); return 0;
            case VK_NEXT: MoveSelection(VisibleRowCount()); return 0;
            case VK_PRIOR: MoveSelection(-VisibleRowCount()); return 0;
            case VK_RETURN: ActivateSelected(ctrl); return 0;
            case VK_ESCAPE: HideLauncher(); return 0;
            case 'A':
                if (ctrl) { SendMessageW(_edit, EM_SETSEL, 0, -1); return 0; }
                break;
            default: break;
        }
    }
    else if (msg == WM_CHAR)
    {
        if (wp == VK_RETURN || wp == VK_ESCAPE) return 0;
    }
    else if (msg == WM_MOUSEWHEEL)
    {
        short delta = GET_WHEEL_DELTA_WPARAM(wp);
        if (delta != 0) MoveSelection(delta < 0 ? 1 : -1);
        return 0;
    }
    return DefSubclassProc(_edit, msg, wp, lp);
}

LRESULT MainWindow::HandleMessage(UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg)
    {
        case WM_CREATE:
        {
            CreateEditControl();
            ApplyTheme();
            if (_engine) _memResults = _engine->SearchInMemory(L"", std::max(4, std::min(12, _config.maxRows)));
            RebuildRows(true);
            return 0;
        }
        case WM_SIZE:
            LayoutWindow();
            UpdateWindowRegion();
            InvalidateRect(_hwnd, nullptr, FALSE);
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_CTLCOLOREDIT:
        {
            HDC hdc = (HDC)wp;
            if ((HWND)lp == _edit)
            {
                SetTextColor(hdc, _fg);
                SetBkColor(hdc, _bg);
                return (LRESULT)_editBrush;
            }
            break;
        }
        case WM_COMMAND:
            if (LOWORD(wp) == IDC_EDIT && HIWORD(wp) == EN_CHANGE)
            {
                OnQueryChanged();
                return 0;
            }
            break;
        case WM_PAINT:
        {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(_hwnd, &ps);
            RECT rc;
            GetClientRect(_hwnd, &rc);
            if (rc.right > 0 && rc.bottom > 0) Paint(hdc, rc);
            EndPaint(_hwnd, &ps);
            return 0;
        }
        case WM_MOUSEMOVE:
        {
            int row = HitTestRow(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
            if (row != _hoverRow)
            {
                _hoverRow = row;
                InvalidateRect(_hwnd, nullptr, FALSE);
            }
            TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, _hwnd, 0 };
            TrackMouseEvent(&tme);
            return 0;
        }
        case WM_MOUSELEAVE:
            if (_hoverRow != -1) { _hoverRow = -1; InvalidateRect(_hwnd, nullptr, FALSE); }
            return 0;
        case WM_LBUTTONDOWN:
        {
            int row = HitTestRow(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
            if (row >= 0)
            {
                _selected = row;
                EnsureSelectionVisible();
                ActivateSelected(false);
            }
            else
            {
                SetFocus(_edit);
            }
            return 0;
        }
        case WM_MOUSEWHEEL:
        {
            short delta = GET_WHEEL_DELTA_WPARAM(wp);
            if (delta != 0) MoveSelection(delta < 0 ? 1 : -1);
            return 0;
        }
        case WM_ACTIVATE:
            if (LOWORD(wp) == WA_INACTIVE && !_hiding && !_suppressDeactivateHide && IsWindowVisible(_hwnd))
                HideLauncher();
            return 0;
        case WM_CLOSE:
            HideLauncher();
            return 0;
        case WM_TIMER:
            if (wp == TIMER_PROBE) { OnEverythingProbe(); return 0; }
            if (wp == TIMER_TRIM)
            {
                KillTimer(_hwnd, TIMER_TRIM);
                if (!IsWindowVisible(_hwnd))
                {
                    SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);
                }
                return 0;
            }
            if (wp == TIMER_LOG)
            {
                if (_filesPending) { SetTimer(_hwnd, TIMER_LOG, 800, nullptr); return 0; }
                LogTiming();
                KillTimer(_hwnd, TIMER_LOG);
                SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);
                return 0;
            }
            if (wp == TIMER_POST_TRIM)
            {
                KillTimer(_hwnd, TIMER_POST_TRIM);
                SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);
                return 0;
            }
            break;
        case WM_APP_FILES:
            OnFilesMessage((FilesMessage*)lp);
            return 0;
        case WM_APP_INDEX:
            RefreshAfterIndex();
            return 0;
        case WM_DESTROY:
            KillTimer(_hwnd, TIMER_PROBE);
            KillTimer(_hwnd, TIMER_TRIM);
            KillTimer(_hwnd, TIMER_LOG);
            KillTimer(_hwnd, TIMER_POST_TRIM);
            PostQuitMessage(0);
            return 0;
        default:
            break;
    }
    return DefWindowProcW(_hwnd, msg, wp, lp);
}

void MainWindow::Paint(HDC hdc, const RECT& rc)
{
    int w = rc.right, h = rc.bottom;
    float s = _scale;

    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
    HGDIOBJ oldBmp = SelectObject(mem, bmp);

    {
        Graphics g(mem);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetPixelOffsetMode(PixelOffsetModeHalf);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);

        SolidBrush bgBrush(Col(_bg));
        g.FillRectangle(&bgBrush, 0, 0, w, h);

        // Search icon
        {
            Pen iconPen(Col(_subFg), 1.8f * s);
            float cx = 27.0f * s, cy = 27.0f * s, r = 6.5f * s;
            g.DrawEllipse(&iconPen, cx - r, cy - r, r * 2, r * 2);
            g.DrawLine(&iconPen, cx + r * 0.72f, cy + r * 0.72f, cx + r * 1.75f, cy + r * 1.75f);
        }

        // Divider under search area
        {
            Pen divPen(Col(_border), 1.0f);
            g.DrawLine(&divPen, 16.0f * s, _headerH * s, w - 16.0f * s, _headerH * s);
        }

        int vis = VisibleRowCount();
        StringFormat ellipsisFmt;
        ellipsisFmt.SetFormatFlags(StringFormatFlagsNoWrap);
        ellipsisFmt.SetTrimming(StringTrimmingEllipsisCharacter);
        ellipsisFmt.SetLineAlignment(StringAlignmentCenter);

        StringFormat pillFmt;
        pillFmt.SetAlignment(StringAlignmentCenter);
        pillFmt.SetLineAlignment(StringAlignmentCenter);
        pillFmt.SetFormatFlags(StringFormatFlagsNoWrap);

        for (int i = 0; i < vis; i++)
        {
            int idx = _scrollTop + i;
            if (idx < 0 || idx >= (int)_rows.size()) break;
            const Row& row = _rows[(size_t)idx];
            const ResultItem& item = row.item;
            bool selected = (idx == _selected);
            bool hover = (idx == _hoverRow && !selected);

            float top = (_headerH + i * _rowH) * s;
            RectF rowRect(8.0f * s, top + 2.0f * s, w - 16.0f * s, (_rowH - 4.0f) * s);
            if (selected)
            {
                SolidBrush selBrush(Col(_selBg));
                FillRoundRect(g, selBrush, rowRect, 10.0f * s);
                SolidBrush accentBrush(Col(_accent));
                RectF bar(13.0f * s, top + (_rowH - 22.0f) / 2.0f * s, 3.0f * s, 22.0f * s);
                FillRoundRect(g, accentBrush, bar, 1.5f * s);
            }
            else if (hover)
            {
                Color hc = EqualsI(_config.theme, L"dark") ? Color(255, 41, 43, 48) : Color(255, 248, 249, 251);
                SolidBrush hoverBrush(hc);
                FillRoundRect(g, hoverBrush, rowRect, 10.0f * s);
            }

            // Icon
            float cy = top + _rowH / 2.0f * s;
            float iconSize = 28.0f * s;
            float iconX = 30.0f * s;
            float iconY = cy - iconSize / 2.0f;
            RectF iconRect(iconX, iconY, iconSize, iconSize);
            HICON ico = nullptr;
            if (item.kind == ResultKind::File)
                ico = IconCache::GetForFile(item.iconPath);
            else
                ico = IconCache::Get(item.iconPath);
            if (ico)
            {
                // Draw through GDI so both 32-bit alpha icons and legacy mask icons keep
                // their transparent background (shows the current theme/row color).
                HDC hdc = g.GetHDC();
                if (hdc)
                {
                    int ix = (int)std::lround(iconRect.X);
                    int iy = (int)std::lround(iconRect.Y);
                    int isz = (int)std::lround(iconRect.Width);
                    DrawIconEx(hdc, ix, iy, ico, isz, isz, 0, nullptr, DI_NORMAL);
                    g.ReleaseHDC(hdc);
                }
            }
            else
            {
                SolidBrush iconBg(Col(selected ? _accent : _pillBg, selected ? (BYTE)230 : (BYTE)255));
                FillRoundRect(g, iconBg, iconRect, 7.0f * s);
                wchar_t ch = L'?';
                for (wchar_t c : item.title)
                {
                    if (c != L' ' && c != L'\t') { ch = c; break; }
                }
                if (ch >= L'a' && ch <= L'z') ch = (wchar_t)(ch - L'a' + L'A');
                wchar_t buf[2] = { ch, 0 };
                SolidBrush glyphBrush(selected ? Col(RGB(255, 255, 255)) : Col(_subFg));
                g.DrawString(buf, 1, _iconFont.get(), iconRect, &pillFmt, &glyphBrush);
            }

            // Kind pill
            const wchar_t* label = KindLabel(item.kind);
            RectF measured;
            g.MeasureString(label, -1, _pillFont.get(), PointF(0, 0), &measured);
            float pillW = std::max(46.0f * s, measured.Width + 16.0f * s);
            float pillH = 21.0f * s;
            float pillX = w - 18.0f * s - pillW;
            float pillY = cy - pillH / 2.0f;
            RectF pillRect(pillX, pillY, pillW, pillH);
            {
                COLORREF pbg = _pillBg, pfg = _pillFg;
                if (item.kind == ResultKind::Setting) { pbg = EqualsI(_config.theme, L"dark") ? RGB(38, 53, 78) : RGB(232, 240, 255); pfg = EqualsI(_config.theme, L"dark") ? RGB(147, 197, 253) : RGB(29, 78, 216); }
                else if (item.kind == ResultKind::Tool) { pbg = EqualsI(_config.theme, L"dark") ? RGB(45, 58, 48) : RGB(234, 246, 236); pfg = EqualsI(_config.theme, L"dark") ? RGB(134, 239, 172) : RGB(22, 101, 52); }
                else if (item.kind == ResultKind::File) { pbg = EqualsI(_config.theme, L"dark") ? RGB(60, 52, 44) : RGB(255, 243, 224); pfg = EqualsI(_config.theme, L"dark") ? RGB(253, 186, 116) : RGB(154, 52, 18); }
                SolidBrush pillBgBrush(Col(pbg));
                FillRoundRect(g, pillBgBrush, pillRect, pillH / 2.0f);
                SolidBrush pillFgBrush(Col(pfg));
                g.DrawString(label, -1, _pillFont.get(), pillRect, &pillFmt, &pillFgBrush);
            }

            // Title and subtitle
            float textX = 68.0f * s;
            float textW = std::max(10.0f, pillX - 12.0f * s - textX);
            RectF titleRect(textX, cy - 20.0f * s, textW, 22.0f * s);
            RectF subRect(textX, cy + 1.0f * s, textW, 18.0f * s);
            SolidBrush titleBrush(Col(item.kind == ResultKind::Hint && !row.actionable ? _subFg : _fg));
            SolidBrush subBrush(Col(_subFg));
            g.DrawString(item.title.c_str(), (INT)item.title.size(), _titleFont.get(), titleRect, &ellipsisFmt, &titleBrush);
            g.DrawString(item.subtitle.c_str(), (INT)item.subtitle.size(), _subFont.get(), subRect, &ellipsisFmt, &subBrush);
        }

        // Scrollbar when rows exceed visible area
        if ((int)_rows.size() > vis && vis > 0)
        {
            float trackX = w - 6.0f * s;
            float trackTop = (_headerH + 8.0f) * s;
            float trackH = (vis * _rowH - 16.0f) * s;
            float thumbH = std::max(18.0f * s, trackH * vis / (float)_rows.size());
            int maxScroll = (int)_rows.size() - vis;
            float t = maxScroll > 0 ? (float)_scrollTop / (float)maxScroll : 0.0f;
            float thumbY = trackTop + (trackH - thumbH) * t;
            SolidBrush sb(Col(_border));
            FillRoundRect(g, sb, RectF(trackX, thumbY, 2.5f * s, thumbH), 1.25f * s);
        }

        // Footer
        {
            float footerY = (_headerH + vis * _rowH + 2.0f) * s;
            float footerH = (_footerH - 4.0f) * s;
            RectF leftRect(20.0f * s, footerY, w * 0.62f, footerH);
            std::wstring leftText = _lastQuery.empty()
                ? L"输入关键词搜索应用、系统设置和文件"
                : L"↑↓ 选择   Enter 打开   Ctrl+Enter 定位   Esc 关闭";
            StringFormat fLeft;
            fLeft.SetLineAlignment(StringAlignmentCenter);
            fLeft.SetFormatFlags(StringFormatFlagsNoWrap);
            fLeft.SetTrimming(StringTrimmingEllipsisCharacter);
            SolidBrush footerBrush(Col(_dim));
            g.DrawString(leftText.c_str(), (INT)leftText.size(), _footerFont.get(), leftRect, &fLeft, &footerBrush);

            std::wstring rightText;
            if (!_lastQuery.empty())
            {
                if (_filesPending) rightText = L"正在搜索文件…";
                else if (!EverythingApi::IsRunning()) rightText = L"Everything 未运行";
                else if (!_fileResults.empty()) rightText = StrFormat(L"文件 %d 项", (int)_fileResults.size());
                else rightText = L"无文件匹配";
            }
            if (!rightText.empty())
            {
                RectF rightRect(w * 0.62f, footerY, w - 20.0f * s - w * 0.62f, footerH);
                StringFormat fRight;
                fRight.SetAlignment(StringAlignmentFar);
                fRight.SetLineAlignment(StringAlignmentCenter);
                fRight.SetFormatFlags(StringFormatFlagsNoWrap);
                fRight.SetTrimming(StringTrimmingEllipsisCharacter);
                g.DrawString(rightText.c_str(), (INT)rightText.size(), _footerFont.get(), rightRect, &fRight, &footerBrush);
            }
        }

        // Outer border
        {
            Pen borderPen(Col(_border), 1.0f);
            GraphicsPath borderPath;
            AddRoundRect(borderPath, RectF(0.5f, 0.5f, (float)w - 1.0f, (float)h - 1.0f), 14.0f * s);
            g.DrawPath(&borderPen, &borderPath);
        }
    }

    BitBlt(hdc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
    SelectObject(mem, oldBmp);
    DeleteObject(bmp);
    DeleteDC(mem);
}