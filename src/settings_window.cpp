#include "settings_window.h"
#include "resource.h"

#include <algorithm>
#include <memory>
#include <commctrl.h>

using std::min;
using std::max;

#include <gdiplus.h>

using namespace Gdiplus;

static const int IDC_HOTKEY = 101;
static const int IDC_THEME = 102;
static const int IDC_ROWS = 103;
static const int IDC_AUTOSTART = 104;
static const int IDC_HOTKEY_HINT = 110;
static const int IDC_HOTKEY_LABEL = 111;
static const int IDC_THEME_LABEL = 112;
static const int IDC_ROWS_LABEL = 113;

struct SettingsState
{
    HWND hwnd = nullptr;
    HWND hotkey = nullptr;
    HWND theme = nullptr;
    HWND rows = nullptr;
    HWND autostart = nullptr;
    HFONT font = nullptr;
    HFONT fontBold = nullptr;
    HFONT fontSmall = nullptr;
    HBRUSH bgBrush = nullptr;
    int dpi = 96;

    AppConfig orig;
    AppConfig result;
    uint32_t capturedMods = 0;
    uint32_t capturedVk = 0;
    bool hasCaptured = false;
    bool saved = false;
    bool closed = false;
    bool quitting = false;
    WPARAM quitCode = 0;
    bool capturing = false;
    std::wstring displayBeforeCapture;
};

static int S(const SettingsState* st, int v)
{
    return MulDiv(v, st->dpi, 96);
}

static void ApplyFont(HWND hwnd, HFONT font)
{
    if (hwnd && font) SendMessageW(hwnd, WM_SETFONT, (WPARAM)font, TRUE);
}

static void RestoreHotkeyDisplay(SettingsState* st)
{
    if (!st->hotkey) return;
    if (st->hasCaptured)
        SetWindowTextString(st->hotkey, HotkeyToText(st->capturedMods, st->capturedVk));
    else
        SetWindowTextString(st->hotkey, st->displayBeforeCapture);
}

static LRESULT CALLBACK HotkeyEditProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR ref)
{
    SettingsState* st = (SettingsState*)ref;
    if (!st) return DefSubclassProc(hwnd, msg, wp, lp);

    if (msg == WM_KEYDOWN)
    {
        UINT vk = (UINT)wp;
        if (vk == VK_CONTROL || vk == VK_MENU || vk == VK_SHIFT || vk == VK_LWIN || vk == VK_RWIN)
            return 0;
        if (vk == VK_ESCAPE)
        {
            st->hasCaptured = false;
            st->capturedMods = 0;
            st->capturedVk = 0;
            SetWindowTextString(hwnd, st->displayBeforeCapture);
            return 0;
        }
        if (vk == VK_RETURN || vk == VK_TAB)
        {
            if (vk == VK_TAB) return DefSubclassProc(hwnd, msg, wp, lp);
            return 0;
        }
        uint32_t mods = 0;
        if (GetKeyState(VK_CONTROL) & 0x8000) mods |= MOD_CONTROL;
        if (GetKeyState(VK_MENU) & 0x8000) mods |= MOD_ALT;
        if (GetKeyState(VK_SHIFT) & 0x8000) mods |= MOD_SHIFT;
        if ((GetKeyState(VK_LWIN) & 0x8000) || (GetKeyState(VK_RWIN) & 0x8000)) mods |= MOD_WIN;
        if (mods == 0) return 0;
        if (!IsCapturableHotkeyVk(vk)) return 0;
        st->capturedMods = mods;
        st->capturedVk = vk;
        st->hasCaptured = true;
        SetWindowTextString(hwnd, HotkeyToText(mods, vk));
        return 0;
    }
    if (msg == WM_CHAR) return 0;
    if (msg == WM_PASTE || msg == WM_CUT || msg == WM_CLEAR || msg == WM_UNDO) return 0;
    if (msg == WM_SETFOCUS)
    {
        st->capturing = true;
        // Keep showing the current hotkey until the user actually presses a new combination.
        if (!st->hasCaptured && !st->displayBeforeCapture.empty())
            SetWindowTextString(hwnd, st->displayBeforeCapture);
        return 0;
    }
    if (msg == WM_KILLFOCUS)
    {
        st->capturing = false;
        RestoreHotkeyDisplay(st);
    }
    return DefSubclassProc(hwnd, msg, wp, lp);
}

