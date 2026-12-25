#pragma once

#include "common.h"
#include "config.h"
#include "result.h"
#include <memory>

namespace Gdiplus { class Font; }

class SearchEngine;

class MainWindow
{
public:
    static const UINT WM_APP_FILES = WM_APP + 10;
    static const UINT WM_APP_INDEX = WM_APP + 11;
    static const UINT WM_APP_SHOW = WM_APP + 12;
    static const UINT WM_APP_SETTINGS = WM_APP + 13;
    static const UINT WM_APP_TRAY = WM_APP + 14;

    MainWindow();
    ~MainWindow();

    bool Create(HINSTANCE hInst, SearchEngine* engine);
    void ShowLauncher();
    void HideLauncher();
    void ToggleLauncher();
    void ApplyConfig(const AppConfig& cfg);
    void RefreshAfterIndex();

    HWND Hwnd() const { return _hwnd; }
    HINSTANCE Instance() const { return _hInst; }

private:
    struct Row
    {
        ResultItem item;
        bool actionable = true;
    };

    struct FilesMessage
    {
        int gen = 0;
        uint64_t ipcMs = 0;
        size_t rawCount = 0;
        std::vector<ResultItem> files;
    };

    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    static LRESULT CALLBACK EditProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR ref);
    static BOOL CALLBACK EnumMonitorProc(HMONITOR mon, HDC hdc, LPRECT rc, LPARAM lp);

    LRESULT HandleMessage(UINT msg, WPARAM wp, LPARAM lp);
    LRESULT HandleEditMessage(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

    void CreateEditControl();
    void ApplyTheme();
    void UpdateWindowRegion();
    void LayoutWindow();
    void PositionWindow();
    void ResizeToContent();

    void OnQueryChanged();
    void RebuildRows(bool resetSelection);
    void RefreshMemoryForCurrentQuery();
    void StartFilesQuery(const std::wstring& query, int gen);
    void OnFilesMessage(FilesMessage* msg);
    void OnEverythingProbe();
    void LogTiming();

    void MoveSelection(int delta);
    void ActivateSelected(bool locate);
    void EnsureSelectionVisible();
    int HitTestRow(int x, int y) const;
    int VisibleRowCount() const;
    void Paint(HDC hdc, const RECT& rc);

    HWND _hwnd = nullptr;
    HWND _edit = nullptr;
    HINSTANCE _hInst = nullptr;
    SearchEngine* _engine = nullptr;

    AppConfig _config;
    std::vector<ResultItem> _memResults;
    std::vector<ResultItem> _fileResults;
    std::vector<Row> _rows;
    std::wstring _lastQuery;
    int _selected = 0;
    int _scrollTop = 0;
    int _hoverRow = -1;
    int _gen = 0;
    int _filesPendingGen = -1;
    bool _filesPending = false;
    size_t _lastRawCount = 0;
    uint64_t _lastIpcMs = 0;
    uint64_t _queryStartMs = 0;
    double _memMs = 0.0;
    int _loggedGen = -1;
    bool _suppressDeactivateHide = false;
    bool _hiding = false;
    bool _prewarmed = false;

    float _scale = 1.0f;
    float _width = 660.0f;
    float _headerH = 54.0f;
    float _rowH = 52.0f;
    float _footerH = 28.0f;
    float _bottomPad = 6.0f;

    // Theme colors
    COLORREF _bg = RGB(255, 255, 255);
    COLORREF _fg = RGB(17, 24, 39);
    COLORREF _subFg = RGB(107, 114, 128);
    COLORREF _selBg = RGB(242, 244, 248);
    COLORREF _accent = RGB(37, 99, 235);
    COLORREF _pillBg = RGB(238, 242, 247);
    COLORREF _pillFg = RGB(71, 85, 105);
    COLORREF _border = RGB(229, 231, 235);
    COLORREF _dim = RGB(156, 163, 175);
    HBRUSH _editBrush = nullptr;

    std::unique_ptr<Gdiplus::Font> _titleFont;
    std::unique_ptr<Gdiplus::Font> _subFont;
    std::unique_ptr<Gdiplus::Font> _pillFont;
    std::unique_ptr<Gdiplus::Font> _footerFont;
    std::unique_ptr<Gdiplus::Font> _iconFont;

    HFONT _editFont = nullptr;
    int _dpi = 96;
};