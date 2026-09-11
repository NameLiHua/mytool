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

namespace MyLauncher;

public partial class MainWindow : Window
{
    private const int HotkeyId = 0x9001;
    private const int WmHotkey = 0x0312;

    private readonly AppIndex _index = new();
    private DispatcherTimer? _debounce;
    private int _searchGeneration;
    private string? _everythingExePath;

    public MainWindow()
    {
        InitializeComponent();
        _index.Start();
        _index.IndexChanged += () => Dispatcher.Invoke(() => { if (!IsVisible) return; RunSearchNow(); });

        SourceInitialized += (_, _) => { RegisterHotkey(); MarkToolWindow(); PositionNearCursor(); };
        Deactivated += (_, _) => HideNow();
        PreviewKeyDown += OnPreviewKeyDown;
        Closing += (_, e) => { e.Cancel = true; HideNow(); };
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

    // ---------- 查询 ----------

    private void OnQueryChanged(object sender, TextChangedEventArgs e)
    {
        _debounce ??= new DispatcherTimer { Interval = TimeSpan.FromMilliseconds(120) };
        _debounce.Stop();
        _debounce.Tick += (_, _) => { _debounce.Stop(); RunSearchNow(); };
        _debounce.Start();
    }

    private void RunSearchNow()
    {
        int gen = ++_searchGeneration;
        string query = QueryBox.Text.Trim();
        _ = Task.Run(async () =>
        {
            var rows = await BuildRowsAsync(query);
            if (gen != Volatile.Read(ref _searchGeneration)) return; // 已有更新的查询
            await Dispatcher.InvokeAsync(() => ShowRows(rows));
        });
    }

    private async Task<List<ResultRow>> BuildRowsAsync(string query)
    {
        var rows = new List<ResultRow>();

        if (query.Length == 0)
        {
            foreach (var app in _index.Snapshot
                         .OrderByDescending(a => UsageStore.GetCount(a.LaunchPath))
                         .ThenBy(a => a.Name, StringComparer.OrdinalIgnoreCase)
                         .Take(8))
                rows.Add(AppRow(app));
            return rows;
        }

        foreach (var app in _index.Search(query, 6))
            rows.Add(AppRow(app));

        if (EverythingApi.IsRunning)
        {
            var files = await Task.Run(() => EverythingApi.Query(query, 60));
            foreach (var path in files.Take(8))
            {
                rows.Add(new ResultRow
                {
                    Title = Path.GetFileName(path),
                    SubTitle = path,
                    Icon = IconCache.Get(path),
                    Launch = () => OpenPath(path),
                    Locate = () => LocatePath(path),
                });
            }
        }
        else
        {
            rows.Add(new ResultRow
            {
                Title = "Everything 未运行 —— 回车启动 Everything",
                SubTitle = _everythingExePath ?? "(未找到安装路径，请手动启动)",
                Launch = StartEverything,
            });
        }
        return rows;
    }

    private static ResultRow AppRow(AppItem app) => new()
    {
        Title = app.Name,
        SubTitle = app.SubTitle ?? "",
        Icon = app.LaunchPath.StartsWith("shell:", StringComparison.OrdinalIgnoreCase) ? null : IconCache.Get(app.LaunchPath),
        Launch = () => LaunchApp(app),
    };

    private void ShowRows(List<ResultRow> rows)
    {
        Results.ItemsSource = rows;
        Results.Height = rows.Count == 0 ? 0 : Math.Min(rows.Count, 8) * 48 + 6;
        if (rows.Count > 0) Results.SelectedIndex = 0;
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
        TrimMemory();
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
        if (!RegisterHotKey(hwnd, HotkeyId, 0x1 /*MOD_ALT*/, 0x51 /*Q*/))
        {
            MessageBox.Show("注册全局热键 Alt+Q 失败：可能被其他程序占用。", "MyLauncher",
                MessageBoxButton.OK, MessageBoxImage.Warning);
        }
        var source = HwndSource.FromHwnd(hwnd);
        source?.AddHook(WndProc);
    }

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