static LRESULT CALLBACK SettingsWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

static bool CreateControls(SettingsState* st)
{
    HINSTANCE hInst = (HINSTANCE)GetWindowLongPtrW(st->hwnd, GWLP_HINSTANCE);
    RECT crc;
    GetClientRect(st->hwnd, &crc);
    int W = crc.right, H = crc.bottom;

    auto mkLabel = [&](const wchar_t* text, int x, int y, int w, int h, int id) -> HWND
    {
        return CreateWindowExW(0, L"STATIC", text, WS_CHILD | WS_VISIBLE | SS_LEFT, x, y, w, h,
                               st->hwnd, (HMENU)(INT_PTR)id, hInst, nullptr);
    };

    int mx = S(st, 26);
    int labelW = S(st, 200);
    HWND lbl1 = mkLabel(L"全局快捷键", mx, S(st, 24), labelW, S(st, 20), IDC_HOTKEY_LABEL);
    ApplyFont(lbl1, st->font);

    st->hotkey = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_CENTER | ES_AUTOHSCROLL | ES_READONLY,
                                 mx, S(st, 48), S(st, 240), S(st, 32), st->hwnd, (HMENU)(INT_PTR)IDC_HOTKEY, hInst, nullptr);
    ApplyFont(st->hotkey, st->fontBold);
    SendMessageW(st->hotkey, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, 4);
    SetWindowSubclass(st->hotkey, HotkeyEditProc, 1, (DWORD_PTR)st);

    HWND hint = mkLabel(L"点击输入框后按下新组合键（需包含 Ctrl / Alt / Shift / Win）", mx, S(st, 86), S(st, 380), S(st, 18), IDC_HOTKEY_HINT);
    ApplyFont(hint, st->fontSmall);

    HWND lbl2 = mkLabel(L"界面主题", mx, S(st, 120), labelW, S(st, 20), IDC_THEME_LABEL);
    ApplyFont(lbl2, st->font);
    st->theme = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
                                mx, S(st, 144), S(st, 180), S(st, 120), st->hwnd, (HMENU)(INT_PTR)IDC_THEME, hInst, nullptr);
    SendMessageW(st->theme, CB_ADDSTRING, 0, (LPARAM)L"浅色");
    SendMessageW(st->theme, CB_ADDSTRING, 0, (LPARAM)L"深色");
    SendMessageW(st->theme, CB_SETCURSEL, EqualsI(st->orig.theme, L"dark") ? 1 : 0, 0);
    ApplyFont(st->theme, st->font);

    HWND lbl3 = mkLabel(L"最大显示行数", mx, S(st, 184), labelW, S(st, 20), IDC_ROWS_LABEL);
    ApplyFont(lbl3, st->font);
    st->rows = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
                               mx, S(st, 208), S(st, 100), S(st, 240), st->hwnd, (HMENU)(INT_PTR)IDC_ROWS, hInst, nullptr);
    for (int r = 4; r <= 12; r++)
        SendMessageW(st->rows, CB_ADDSTRING, 0, (LPARAM)StrFormat(L"%d 行", r).c_str());
    int rowSel = std::max(0, std::min(8, st->orig.maxRows - 4));
    SendMessageW(st->rows, CB_SETCURSEL, rowSel, 0);
    ApplyFont(st->rows, st->font);

    st->autostart = CreateWindowExW(0, L"BUTTON", L"开机时自动启动", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
                                    mx, S(st, 258), S(st, 260), S(st, 24), st->hwnd, (HMENU)(INT_PTR)IDC_AUTOSTART, hInst, nullptr);
    ApplyFont(st->autostart, st->font);
    SendMessageW(st->autostart, BM_SETCHECK, st->orig.autostart ? BST_CHECKED : BST_UNCHECKED, 0);

    int btnW = S(st, 92), btnH = S(st, 34);
    int btnY = H - S(st, 20) - btnH;
    HWND ok = CreateWindowExW(0, L"BUTTON", L"保存", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                              W - mx - btnW * 2 - S(st, 10), btnY, btnW, btnH, st->hwnd, (HMENU)IDOK, hInst, nullptr);
    ApplyFont(ok, st->font);
    HWND cancel = CreateWindowExW(0, L"BUTTON", L"取消", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                                  W - mx - btnW, btnY, btnW, btnH, st->hwnd, (HMENU)IDCANCEL, hInst, nullptr);
    ApplyFont(cancel, st->font);

    SetWindowTextString(st->hotkey, st->orig.hotkey);
    st->displayBeforeCapture = st->orig.hotkey;
    return true;
}

