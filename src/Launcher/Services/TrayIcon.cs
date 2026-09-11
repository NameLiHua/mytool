using System.Drawing;
using System.Drawing.Drawing2D;
using WinForms = System.Windows.Forms;

namespace MyLauncher.Services;

/// <summary>
/// 托盘运行时图标：双击唤起/隐藏，右键菜单（设置 / 开机自启 / 退出）。
/// 图标为程序生成的极简样式（深蓝圆角方块 + 白色 M），无需外部素材。
/// </summary>
internal sealed class TrayIcon : IDisposable
{
    private readonly WinForms.NotifyIcon _icon;
    private readonly WinForms.ToolStripMenuItem _autostartItem;
    private bool _disposed;

    /// <summary>双击托盘图标（唤起/隐藏切换）。</summary>
    public event Action? ToggleRequested;
    /// <summary>菜单：打开设置。</summary>
    public event Action? SettingsRequested;
    /// <summary>菜单：退出程序。</summary>
    public event Action? ExitRequested;
    /// <summary>菜单：开机自启开关切换（参数为新状态）。</summary>
    public event Action<bool>? AutostartToggled;

    public TrayIcon(bool autostartEnabled)
    {
        _icon = new WinForms.NotifyIcon
        {
            Text = "MyLauncher - Alt+Q 唤起",
            Visible = true,
            Icon = GenerateIcon(),
        };
        _icon.MouseDoubleClick += (_, _) => ToggleRequested?.Invoke();

        var menu = new WinForms.ContextMenuStrip();
        _ = menu.Items.Add("唤起 MyLauncher", null, (_, _) => ToggleRequested?.Invoke());
        menu.Items.Add(new WinForms.ToolStripSeparator());
        _ = menu.Items.Add("设置…", null, (_, _) => SettingsRequested?.Invoke());
        _autostartItem = new WinForms.ToolStripMenuItem("开机自启", null, (_, _) =>
        {
            var newState = !_autostartItem.Checked;
            _autostartItem.Checked = newState;
            AutostartToggled?.Invoke(newState);
        })
        { Checked = autostartEnabled, Enabled = true };
        _ = menu.Items.Add(_autostartItem);
        menu.Items.Add(new WinForms.ToolStripSeparator());
        _ = menu.Items.Add("退出", null, (_, _) => ExitRequested?.Invoke());
        _icon.ContextMenuStrip = menu;
    }

    /// <summary>外部（设置页）改了自启状态时同步菜单勾选。</summary>
    public void SetAutostartChecked(bool enabled) => _autostartItem.Checked = enabled;

    public void SetText(string text) => _icon.Text = text;

    private static Icon GenerateIcon()
    {
        using var bmp = new Bitmap(32, 32);
        using (var g = Graphics.FromImage(bmp))
        {
            g.SmoothingMode = SmoothingMode.AntiAlias;
            using var bg = new LinearGradientBrush(new Rectangle(0, 0, 32, 32),
                Color.FromArgb(0x5B, 0x8D, 0xEF), Color.FromArgb(0x2D, 0x5B, 0xFF), 45f);
            using var path = new GraphicsPath();
            path.AddArc(2, 2, 10, 10, 180, 90);
            path.AddArc(20, 2, 10, 10, 270, 90);
            path.AddArc(30 - 10, 20, 10, 10, 0, 90);
            path.AddArc(2, 20, 10, 10, 90, 90);
            path.CloseFigure();
            g.FillPath(bg, path);
            using var font = new Font("Segoe UI", 15f, FontStyle.Bold, GraphicsUnit.Pixel);
            var size = g.MeasureString("M", font);
            using var brush = new SolidBrush(Color.White);
            g.DrawString("M", font, brush, (32 - size.Width) / 2f, (32 - size.Height) / 2f + 1);
        }
        var hIcon = bmp.GetHicon();
        var icon = Icon.FromHandle(hIcon);
        // 克隆一份独立句柄，原 HICON 立即销毁
        var cloned = (Icon)icon.Clone();
        Native.DestroyIcon(hIcon);
        return cloned;
    }

    private static class Native
    {
        [System.Runtime.InteropServices.DllImport("user32.dll")]
        public static extern bool DestroyIcon(IntPtr hIcon);
    }

    public void Dispose()
    {
        if (_disposed) return;
        _disposed = true;
        _icon.Visible = false;
        _icon.Dispose();
    }
}
