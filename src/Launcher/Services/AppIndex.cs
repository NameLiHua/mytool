using System.Diagnostics;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;

namespace MyLauncher.Services;

internal sealed class AppItem
{
    public required string Name;
    public required string LaunchPath;   // ShellExecute 直接使用的路径（.lnk / .exe / shell:appsFolder\AUMID）
    public string? SubTitle;             // 结果第二行
    public string? FullPinyin;
    public string? PinyinInitials;
}

/// <summary>
/// 应用索引：开始菜单(.lnk/.appref-ms) + 注册表 App Paths + UWP(shell:AppsFolder)。
/// 图标由 UI 层按需提取（SHGetFileInfo，可解析 .lnk 目标图标），避免索引期预载全部图标。
/// </summary>
internal sealed class AppIndex : IDisposable
{
    private List<AppItem> _apps = [];
    private readonly object _lock = new();
    private readonly List<FileSystemWatcher> _watchers = [];
    private System.Timers.Timer? _rebuildDebounce;
    private volatile bool _rebuildQueued;

    public event Action? IndexChanged;

    public void Start()
    {
        Task.Run(Rebuild);
        WatchStartMenu(Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.StartMenu), "Programs"));
        WatchStartMenu(Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.CommonStartMenu), "Programs"));
    }

    public List<AppItem> Snapshot { get { lock (_lock) return _apps; } }

    public List<AppItem> Search(string query, int take)
    {
        var snapshot = Snapshot;
        var scored = new List<(AppItem App, int Score)>(snapshot.Count);
        foreach (var app in snapshot)
        {
            int s = Fuzzy.ScoreApp(app.Name, app.FullPinyin, app.PinyinInitials, query);
            if (s > 0) scored.Add((app, s));
        }
        return scored.OrderByDescending(x => x.Score)
                     .ThenBy(x => x.App.Name, StringComparer.OrdinalIgnoreCase)
                     .Take(take)
                     .Select(x => x.App)
                     .ToList();
    }

    public List<AppItem> TopUsed(int take)
    {
        // v1：无使用记录持久化时按名称序给一屏默认结果
        return Snapshot.OrderBy(a => a.Name, StringComparer.OrdinalIgnoreCase).Take(take).ToList();
    }

    private void WatchStartMenu(string dir)
    {
        if (!Directory.Exists(dir)) return;
        var fsw = new FileSystemWatcher(dir) { IncludeSubdirectories = true, EnableRaisingEvents = true };
        fsw.Created += OnFsEvent;
        fsw.Deleted += OnFsEvent;
        fsw.Renamed += OnFsEvent;
        _watchers.Add(fsw);
    }

    private void OnFsEvent(object sender, FileSystemEventArgs e) => QueueRebuild();

    private void QueueRebuild()
    {
        if (_rebuildQueued) return;
        _rebuildQueued = true;
        _rebuildDebounce ??= new System.Timers.Timer(2000) { AutoReset = false };
        _rebuildDebounce.Elapsed += (_, _) => { _rebuildQueued = false; Task.Run(Rebuild); };
        _rebuildDebounce.Start();
    }

    public void Rebuild()
    {
        var apps = new Dictionary<string, AppItem>(StringComparer.OrdinalIgnoreCase);
        foreach (var app in EnumerateStartMenu()) apps.TryAdd(app.Name, app);
        foreach (var app in EnumerateAppPaths()) apps.TryAdd(app.Name, app);
        foreach (var app in EnumerateUwp()) apps.TryAdd(app.Name, app);

        var list = new List<AppItem>(apps.Values);
        lock (_lock) _apps = list;
        IndexChanged?.Invoke();

        // 后台预热全部应用图标：之后应用行的图标永远命中缓存（约 10~20MB 常驻）
        _ = Task.Run(() =>
        {
            foreach (var app in list)
            {
                if (!app.LaunchPath.StartsWith("shell:", StringComparison.OrdinalIgnoreCase))
                    IconCache.Get(app.LaunchPath);
            }
        });
    }

    // ---------- 开始菜单 ----------

    private static IEnumerable<AppItem> EnumerateStartMenu()
    {
        var dirs = new[]
        {
            Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.StartMenu), "Programs"),
            Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.CommonStartMenu), "Programs"),
        };
        foreach (var dir in dirs)
        {
            if (!Directory.Exists(dir)) continue;
            string[] files;
            try
            {
                files = Directory.EnumerateFiles(dir, "*.*", SearchOption.AllDirectories)
                    .Where(f => f.EndsWith(".lnk", StringComparison.OrdinalIgnoreCase)
                             || f.EndsWith(".appref-ms", StringComparison.OrdinalIgnoreCase))
                    .ToArray();
            }
            catch { continue; }

            foreach (var file in files)
            {
                var name = Path.GetFileNameWithoutExtension(file);
                if (string.IsNullOrEmpty(name) || name.StartsWith("Uninstall", StringComparison.OrdinalIgnoreCase))
                    continue;
                yield return BuildApp(name, file, null);
            }
        }
    }

    // ---------- 注册表 App Paths ----------

    private static IEnumerable<AppItem> EnumerateAppPaths()
    {
        var roots = new[]
        {
            @"SOFTWARE\Microsoft\Windows\CurrentVersion\App Paths",
            @"SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\App Paths",
        };
        var seen = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach (var root in roots)
        {
            string[] keys;
            try { keys = Microsoft.Win32.Registry.LocalMachine.OpenSubKey(root)?.GetSubKeyNames() ?? []; }
            catch { continue; }

            foreach (var key in keys)
            {
                string? exePath = null;
                try { exePath = Microsoft.Win32.Registry.LocalMachine.OpenSubKey($@"{root}\{key}")?.GetValue(null) as string; }
                catch { }
                if (string.IsNullOrWhiteSpace(exePath)) continue;
                exePath = Environment.ExpandEnvironmentVariables(exePath.Trim().Trim('"'));
                if (!File.Exists(exePath)) continue;

                var name = Path.GetFileNameWithoutExtension(key);
                try
                {
                    var desc = FileVersionInfo.GetVersionInfo(exePath).FileDescription;
                    if (!string.IsNullOrWhiteSpace(desc)) name = desc.Trim();
                }
                catch { }

                if (!seen.Add(name)) continue;
                yield return BuildApp(name, exePath, Path.GetDirectoryName(exePath));
            }
        }
    }

    // ---------- UWP ----------

    private static IEnumerable<AppItem> EnumerateUwp()
    {
        // shell:AppsFolder 的子项：INFOLDER 显示名 = 应用名；INFOLDER|FORPARSING = AUMID
        // UWP 图标提取复杂，v1 用占位图标。
        const uint SHGDN_INFOLDER = 0x00000000;
        const uint SHGDN_FORPARSING = 0x00008000;
        const uint SHCONTF_FOLDERS = 0x20, SHCONTF_NONFOLDERS = 0x40;

        IShellFolder? desktop = null, apps = null;
        IEnumIDList? enumIds = null;
        IntPtr appsPidl = IntPtr.Zero;
        var buf = new StringBuilder(520);
        var found = new List<(string Aumid, string Display)>();
        try
        {
            SHGetDesktopFolder(out desktop);
            desktop.ParseDisplayName(IntPtr.Zero, IntPtr.Zero, "shell:::{4234d49b-0245-4df3-b780-3893943456e1}",
                out _, out appsPidl, IntPtr.Zero);
            var iidShellFolder = new Guid("000214E6-0000-0000-C000-000000000046");
            desktop.BindToObject(appsPidl, IntPtr.Zero, ref iidShellFolder, out apps);
            if (apps is null) yield break;

            apps.EnumObjects(IntPtr.Zero, SHCONTF_FOLDERS | SHCONTF_NONFOLDERS, out enumIds);
            // 注意：Next 的第二参数是指针数组的首地址；celt 恒为 1，用 out IntPtr 避免 SAFEARRAY 封送（曾致 c0000005 崩溃）
            while (enumIds.Next(1, out var pidl, out _) == 0 && pidl != IntPtr.Zero)
            {
                apps.GetDisplayNameOf(pidl, SHGDN_INFOLDER | SHGDN_FORPARSING, out var strAumid);
                bool okAumid = StrRetToBufW(ref strAumid, pidl, buf, (uint)buf.Capacity) == 0;
                var aumid = buf.ToString();
                buf.Clear();

                apps.GetDisplayNameOf(pidl, SHGDN_INFOLDER, out strAumid);
                bool okDisplay = StrRetToBufW(ref strAumid, pidl, buf, (uint)buf.Capacity) == 0;
                var display = buf.ToString();
                buf.Clear();

                Marshal.FreeCoTaskMem(pidl);

                if (okAumid && okDisplay && aumid.Length > 0 && display.Length > 0)
                    found.Add((aumid, display));
            }
        }
        catch { /* UWP 枚举失败不影响其他来源 */ }
        finally
        {
            if (appsPidl != IntPtr.Zero) Marshal.FreeCoTaskMem(appsPidl);
            if (enumIds is not null) Marshal.ReleaseComObject(enumIds);
            if (apps is not null) Marshal.ReleaseComObject(apps);
            if (desktop is not null) Marshal.ReleaseComObject(desktop);
        }

        foreach (var (aumid, display) in found)
        {
            yield return new AppItem
            {
                Name = display,
                LaunchPath = "shell:appsFolder\\" + aumid,
                SubTitle = "UWP 应用",
            };
        }
    }

    // ---------- 构建条目（含拼音） ----------

    private static AppItem BuildApp(string name, string launchPath, string? subTitle)
    {
        string? full = null, initials = null;
        if (PinyinProvider.Available && name.Any(c => c is >= (char)0x4E00 and <= (char)0x9FFF))
        {
            var syllables = new List<string>();
            foreach (var c in name)
            {
                var py = PinyinProvider.GetPinyin(c);
                if (py is not null) syllables.Add(py);
                else if (!char.IsWhiteSpace(c)) syllables.Add(c.ToString());
            }
            full = string.Concat(syllables);
            initials = string.Concat(syllables.Where(s => s.Length > 0).Select(s => s[0]));
        }
        return new AppItem
        {
            Name = name,
            LaunchPath = launchPath,
            SubTitle = subTitle,
            FullPinyin = full,
            PinyinInitials = initials,
        };
    }

    // ---------- COM 互操作 ----------

    [StructLayout(LayoutKind.Sequential)]
    private struct STRRET
    {
        public uint uType;
        public IntPtr pOleStr;
    }

    [ComImport, Guid("000214E6-0000-0000-C000-000000000046"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    private interface IShellFolder
    {
        void ParseDisplayName(IntPtr hwnd, IntPtr pbc,
            [MarshalAs(UnmanagedType.LPWStr)] string displayName,
            out uint pchEaten, out IntPtr ppidl, IntPtr pdwAttributes);
        void EnumObjects(IntPtr hwnd, uint grfFlags, out IEnumIDList ppenumIDList);
        void BindToObject(IntPtr pidl, IntPtr pbc, ref Guid riid, [MarshalAs(UnmanagedType.Interface)] out IShellFolder ppv);
        void GetDisplayNameOf(IntPtr pidl, uint uFlags, out STRRET pName);
    }

    [ComImport, Guid("000214F2-0000-0000-C000-000000000046"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    private interface IEnumIDList
    {
        // 第二参数原生为 PIDL 数组首地址；celt 恒为 1，用 out IntPtr 避免被 CLR 按 SAFEARRAY 封送
        [PreserveSig] int Next(uint celt, out IntPtr pidl, out uint pceltFetched);
        [PreserveSig] int Skip(uint celt);
        [PreserveSig] int Reset();
        [PreserveSig] int Clone(out IEnumIDList ppenum);
    }

    [DllImport("shell32.dll")]
    private static extern int SHGetDesktopFolder(out IShellFolder ppshf);

    [DllImport("shlwapi.dll", CharSet = CharSet.Unicode)]
    private static extern int StrRetToBufW(ref STRRET pstrret, IntPtr pidl, StringBuilder pszBuf, uint cchBuf);

    public void Dispose()
    {
        foreach (var w in _watchers) w.Dispose();
        _rebuildDebounce?.Dispose();
    }
}