static void CommitSave(SettingsState* st)
{
    AppConfig cfg = st->orig;
    if (st->hasCaptured && st->capturedVk != 0)
    {
        cfg.hotkey = HotkeyToText(st->capturedMods, st->capturedVk);
    }
    int ti = (int)SendMessageW(st->theme, CB_GETCURSEL, 0, 0);
    cfg.theme = ti == 1 ? L"dark" : L"light";
    int ri = (int)SendMessageW(st->rows, CB_GETCURSEL, 0, 0);
    if (ri < 0) ri = 4;
    cfg.maxRows = 4 + ri;
    cfg.autostart = SendMessageW(st->autostart, BM_GETCHECK, 0, 0) == BST_CHECKED;
    st->result = cfg;
    st->saved = true;
    DestroyWindow(st->hwnd);
}

static LRESULT CALLBACK SettingsWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    SettingsState* st = nullptr;
    if (msg == WM_NCCREATE)
    {
        CREATESTRUCTW* cs = (CREATESTRUCTW*)lp;
        st = (SettingsState*)cs->lpCreateParams;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)st);
        st->hwnd = hwnd;
    }
    else
    {
        st = (SettingsState*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    }
    if (!st) return DefWindowProcW(hwnd, msg, wp, lp);

    switch (msg)
    {
        case WM_CREATE:
        {
            HDC dc = GetDC(hwnd);
            st->dpi = GetDeviceCaps(dc, LOGPIXELSX);
            ReleaseDC(hwnd, dc);
            if (st->dpi <= 0) st->dpi = 96;
            st->font = CreateFontW(-MulDiv(10, st->dpi, 72), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                   DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                   DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
            st->fontBold = CreateFontW(-MulDiv(11, st->dpi, 72), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                       DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                       DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
            st->fontSmall = CreateFontW(-MulDiv(9, st->dpi, 72), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                        DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
            st->bgBrush = CreateSolidBrush(RGB(255, 255, 255));
            CreateControls(st);
            return 0;
        }
        case WM_CTLCOLORSTATIC:
        {
            HDC hdc = (HDC)wp;
            SetBkColor(hdc, RGB(255, 255, 255));
            int id = GetDlgCtrlID((HWND)lp);
            SetTextColor(hdc, id == IDC_HOTKEY_HINT ? RGB(120, 126, 138) : RGB(17, 24, 39));
            return (LRESULT)st->bgBrush;
        }
        case WM_CTLCOLORBTN:
        {
            HDC hdc = (HDC)wp;
            SetBkColor(hdc, RGB(255, 255, 255));
            return (LRESULT)st->bgBrush;
        }
        case WM_CTLCOLOREDIT:
        {
            HDC hdc = (HDC)wp;
            SetBkColor(hdc, RGB(248, 250, 252));
            SetTextColor(hdc, RGB(17, 24, 39));
            return (LRESULT)st->bgBrush;
        }
        case WM_COMMAND:
        {
            int id = LOWORD(wp);
            int code = HIWORD(wp);
            if (id == IDOK && code == BN_CLICKED)
            {
                CommitSave(st);
                return 0;
            }
            if (id == IDCANCEL && code == BN_CLICKED)
            {
                DestroyWindow(hwnd);
                return 0;
            }
            if (id == IDC_HOTKEY && code == EN_SETFOCUS)
            {
                return 0;
            }
            break;
        }
        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            RemoveWindowSubclass(st->hotkey, HotkeyEditProc, 1);
            if (st->font) DeleteObject(st->font);
            if (st->fontBold) DeleteObject(st->fontBold);
            if (st->fontSmall) DeleteObject(st->fontSmall);
            if (st->bgBrush) DeleteObject(st->bgBrush);
            st->font = st->fontBold = st->fontSmall = nullptr;
            st->bgBrush = nullptr;
            st->closed = true;
            return 0;
        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

bool ShowSettingsWindow(HINSTANCE hInst, HWND owner, const AppConfig& current, AppConfig& outConfig)
{
    SettingsState st;
    st.orig = current;
    st.result = current;

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = SettingsWndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = L"MyLauncherSettingsWindow";
    wc.hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(IDI_APP));
    RegisterClassExW(&wc);

    int w = MulDiv(440, GetDeviceCaps(GetDC(nullptr), LOGPIXELSX), 96);
    int h = MulDiv(350, GetDeviceCaps(GetDC(nullptr), LOGPIXELSX), 96);
    // Adjust height: client area 350 logical plus caption/frame
    RECT wr = { 0, 0, w, h };
    DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU;
    AdjustWindowRectEx(&wr, style, FALSE, 0);
    int winW = wr.right - wr.left;
    int winH = wr.bottom - wr.top;

    POINT center;
    HMONITOR mon = nullptr;
    if (owner && IsWindow(owner))
    {
        RECT orc;
        GetWindowRect(owner, &orc);
        center.x = (orc.left + orc.right) / 2;
        center.y = (orc.top + orc.bottom) / 2;
        mon = MonitorFromWindow(owner, MONITOR_DEFAULTTONEAREST);
    }
    else
    {
        center.x = GetSystemMetrics(SM_CXSCREEN) / 2;
        center.y = GetSystemMetrics(SM_CYSCREEN) / 2;
        mon = MonitorFromPoint(center, MONITOR_DEFAULTTONEAREST);
    }
    MONITORINFO mi = { sizeof(mi) };
    if (mon && GetMonitorInfoW(mon, &mi))
    {
        center.x = (mi.rcWork.left + mi.rcWork.right) / 2;
        center.y = (mi.rcWork.top + mi.rcWork.bottom) / 2;
    }

    HWND hwnd = CreateWindowExW(0, L"MyLauncherSettingsWindow", L"MyLauncher 设置", style,
                                center.x - winW / 2, center.y - winH / 2, winW, winH,
                                owner, nullptr, hInst, &st);
    if (!hwnd) return false;

    if (owner && IsWindow(owner)) EnableWindow(owner, FALSE);
    ShowWindow(hwnd, SW_SHOW);
    SetForegroundWindow(hwnd);
    if (st.hotkey) SetFocus(st.hotkey);

    MSG msg;
    while (!st.closed)
    {
        BOOL r = GetMessageW(&msg, nullptr, 0, 0);
        if (r <= 0)
        {
            if (r == 0)
            {
                st.quitting = true;
                st.quitCode = msg.wParam;
            }
            break;
        }
        if (!IsDialogMessageW(hwnd, &msg))
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    if (IsWindow(hwnd)) DestroyWindow(hwnd);
    if (owner && IsWindow(owner))
    {
        EnableWindow(owner, TRUE);
        SetForegroundWindow(owner);
    }
    if (st.quitting) PostQuitMessage((int)st.quitCode);
    if (st.saved)
    {
        outConfig = st.result;
        return true;
    }
    return false;
}