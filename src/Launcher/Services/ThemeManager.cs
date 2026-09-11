using System.Windows;
using Application = System.Windows.Application;

namespace MyLauncher.Services;

/// <summary>
/// 主题热切换：把对应主题字典整体换进 Application 资源，
/// 所有窗口的颜色都走 DynamicResource，替换后即时生效，无需重建窗口。
/// </summary>
internal static class ThemeManager
{
    public const string Dark = "dark";
    public const string Light = "light";

    public static string Current { get; private set; } = Dark;

    public static void Apply(string name)
    {
        Current = name.Equals(Light, StringComparison.OrdinalIgnoreCase) ? Light : Dark;
        var dict = new ResourceDictionary
        {
            Source = new Uri($"Themes/{(Current == Light ? "Light" : "Dark")}.xaml", UriKind.Relative)
        };
        var merged = Application.Current.Resources.MergedDictionaries;
        for (var i = merged.Count - 1; i >= 0; i--)
            if (merged[i].Source?.OriginalString.Contains("Themes/") == true)
                merged.RemoveAt(i);
        merged.Insert(0, dict);
    }
}
