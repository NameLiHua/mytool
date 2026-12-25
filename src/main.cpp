#include "common.h"
#include "config.h"
#include "everything.h"
#include "search_engine.h"
#include "main_window.h"
#include "settings_window.h"
#include "selftest.h"
#include "resource.h"

#include <algorithm>
#include <thread>
#include <memory>
#include <shellapi.h>

using std::min;
using std::max;

#include <gdiplus.h>

using namespace Gdiplus;

static const int HOTKEY_ID = 0x9001;

namespace
{
    HINSTANCE g_hInst = nullptr;
    HWND g_trayHwnd = nullptr;
    MainWindow* g_main = nullptr;
    SearchEngine* g_engine = nullptr;
    AppConfig g_cfg;
    NOTIFYICONDATAW g_nid = {};
    bool g_hotkeyRegistered = false;
    uint32_t g_hkMods = 0;
    uint32_t g_hkVk = 0;
    bool g_settingsOpen = false;
    HANDLE g_showEvent = nullptr;
    HANDLE g_settingsEvent = nullptr;

    bool TryRegisterHotkey(const AppConfig& cfg, ParsedHotkey& outHk)
    {
        ParsedHotkey hk;
        if (!ParseHotkeyText(cfg.hotkey, hk)) return false;
        if (g_hotkeyRegistered && g_trayHwnd)
        {
            UnregisterHotKey(g_trayHwnd, HOTKEY_ID);
            g_hotkeyRegistered = false;
        }
        if (g_trayHwnd && RegisterHotKey(g_trayHwnd, HOTKEY_ID, hk.mods | MOD_NOREPEAT, hk.vk))
        {
            g_hotkeyRegistered = true;
            g_hkMods = hk.mods;
            g_hkVk = hk.vk;
            outHk = hk;
            return true;
        }
        return false;
    }

    void UpdateTrayTip()
    {
        if (!g_nid.uFlags) return;
        std::wstring tip = L"MyLauncher";
        if (g_hotkeyRegistered)
            tip += L" — " + HotkeyToText(g_hkMods, g_hkVk) + L" 唤起";
        wcsncpy_s(g_nid.szTip, tip.c_str(), _TRUNCATE);
        g_nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
        Shell_NotifyIconW(NIM_MODIFY, &g_nid);
    }

    void OpenSettings()
    {
        if (g_settingsOpen) return;
        g_settingsOpen = true;
        AppConfig current = AppConfig::Load();
        current.autostart = AppConfig::GetAutostart();
        AppConfig out;
        bool saved = ShowSettingsWindow(g_hInst, g_trayHwnd, current, out);
        g_settingsOpen = false;
        if (!saved) return;

        if (!EqualsI(out.hotkey, g_cfg.hotkey))
        {
            ParsedHotkey hk;
            AppConfig oldCfg = g_cfg;
            if (!TryRegisterHotkey(out, hk))
            {
                AppConfig restore = oldCfg;
                ParsedHotkey dummy;
                TryRegisterHotkey(restore, dummy);
                out.hotkey = oldCfg.hotkey;
                MessageBoxW(g_trayHwnd, L"该快捷键已被其他程序占用，已保留原快捷键。", L"MyLauncher",
                            MB_OK | MB_ICONWARNING);
            }
        }
        g_cfg = out;
        g_cfg.Save();
        AppConfig::SetAutostart(g_cfg.autostart);
        if (g_main) g_main->ApplyConfig(g_cfg);
        UpdateTrayTip();
    }

    void ShowTrayMenu(HWND hwnd)
    {
        HMENU menu = CreatePopupMenu();
        if (!menu) return;
        AppendMenuW(menu, MF_STRING, 1, L"唤起 MyLauncher");
        AppendMenuW(menu, MF_STRING, 2, L"设置…");
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        bool autostart = AppConfig::GetAutostart();
        AppendMenuW(menu, MF_STRING | (autostart ? MF_CHECKED : 0), 3, L"开机自启");
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(menu, MF_STRING, 4, L"退出");

        POINT pt;
        GetCursorPos(&pt);
        SetForegroundWindow(hwnd);
        int cmd = (int)TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_RETURNCMD | TPM_NONOTIFY,
                                      pt.x, pt.y, 0, hwnd, nullptr);
        PostMessageW(hwnd, WM_NULL, 0, 0);
        DestroyMenu(menu);

