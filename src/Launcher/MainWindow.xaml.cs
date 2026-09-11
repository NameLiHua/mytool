using System.Diagnostics;
using System.IO;
using System.Runtime.InteropServices;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Interop;
using System.Windows.Media;
using System.Windows.Threading;
using MyLauncher.Services;
using KeyEventArgs = System.Windows.Input.KeyEventArgs;
using MessageBox = System.Windows.MessageBox;

namespace MyLauncher;

public partial class MainWindow : Window
{
    private const int HotkeyId = 0x9001;
    private const int WmHotkey = 0x0312;
    private const int RowHeightPx = 48;

    private readonly AppIndex _index = new();
    private readonly DispatcherTimer _debounce;
    private readonly DispatcherTimer _idleTrim;     // 隐藏持续 10 分钟才回收（日常保持暖态）
    private readonly DispatcherTimer _everythingProbe; // Everything 恢复运行的探测
    private List<ResultRow> _currentRows = new();
    private int _searchGeneration;
    private bool _everythingHintShown;
    private string? _everythingExePath;

    // 配置驱动
    private int _maxRows;
    private uint _hotkeyMods;
    private uint _hotkeyVk;
    private string _hotkeyText = "";
    private bool _hotkeyRegistered;
    private bool _allowClose;

    public event Action? HotkeyChanged;

    public MainWindow()
    {
        var cfg = AppConfig.Load();
        _maxRows = cfg.MaxRows;
        (_hotkeyMods, _hotkeyVk) = AppConfig.ParseHotkey(cfg.Hotkey) ?? (0x1, 0x51);
        _hotkeyText = cfg.Hotkey;

        InitializeComponent();
        _index.Start();
        _index.IndexChanged += () => Dispatcher.Invoke(() => { if (!IsVisible) return; RunSearchNow(); });

        _debounce = new DispatcherTimer { Interval = TimeSpan.FromMilliseconds(60) };
        _debounce.Tick += (_, _) => { _debounce.Stop(); RunSearchNow(); };

        _idleTrim = new DispatcherTimer { Interval = TimeSpan.FromMinutes(10) };
        _idleTrim.Tick += (_, _) => { _idleTrim.Stop(); TrimMemory(); };

        _everythingProbe = new DispatcherTimer { Interval = TimeSpan.FromSeconds(2) };
        _everythingProbe.Tick += (_, _) =>
        {
            if (EverythingApi.IsRunning && _everythingHintShown)
            {
                _everythingProbe.Stop();
                _everythingHintShown = false;
                RunSearchNow(); // Everything 恢复了，重刷掉提示行
            }
        };

        SourceInitialized += (_, _) => { RegisterHotkey(); MarkToolWindow(); PositionNearCursor(); };
        Deactivated += (_, _) => HideNow();
        PreviewKeyDown += OnPreviewKeyDown;
        Closing += (_, e) =>
        {
            if (_allowClose) return;
            e.Cancel = true;
            HideNow();
        };
        _everythingExePath = FindEverythingExe();
    }

    // ---------- 搜索结果模型 ----------

    private sealed class ResultRow
    {
        // WPF 绑定只认属性，不认字段
        public string Title { get; set; } = "";
        public string SubTitle { get; set; } = "";
        public ImageSource? Icon { get; set; }
        public Action? Launch { get; set; }
        public Action? Locate { get; set; }

        public string Initial => string.IsNullOrEmpty(Title) ? "?" : Title[..1];
        public Visibility IconNullVisibility => Icon is null ? Visibility.Visible : Visibility.Collapsed;
        public Visibility SubTitleVisibility => string.IsNullOrEmpty(SubTitle) ? Visibility.Collapsed : Visibility.Visible;
    }

    // ---------- 查询（两阶段：应用行立即上屏，文件行后台追加） ----------

    private void OnQueryChanged(object sender, TextChangedEventArgs e)
    {
        _debounce.Stop();
        _debounce.Start();
    }

