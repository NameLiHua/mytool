using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using MyLauncher.Services;
using KeyEventArgs = System.Windows.Input.KeyEventArgs;

namespace MyLauncher;

public partial class SettingsWindow : Window
{
    private readonly MainWindow _main;
    private readonly TrayIcon? _tray;
    private readonly AppConfig _config;
    private bool _loading;

    internal SettingsWindow(MainWindow main, TrayIcon? tray)
    {
        InitializeComponent();
        _main = main;
        _tray = tray;
        _config = AppConfig.Load();
        _loading = true;

        HotkeyBox.Text = main.HotkeyText;
        foreach (var n in new[] { 4, 6, 8, 10, 12 }) RowsCombo.Items.Add(n);
        RowsCombo.SelectedItem = _config.MaxRows;
        ThemeCombo.Items.Add("深色");
        ThemeCombo.Items.Add("浅色");
        ThemeCombo.SelectedIndex = _config.Theme == ThemeManager.Light ? 1 : 0;
        AutostartCheck.IsChecked = AppConfig.GetAutostart();

        _loading = false;
    }

    // ---------- 热键录制 ----------

    private void OnPreviewKeyDown(object sender, KeyEventArgs e)
    {
        // Esc：仅收起焦点，不改变热键
        if (e.Key == Key.Escape) { HotkeyBox.MoveFocus(new TraversalRequest(FocusNavigationDirection.Next)); e.Handled = true; return; }

        // 热键框捕获组合键；纯修饰键忽略
        var key = e.Key == Key.System ? e.SystemKey : e.Key;
        if (key is Key.LeftCtrl or Key.RightCtrl or Key.LeftAlt or Key.RightAlt
            or Key.LeftShift or Key.RightShift or Key.LWin or Key.RWin)
        {
            e.Handled = true;
            return;
        }

        var parts = new List<string>();
        if (Keyboard.Modifiers.HasFlag(ModifierKeys.Control)) parts.Add("Ctrl");
        if (Keyboard.Modifiers.HasFlag(ModifierKeys.Alt)) parts.Add("Alt");
        if (Keyboard.Modifiers.HasFlag(ModifierKeys.Shift)) parts.Add("Shift");
        if (Keyboard.Modifiers.HasFlag(ModifierKeys.Windows)) parts.Add("Win");
        parts.Add(key.ToString());
        var text = string.Join("+", parts);
        e.Handled = true;

        if (_main.TrySetHotkey(text))
        {
            HotkeyBox.Text = text;
            _config.Hotkey = text;
            _config.Save();
            ShowStatus($"已生效：{text}", false);
        }
        else
        {
            HotkeyBox.Text = _main.HotkeyText; // 回滚显示
            ShowStatus($"“{text}” 被其他程序占用，已保留 {_main.HotkeyText}", true);
        }
    }

    private void ShowStatus(string text, bool isError)
    {
        HotkeyStatus.Text = text;
        // 浅色主题下用深色变体，保证可读
        var err = ThemeManager.Current == ThemeManager.Light
            ? System.Windows.Media.Color.FromRgb(0xD0, 0x30, 0x30)
            : System.Windows.Media.Color.FromRgb(0xF4, 0x6C, 0x6C);
        var ok = ThemeManager.Current == ThemeManager.Light
            ? System.Windows.Media.Color.FromRgb(0x2E, 0x7D, 0x32)
            : System.Windows.Media.Color.FromRgb(0x6C, 0xD1, 0x6C);
        HotkeyStatus.Foreground = new System.Windows.Media.SolidColorBrush(isError ? err : ok);
    }

    // ---------- 主题 / 行数 / 自启 ----------

    private void OnThemeChanged(object sender, SelectionChangedEventArgs e)
    {
        if (_loading || ThemeCombo.SelectedIndex < 0) return;
        var theme = ThemeCombo.SelectedIndex == 1 ? ThemeManager.Light : ThemeManager.Dark;
        ThemeManager.Apply(theme);
        _config.Theme = theme;
        _config.Save();
    }

    private void OnRowsChanged(object sender, SelectionChangedEventArgs e)
    {
        if (_loading || RowsCombo.SelectedItem is not int rows) return;
        _config.MaxRows = rows;
        _config.Save();
        _main.SetMaxRows(rows);
    }

    private void OnAutostartChanged(object sender, RoutedEventArgs e)
    {
        if (_loading) return;
        var enabled = AutostartCheck.IsChecked == true;
        AppConfig.SetAutostart(enabled);
        _config.Autostart = enabled;
        _config.Save();
        _tray?.SetAutostartChecked(enabled);
    }
}