        switch (cmd)
        {
            case 1:
                if (g_main) g_main->ShowLauncher();
                break;
            case 2:
                OpenSettings();
                break;
            case 3:
            {
                bool next = !AppConfig::GetAutostart();
                AppConfig::SetAutostart(next);
                g_cfg.autostart = next;
                g_cfg.Save();
                break;
            }
            case 4:
                if (g_nid.uFlags) { Shell_NotifyIconW(NIM_DELETE, &g_nid); g_nid.uFlags = 0; }
                PostQuitMessage(0);
                break;
            default:
                break;
        }
    }

    LRESULT CALLBACK TrayWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
    {
        switch (msg)
        {
            case MainWindow::WM_APP_TRAY:
            {
                UINT ev = LOWORD(lp);
                if (ev == WM_RBUTTONUP || ev == WM_CONTEXTMENU)
                {
                    ShowTrayMenu(hwnd);
                }
                else if (ev == WM_LBUTTONDBLCLK)
                {
                    if (g_main) g_main->ToggleLauncher();
                }
                return 0;
            }
            case WM_HOTKEY:
                if ((int)wp == HOTKEY_ID && g_main) g_main->ToggleLauncher();
                return 0;
            case MainWindow::WM_APP_SHOW:
                if (g_main) g_main->ShowLauncher();
                return 0;
            case MainWindow::WM_APP_SETTINGS:
                OpenSettings();
                return 0;
            case WM_ENDSESSION:
                if (g_nid.uFlags) { Shell_NotifyIconW(NIM_DELETE, &g_nid); g_nid.uFlags = 0; }
                return 0;
            default:
                break;
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    }

    HWND CreateTrayWindow(HINSTANCE hInst)
    {
        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = TrayWndProc;
        wc.hInstance = hInst;
        wc.lpszClassName = L"MyLauncherTrayWindow";
        RegisterClassExW(&wc);
        return CreateWindowExW(0, L"MyLauncherTrayWindow", L"MyLauncher", WS_OVERLAPPED,
                               0, 0, 0, 0, nullptr, nullptr, hInst, nullptr);
    }
}

int RunSelfTest(const std::wstring& outPath);

