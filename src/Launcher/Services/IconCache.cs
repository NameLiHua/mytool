using System.Collections.Concurrent;
using System.IO;
using System.Runtime.InteropServices;
using System.Windows;
using System.Windows.Interop;
using System.Windows.Media;
using System.Windows.Media.Imaging;

namespace MyLauncher.Services;

/// <summary>
/// 图标缓存：
/// - 应用/目录按完整路径缓存；普通文件按扩展名缓存（同类文件共享图标，命中率高）
/// - 容量 2000：全量应用图标常驻（约 10~20MB），搜索时零提取延迟
/// </summary>
internal static class IconCache
{
    private const int Capacity = 2000;
    private static readonly ConcurrentDictionary<string, ImageSource?> Cache = new(StringComparer.OrdinalIgnoreCase);

    private const uint SHGFI_ICON = 0x100;
    private const uint SHGFI_LARGEICON = 0x0;

    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    private struct SHFILEINFOW
    {
        public IntPtr hIcon;
        public int iIcon;
        public uint dwAttributes;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 260)]
        public string szDisplayName;
    }

    [DllImport("shell32.dll", CharSet = CharSet.Unicode)]
    private static extern IntPtr SHGetFileInfo(string pszPath, uint dwFileAttributes, ref SHFILEINFOW psfi, uint cbFileInfo, uint uFlags);

    [DllImport("user32.dll")]
    private static extern bool DestroyIcon(IntPtr hIcon);

    /// <summary>应用/目录图标：按完整路径提取与缓存。</summary>
    public static ImageSource? Get(string path)
    {
        if (Cache.Count > Capacity) Cache.Clear();
        return Cache.GetOrAdd(path, static p => Extract(p));
    }

    /// <summary>普通文件图标：按扩展名缓存——同扩展名只提取一次。</summary>
    public static ImageSource? GetForFile(string path)
    {
        var ext = Path.GetExtension(path);
        if (string.IsNullOrEmpty(ext)) return Get(path); // 无扩展名（多为目录）退回路径键
        if (Cache.Count > Capacity) Cache.Clear();
        var key = "#ext:" + ext.ToLowerInvariant();
        return Cache.GetOrAdd(key, _ => Extract(path));
    }

    private static ImageSource? Extract(string path)
    {
        try
        {
            var sfi = new SHFILEINFOW();
            if (SHGetFileInfo(path, 0, ref sfi, (uint)Marshal.SizeOf<SHFILEINFOW>(), SHGFI_ICON | SHGFI_LARGEICON) == IntPtr.Zero || sfi.hIcon == IntPtr.Zero)
                return null;
            var source = Imaging.CreateBitmapSourceFromHIcon(
                sfi.hIcon, Int32Rect.Empty, BitmapSizeOptions.FromEmptyOptions());
            source.Freeze();
            DestroyIcon(sfi.hIcon);
            return source;
        }
        catch
        {
            return null;
        }
    }
}

/// <summary>启动频次记录：%LOCALAPPDATA%\MyLauncher\usage.json，空查询时按常用排序。</summary>
internal static class UsageStore
{
    private static readonly string FilePath =
        Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "MyLauncher", "usage.json");
    private static readonly ConcurrentDictionary<string, int> Counts = Load();

    private static ConcurrentDictionary<string, int> Load()
    {
        try
        {
            if (File.Exists(FilePath))
                return System.Text.Json.JsonSerializer.Deserialize<ConcurrentDictionary<string, int>>(File.ReadAllText(FilePath))
                       ?? new();
        }
        catch { }
        return new();
    }

    public static int GetCount(string key) => Counts.TryGetValue(key, out var c) ? c : 0;

    public static void Bump(string key)
    {
        Counts.AddOrUpdate(key, 1, (_, c) => c + 1);
        try
        {
            Directory.CreateDirectory(Path.GetDirectoryName(FilePath)!);
            File.WriteAllText(FilePath, System.Text.Json.JsonSerializer.Serialize(Counts));
        }
        catch { }
    }
}

/// <summary>轻量耗时日志：%LOCALAPPDATA%\MyLauncher\timing.log，用于搜索延迟观测。</summary>
internal static class TimingLog
{
    private static readonly object Lock = new();
    private static string FilePath =>
        Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "MyLauncher", "timing.log");

    public static void Write(string line)
    {
        try
        {
            lock (Lock)
            {
                Directory.CreateDirectory(Path.GetDirectoryName(FilePath)!);
                File.AppendAllText(FilePath, line + Environment.NewLine);
            }
        }
        catch { }
    }
}
