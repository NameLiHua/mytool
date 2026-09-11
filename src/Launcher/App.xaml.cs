using System.Threading;
using System.Windows;
using MyLauncher.Services;
using Application = System.Windows.Application;

namespace MyLauncher;

public partial class App : Application
{
    private Mutex? _instanceMutex;
    private MainWindow _window = null!;
    private TrayIcon? _tray;
    private SettingsWindow? _settings;

    private const string ShowEventName = @"Local\MyLauncher_ShowEvent";
    private const string SettingsEventName = @"Local\MyLauncher_SettingsEvent";

    protected override void OnStartup(StartupEventArgs e)
    {
        base.OnStartup(e);

        _instanceMutex = new Mutex(true, @"Local\MyLauncher_SingleInstance", out var isNew);
        if (!isNew)
        {
            // 已有实例在跑：转发意图（`MyLauncher.exe settings` → 打开设置，否则唤起主窗）后退出
            try
            {
                var name = e.Args.Length > 0 && e.Args[0].Equals("settings", StringComparison.OrdinalIgnoreCase)
                    ? SettingsEventName
                    : ShowEventName;
                EventWaitHandle.OpenExisting(name).Set();
            }
            catch { }
            Shutdown();
            return;
        }

        var events = new EventWaitHandle[]
        {
            new(false, EventResetMode.AutoReset, ShowEventName),
            new(false, EventResetMode.AutoReset, SettingsEventName),
        };
        var listener = new Thread(() =>
        {
            while (true)
            {
                var idx = WaitHandle.WaitAny(events);
                if (idx == 0) Dispatcher.Invoke(() => _window.ToggleShow());
                else Dispatcher.Invoke(OpenSettings);
            }
        })
        { IsBackground = true };
        listener.Start();

        // 主题先于任何窗口创建，避免首帧闪错色
        ThemeManager.Apply(AppConfig.Load().Theme);

        _window = new MainWindow();
        _window.Show();

        // 托盘图标
        _tray = new TrayIcon(AppConfig.GetAutostart());
        _tray.ToggleRequested += () => _window.ToggleShow();
        _tray.SettingsRequested += OpenSettings;
        _tray.AutostartToggled += v => AppConfig.SetAutostart(v);
        _tray.ExitRequested += ExitApp;
    }

    private void OpenSettings()
    {
        if (_settings is { IsLoaded: true })
        {
            _settings.Activate();
            return;
        }
        _settings = new SettingsWindow(_window, _tray);
        _settings.Closed += (_, _) => _settings = null;
        _settings.Show();
        _settings.Activate();
    }

    private void ExitApp()
    {
        _window.PrepareExit();
        _tray?.Dispose(); // 先摘托盘图标，避免幽灵图标
        Shutdown();
    }
}
