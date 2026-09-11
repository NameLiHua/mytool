using System.Runtime.InteropServices;
using System.Text;

namespace MyLauncher.Services;

/// <summary>
/// voidtools Everything SDK 的 P/Invoke 封装。
/// 通过 IPC 与本机运行中的 Everything 客户端通信（Everything.exe 必须常驻，Lite 版无 IPC）。
/// </summary>
internal static class EverythingApi
{
    private const string DllName = "Everything.dll";
    private const string EverythingWindowClass = "EVERYTHING_TASKBAR_NOTIFICATION";
    private const uint ErrorIpcUnavailable = 2;

    private static readonly object QueryLock = new();

    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    private static extern IntPtr FindWindow(string lpClassName, string? lpWindowName);

    [DllImport(DllName, CharSet = CharSet.Unicode)]
    private static extern void Everything_SetSearchW(string lpSearchString);

    [DllImport(DllName)]
    private static extern void Everything_SetMax(uint dwMax);

    [DllImport(DllName)]
    private static extern void Everything_SetRequestFlags(uint dwRequestFlags);

    [DllImport(DllName)]
    private static extern bool Everything_QueryW(bool bWait);

    [DllImport(DllName)]
    private static extern uint Everything_GetNumResults();

    [DllImport(DllName)]
    private static extern uint Everything_GetLastError();

    [DllImport(DllName, CharSet = CharSet.Unicode)]
    private static extern void Everything_GetResultFullPathNameW(uint nIndex, StringBuilder lpString, uint nMaxCount);

    [DllImport(DllName)]
    private static extern void Everything_Reset();

    /// <summary>Everything 客户端是否在运行（IPC 窗口是否存在）。</summary>
    public static bool IsRunning =>
        FindWindow(EverythingWindowClass, null) != IntPtr.Zero;

    /// <summary>
    /// 按文件名查询，返回完整路径列表。文件名匹配（不含路径），与主流启动器一致。
    /// 返回空列表且 <see cref="IsRunning"/> 为 false 表示 Everything 未启动。
    /// </summary>
    public static List<string> Query(string searchText, uint maxResults = 100)
    {
        var results = new List<string>();
        if (string.IsNullOrWhiteSpace(searchText))
            return results;

        try
        {
            lock (QueryLock)
            {
                Everything_Reset();
                // EVERYTHING_REQUEST_PATH | EVERYTHING_REQUEST_FILE_NAME
                Everything_SetRequestFlags(0x00000001 | 0x00000002);
                Everything_SetMax(maxResults);
                Everything_SetSearchW(searchText);

                if (!Everything_QueryW(true))
                    return results; // GetLastError()==2 表示 IPC 不可用

                uint count = Math.Min(Everything_GetNumResults(), maxResults);
                var sb = new StringBuilder(1024);
                for (uint i = 0; i < count; i++)
                {
                    sb.Clear();
                    Everything_GetResultFullPathNameW(i, sb, (uint)sb.Capacity);
                    if (sb.Length > 0)
                        results.Add(sb.ToString());
                }
            }
        }
        catch (DllNotFoundException)
        {
            // 捆绑的 Everything.dll 缺失：文件搜索不可用，应用搜索不受影响
        }
        return results;
    }
}