    private void RunSearchNow()
    {
        int gen = ++_searchGeneration;
        string query = QueryBox.Text.Trim();

        // 阶段一：应用行（内存打分 + 预热图标，<10ms）立即上屏
        var appRows = BuildAppRows(query);
        if (gen == Volatile.Read(ref _searchGeneration))
            ShowRows(appRows);

        if (query.Length == 0) return;

        // 阶段二：Everything 文件行，后台查完流式追加
        if (EverythingApi.IsRunning)
        {
            _ = Task.Run(() =>
            {
                var sw = Stopwatch.StartNew();
                var files = EverythingApi.Query(query, 60);
                sw.Stop();
                TimingLog.Write($"{DateTime.Now:HH:mm:ss.fff} q=\"{query}\" apps={appRows.Count} files={files.Count} ipcMs={sw.ElapsedMilliseconds}");

                var fileRows = files.Take(_maxRows).Select(FileRow).ToList();
                if (gen != Volatile.Read(ref _searchGeneration)) return;
                _ = Dispatcher.InvokeAsync(() => AppendRows(fileRows));
            });
        }
        else
        {
            _everythingHintShown = true;
            _everythingProbe.Start();
            var hint = EverythingHintRow();
            if (gen != Volatile.Read(ref _searchGeneration)) return;
            _ = Dispatcher.InvokeAsync(() => AppendRows([hint]));
        }
    }

    private List<ResultRow> BuildAppRows(string query)
    {
        if (query.Length == 0)
        {
            return _index.Snapshot
                .OrderByDescending(a => UsageStore.GetCount(a.LaunchPath))
                .ThenBy(a => a.Name, StringComparer.OrdinalIgnoreCase)
                .Take(_maxRows)
                .Select(AppRow)
                .ToList();
        }
        return _index.Search(query, 6).Select(AppRow).ToList();
    }

    private static ResultRow AppRow(AppItem app) => new()
    {
        Title = app.Name,
        SubTitle = app.SubTitle ?? "",
        Icon = app.LaunchPath.StartsWith("shell:", StringComparison.OrdinalIgnoreCase) ? null : IconCache.Get(app.LaunchPath),
        Launch = () => LaunchApp(app),
    };

    private static ResultRow FileRow(string path) => new()
    {
        Title = Path.GetFileName(path),
        SubTitle = path,
        Icon = IconCache.GetForFile(path),
        Launch = () => OpenPath(path),
        Locate = () => LocatePath(path),
    };

    private ResultRow EverythingHintRow() => new()
    {
        Title = "Everything 未运行 —— 回车启动 Everything",
        SubTitle = _everythingExePath ?? "(未找到安装路径，请手动启动)",
        Launch = StartEverything,
    };

    private void ShowRows(List<ResultRow> rows)
    {
        _currentRows = rows;
        Results.ItemsSource = rows;
        UpdateListHeight(rows.Count);
        if (rows.Count > 0) Results.SelectedIndex = 0;
    }

    private void AppendRows(List<ResultRow> extra)
    {
        if (extra.Count == 0) return;
        int keep = Results.SelectedIndex;
        _currentRows.AddRange(extra);
        Results.ItemsSource = _currentRows.ToList(); // 新实例促使 ListBox 重建容器
        UpdateListHeight(_currentRows.Count);
        Results.SelectedIndex = keep >= 0 && keep < _currentRows.Count ? keep : 0;
    }

    private void UpdateListHeight(int count)
    {
        Results.Height = count == 0 ? 0 : Math.Min(count, _maxRows) * RowHeightPx + 6;
    }

    private void StartEverything()
    {
        if (_everythingExePath is null) return;
        try { Process.Start(new ProcessStartInfo(_everythingExePath) { UseShellExecute = true }); } catch { }
        HideNow();
    }

    private static void OpenPath(string path)
    {
        try { Process.Start(new ProcessStartInfo(path) { UseShellExecute = true }); } catch { }
    }

    private static void LocatePath(string path)
    {
        try { Process.Start(new ProcessStartInfo("explorer.exe", $"/select,\"{path}\"")); } catch { }
    }

    private static void LaunchApp(AppItem app)
    {
        try
        {
            if (app.LaunchPath.StartsWith("shell:", StringComparison.OrdinalIgnoreCase))
            {
                Process.Start(new ProcessStartInfo(app.LaunchPath) { UseShellExecute = true });
            }
            else
            {
                var psi = new ProcessStartInfo(app.LaunchPath) { UseShellExecute = true };
                var dir = app.SubTitle;
                if (dir is not null && Directory.Exists(dir)) psi.WorkingDirectory = dir;
                Process.Start(psi);
            }
            UsageStore.Bump(app.LaunchPath);
        }
        catch { }
    }

