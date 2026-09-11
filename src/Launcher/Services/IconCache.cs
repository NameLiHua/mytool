using System.Collections.Concurrent;
using System.IO;
using System.Runtime.InteropServices;
using System.Windows;
using System.Windows.Interop;
using System.Windows.Media;
using System.Windows.Media.Imaging;

namespace MyLauncher.Services;

/// <summary>
/// 图标懒加载缓存：SHGetFileInfo（能解析 .lnk 的目标图标），LRU 上限 200。
/// 这是控制内存的关键——绝不预载全量图标。
/// </summary>
internal static class IconCache
{
    private const int Capacity = 200;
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

    public static ImageSource? Get(string path)
    {
        if (Cache.Count > Capacity) Cache.Clear(); // 粗粒度 LRU：清空后按需重建，可见行数有限，代价可忽略
        return Cache.GetOrAdd(path, static p =>
        {
            try
            {
                var sfi = new SHFILEINFOW();
                if (SHGetFileInfo(p, 0, ref sfi, (uint)Marshal.SizeOf<SHFILEINFOW>(), SHGFI_ICON | SHGFI_LARGEICON) == IntPtr.Zero || sfi.hIcon == IntPtr.Zero)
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
        });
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
