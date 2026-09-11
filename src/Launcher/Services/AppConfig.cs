using System.IO;

namespace MyLauncher.Services;

/// <summary>
/// 应用配置：%LOCALAPPDATA%\MyLauncher\config.json。
/// 设置页修改后立即保存，启动时加载。
/// </summary>
internal sealed class AppConfig
{
    public string Hotkey { get; set; } = "Alt+Q";
    public int MaxRows { get; set; } = 8;
    public bool Autostart { get; set; } = true;
    /// <summary>"dark" / "light"，对应 Themes/ 下两套资源字典。</summary>
    public string Theme { get; set; } = ThemeManager.Dark;

    private static readonly string FilePath =
        Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "MyLauncher", "config.json");

    public static AppConfig Load()
    {
        try
        {
            if (File.Exists(FilePath))
            {
                var cfg = System.Text.Json.JsonSerializer.Deserialize<AppConfig>(File.ReadAllText(FilePath));
                if (cfg is not null)
                {
                    cfg.MaxRows = Math.Clamp(cfg.MaxRows, 4, 12);
                    if (cfg.Theme != ThemeManager.Light) cfg.Theme = ThemeManager.Dark;
                    return cfg;
                }
            }
        }
        catch { }
        return new AppConfig();
    }

    public void Save()
    {
        try
        {
            Directory.CreateDirectory(Path.GetDirectoryName(FilePath)!);
            File.WriteAllText(FilePath, System.Text.Json.JsonSerializer.Serialize(this, new System.Text.Json.JsonSerializerOptions { WriteIndented = true }));
        }
        catch { }
    }

    /// <summary>"Alt+Q" / "Ctrl+Alt+Space" → (修饰键位掩码, 虚拟键码)。无法解析返回 null。</summary>
    public static (uint Mods, uint Vk)? ParseHotkey(string text)
    {
        if (string.IsNullOrWhiteSpace(text)) return null;
        uint mods = 0;
        string key = "";
        foreach (var raw in text.Split('+', StringSplitOptions.TrimEntries | StringSplitOptions.RemoveEmptyEntries))
        {
            switch (raw.ToLowerInvariant())
            {
                case "alt": mods |= 0x1; break;
                case "ctrl" or "control": mods |= 0x2; break;
                case "shift": mods |= 0x4; break;
                case "win": mods |= 0x8; break;
                default:
                    if (key.Length > 0) return null; // 两个主键，非法
                    key = raw;
                    break;
            }
        }
        if (key.Length == 0 || mods == 0) return null; // 必须有修饰键（避免单键全局拦截）

        uint vk = key.ToUpperInvariant() switch
        {
            "SPACE" or "空格" => 0x20,
            "TAB" => 0x09,
            var k when k.Length == 1 && k[0] is >= 'A' and <= 'Z' => k[0],       // 字母键码即大写 ASCII
            var k when k.Length == 1 && k[0] is >= '0' and <= '9' => k[0],       // 数字同理
            var k when k.Length is 2 or 3 && k[0] == 'F' && int.TryParse(k[1..], out var f) && f is >= 1 and <= 12 => 0x6F + (uint)f, // F1=0x70
            _ => 0,
        };
        return vk == 0 ? null : (mods, vk);
    }

    // ---------- 开机自启（HKCU Run） ----------

    private const string RunKey = @"Software\Microsoft\Windows\CurrentVersion\Run";
    private const string RunValueName = "MyLauncher";

    public static bool GetAutostart()
    {
        try
        {
            return Microsoft.Win32.Registry.CurrentUser.OpenSubKey(RunKey)?.GetValue(RunValueName) is string v
                && v.Contains("MyLauncher", StringComparison.OrdinalIgnoreCase);
        }
        catch { return false; }
    }

    public static void SetAutostart(bool enabled)
    {
        try
        {
            var key = Microsoft.Win32.Registry.CurrentUser.OpenSubKey(RunKey, writable: true);
            if (key is null) return;
            if (enabled)
                key.SetValue(RunValueName, Environment.ProcessPath ?? "");
            else
                key.DeleteValue(RunValueName, throwOnMissingValue: false);
        }
        catch { }
    }
}