    private static string? FindEverythingExe()
    {
        var candidates = new[]
        {
            Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFilesX86), "Everything", "Everything.exe"),
            Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles), "Everything", "Everything.exe"),
        };
        foreach (var c in candidates)
            if (File.Exists(c)) return c;

        foreach (var root in new[] { @"SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\Everything_Is1", @"SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\Everything_Is1" })
        {
            try
            {
                var loc = (string?)Microsoft.Win32.Registry.LocalMachine.OpenSubKey(root)?.GetValue("InstallLocation");
                if (!string.IsNullOrWhiteSpace(loc))
                {
                    var exe = Path.Combine(loc.Trim('"', '\\'), "Everything.exe");
                    if (File.Exists(exe)) return exe;
                }
            }
            catch { }
        }
        return null;
    }

    // ---------- 键盘 ----------

    private void OnPreviewKeyDown(object sender, KeyEventArgs e)
    {
        if (e.Key == Key.Enter && Keyboard.Modifiers == ModifierKeys.Control && Results.SelectedItem is ResultRow ctrlRow)
        {
            ctrlRow.Locate?.Invoke();
            HideNow();
            e.Handled = true;
            return;
        }

        switch (e.Key)
        {
            case Key.Down:
                MoveSelection(+1); e.Handled = true; break;
            case Key.Up:
                MoveSelection(-1); e.Handled = true; break;
            case Key.Enter:
                if (Results.SelectedItem is ResultRow row)
                {
                    row.Launch?.Invoke();
                    HideNow();
                }
                e.Handled = true; break;
            case Key.Escape:
                HideNow(); e.Handled = true; break;
        }
    }

    private void MoveSelection(int delta)
    {
        if (Results.Items.Count == 0) return;
        int next = Math.Clamp(Results.SelectedIndex + delta, 0, Results.Items.Count - 1);
        Results.SelectedIndex = next;
        Results.ScrollIntoView(Results.SelectedItem);
    }

    private void OnResultClicked(object sender, MouseButtonEventArgs e)
    {
        if (Results.SelectedItem is ResultRow row)
        {
            row.Launch?.Invoke();
            HideNow();
        }
    }

    // ---------- 显示 / 隐藏 ----------

    public void ToggleShow()
    {
        if (IsVisible) HideNow();
        else ShowUp();
    }

    private void ShowUp()
    {
        _idleTrim.Stop();           // 使用期间保持暖态
        PositionNearCursor();
        Show();
        Activate();
        QueryBox.Focus();
        QueryBox.SelectAll();
    }

    private void HideNow()
    {
        if (!IsVisible) return;
        Hide();
        _debounce.Stop();
        _idleTrim.Stop();
        _idleTrim.Start();          // 隐藏持续 10 分钟才回收工作集；日常使用永远暖态
    }

    private static void TrimMemory()
    {
        GC.Collect(2, GCCollectionMode.Aggressive, true, true);
        GC.WaitForPendingFinalizers();
        GC.Collect(2, GCCollectionMode.Aggressive, true, true);
        SetProcessWorkingSetSize(GetCurrentProcess(), new IntPtr(-1), new IntPtr(-1));
    }

    private void PositionNearCursor()
    {
        GetCursorPos(out var pt);
        var monitor = MonitorFromPoint(new(pt.X, pt.Y), MONITOR_DEFAULTTONEAREST);
        var info = new MONITORINFO { cbSize = (uint)Marshal.SizeOf<MONITORINFO>() };
        GetMonitorInfo(monitor, ref info);
        double width = ActualWidth > 0 ? ActualWidth : Width;
        Left = info.rcWork.Left + (info.rcWork.Right - info.rcWork.Left - width) / 2;
        Top = info.rcWork.Top + Math.Max(80, (info.rcWork.Bottom - info.rcWork.Top) * 0.18);
    }

    // ---------- 热键 / 原生 ----------

    private void RegisterHotkey()
    {
        var hwnd = new WindowInteropHelper(this).Handle;
        _hotkeyRegistered = RegisterHotKey(hwnd, HotkeyId, _hotkeyMods, _hotkeyVk);
        if (!_hotkeyRegistered)
        {
            MessageBox.Show($"注册全局热键 {_hotkeyText} 失败：可能被其他程序占用。可在托盘菜单 → 设置 中更换。", "MyLauncher",
                MessageBoxButton.OK, MessageBoxImage.Warning);
        }
        var source = HwndSource.FromHwnd(hwnd);
        source?.AddHook(WndProc);
    }

    /// <summary>
    /// 设置页调用：替换全局热键。失败（被占用）时自动回滚旧热键并返回 false。
    /// </summary>
    public bool TrySetHotkey(string text)
    {
        if (AppConfig.ParseHotkey(text) is not { } parsed) return false;
        var hwnd = new WindowInteropHelper(this).Handle;
        UnregisterHotKey(hwnd, HotkeyId);
        _hotkeyRegistered = RegisterHotKey(hwnd, HotkeyId, parsed.Mods, parsed.Vk);
        if (_hotkeyRegistered)
        {
            (_hotkeyMods, _hotkeyVk, _hotkeyText) = (parsed.Mods, parsed.Vk, text);
            HotkeyChanged?.Invoke();
            return true;
        }
        // 回滚旧热键
        RegisterHotKey(hwnd, HotkeyId, _hotkeyMods, _hotkeyVk);
        return false;
    }

    public string HotkeyText => _hotkeyText;

    public void SetMaxRows(int rows)
    {
        _maxRows = Math.Clamp(rows, 4, 12);
        if (IsVisible) RunSearchNow();
    }

    /// <summary>托盘"退出"调用：允许窗口真正关闭后由 Application.Shutdown 结束。</summary>
    internal void PrepareExit() => _allowClose = true;

    private IntPtr WndProc(IntPtr hwnd, int msg, IntPtr wParam, IntPtr lParam, ref bool handled)
    {
        if (msg == WmHotkey && wParam.ToInt32() == HotkeyId)
        {
            ToggleShow();
            handled = true;
        }
        return IntPtr.Zero;
    }

    private void MarkToolWindow()
    {
        var hwnd = new WindowInteropHelper(this).Handle;
        const int GWL_EXSTYLE = -20;
        const int WS_EX_TOOLWINDOW = 0x80;
        SetWindowLong(hwnd, GWL_EXSTYLE, GetWindowLong(hwnd, GWL_EXSTYLE) | WS_EX_TOOLWINDOW);
    }

    [DllImport("kernel32.dll")] private static extern IntPtr GetCurrentProcess();
    [DllImport("kernel32.dll")] private static extern bool SetProcessWorkingSetSize(IntPtr hProcess, IntPtr min, IntPtr max);
    [DllImport("user32.dll")] private static extern bool RegisterHotKey(IntPtr hwnd, int id, uint modifiers, uint vk);
    [DllImport("user32.dll")] private static extern bool UnregisterHotKey(IntPtr hwnd, int id);
    [DllImport("user32.dll")] private static extern bool GetCursorPos(out POINT p);
    [DllImport("user32.dll")] private static extern IntPtr MonitorFromPoint(POINT pt, uint flags);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] private static extern bool GetMonitorInfo(IntPtr hMonitor, ref MONITORINFO info);
    [DllImport("user32.dll")] private static extern int GetWindowLong(IntPtr hwnd, int index);
    [DllImport("user32.dll")] private static extern int SetWindowLong(IntPtr hwnd, int index, int value);

    [StructLayout(LayoutKind.Sequential)]
    private struct POINT
    {
        public int X;
        public int Y;
        public POINT(int x, int y) { X = x; Y = y; }
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct RECT { public int Left, Top, Right, Bottom; }

    [StructLayout(LayoutKind.Sequential)]
    private struct MONITORINFO
    {
        public uint cbSize;
        public RECT rcMonitor;
        public RECT rcWork;
        public uint dwFlags;
    }

    private const uint MONITOR_DEFAULTTONEAREST = 2;
}