int APIENTRY wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR, int)
{
    g_hInst = hInst;

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    bool isSettings = false;
    bool isAutostart = false;
    bool isSelftest = false;
    bool isSilent = false;
    std::wstring selftestOut = ConfigDir() + L"\\selftest.txt";
    for (int i = 1; i < argc; i++)
    {
        std::wstring a = argv[i];
        if (EqualsI(a, L"settings") || EqualsI(a, L"--settings")) isSettings = true;
        else if (EqualsI(a, L"--autostart")) isAutostart = true;
        else if (EqualsI(a, L"--selftest")) isSelftest = true;
        else if (EqualsI(a, L"--silent")) isSilent = true;
        else if (EqualsI(a, L"--out") && i + 1 < argc) selftestOut = argv[++i];
    }
    if (argv) LocalFree(argv);

    if (isSelftest)
    {
        int rc = RunSelfTest(selftestOut);
        return rc;
    }

    GdiplusStartupInput gdipInput;
    ULONG_PTR gdipToken = 0;
    GdiplusStartup(&gdipToken, &gdipInput, nullptr);

    EverythingApi::Init();

    HANDLE mutex = CreateMutexW(nullptr, FALSE, L"Local\\MyLauncher_SingleInstance");
    if (mutex && GetLastError() == ERROR_ALREADY_EXISTS)
    {
        const wchar_t* evName = isSettings ? L"Local\\MyLauncher_SettingsEvent" : L"Local\\MyLauncher_ShowEvent";
        HANDLE ev = OpenEventW(EVENT_MODIFY_STATE, FALSE, evName);
        if (ev) { SetEvent(ev); CloseHandle(ev); }
        CloseHandle(mutex);
        GdiplusShutdown(gdipToken);
        return 0;
    }

    g_showEvent = CreateEventW(nullptr, FALSE, FALSE, L"Local\\MyLauncher_ShowEvent");
    g_settingsEvent = CreateEventW(nullptr, FALSE, FALSE, L"Local\\MyLauncher_SettingsEvent");

    g_cfg = AppConfig::Load();
    g_cfg.autostart = AppConfig::GetAutostart();
    if (g_cfg.theme.empty() || (!EqualsI(g_cfg.theme, L"light") && !EqualsI(g_cfg.theme, L"dark")))
        g_cfg.theme = L"light";

    g_trayHwnd = CreateTrayWindow(hInst);
    if (!g_trayHwnd)
    {
        GdiplusShutdown(gdipToken);
        return 1;
    }

    SearchEngine engine;
    MainWindow mainWin;
    g_main = &mainWin;
    g_engine = &engine;
    if (!mainWin.Create(hInst, &engine))
    {
        GdiplusShutdown(gdipToken);
        return 1;
    }
    mainWin.ApplyConfig(g_cfg);
    engine.Init(mainWin.Hwnd(), MainWindow::WM_APP_INDEX);

    ParsedHotkey hk;
    if (!TryRegisterHotkey(g_cfg, hk))
    {
        AppConfig fallback = g_cfg;
        fallback.hotkey = L"Alt+Space";
        ParsedHotkey dummy;
        if (TryRegisterHotkey(fallback, dummy))
        {
            g_cfg.hotkey = fallback.hotkey;
        }
    }

    g_nid.cbSize = sizeof(g_nid);
    g_nid.hWnd = g_trayHwnd;
    g_nid.uID = 1;
    g_nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    g_nid.uCallbackMessage = MainWindow::WM_APP_TRAY;
    g_nid.hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(IDI_APP));
    if (!g_nid.hIcon) g_nid.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wcsncpy_s(g_nid.szTip, L"MyLauncher", _TRUNCATE);
    Shell_NotifyIconW(NIM_ADD, &g_nid);
    UpdateTrayTip();

    if (g_showEvent && g_settingsEvent)
    {
        std::thread([]()
        {
            HWND tray = g_trayHwnd;
            HANDLE hs[2] = { g_showEvent, g_settingsEvent };
            for (;;)
            {
                DWORD r = WaitForMultipleObjects(2, hs, FALSE, INFINITE);
                if (r == WAIT_OBJECT_0) PostMessageW(tray, MainWindow::WM_APP_SHOW, 0, 0);
                else if (r == WAIT_OBJECT_0 + 1) PostMessageW(tray, MainWindow::WM_APP_SETTINGS, 0, 0);
                else break;
            }
        }).detach();
    }

    if (isSettings)
        PostMessageW(g_trayHwnd, MainWindow::WM_APP_SETTINGS, 0, 0);
    else if (!isAutostart && !isSilent)
        PostMessageW(g_trayHwnd, MainWindow::WM_APP_SHOW, 0, 0);

    MSG msg;
    BOOL gm;
    while ((gm = GetMessageW(&msg, nullptr, 0, 0)) > 0)
    {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (g_nid.uFlags)
    {
        Shell_NotifyIconW(NIM_DELETE, &g_nid);
        g_nid.uFlags = 0;
    }
    if (g_hotkeyRegistered && g_trayHwnd)
    {
        UnregisterHotKey(g_trayHwnd, HOTKEY_ID);
        g_hotkeyRegistered = false;
    }
    engine.Stop();
    if (mutex) CloseHandle(mutex);
    GdiplusShutdown(gdipToken);
    return (int)msg.wParam;
}