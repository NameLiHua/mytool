using System.Threading;
using System.Windows;

namespace MyLauncher;

public partial class App : Application
{
    private Mutex? _instanceMutex; // 进程存活期间持有；进程退出由系统回收
    private MainWindow _window = null!;

    protected override void OnStartup(StartupEventArgs e)
    {
        base.OnStartup(e);

        _instanceMutex = new Mutex(true, @"Local\MyLauncher_SingleInstance", out var isNew);
        if (!isNew)
        {
            // 已有实例在跑：通知它显示窗口，然后自己退出
            try { EventWaitHandle.OpenExisting(@"Local\MyLauncher_ShowEvent").Set(); } catch { }
            Shutdown();
            return;
        }

        var showEvent = new EventWaitHandle(false, EventResetMode.AutoReset, @"Local\MyLauncher_ShowEvent");
        var listener = new Thread(() =>
        {
            while (showEvent.WaitOne())
                Dispatcher.Invoke(() => _window.ToggleShow());
        })
        { IsBackground = true };
        listener.Start();

        _window = new MainWindow();
        _window.Show(); // 首次启动直接展示一次
    }
}
