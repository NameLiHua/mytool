# mytool — Windows 极简启动器（自研 MyLauncher）

只做两件事：**模糊搜应用回车启动** + **Everything 秒搜文件**。没有任何其他功能。

## 现状

- `src/Launcher/` —— 自研启动器源码（C# / .NET 8 WPF + WinForms 托盘组件，约 1300 行）
- `publish\MyLauncher.exe`（~0.4MB，框架依赖，自用）与 `dist\MyLauncher.exe`（~63MB，自包含，发朋友）；发布走 `tools/publish.ps1`
- `docs/devlog/` —— 开发日志，每项开发一篇（动机/改动/实测数据）
- `tools/` —— publish.ps1（双产物发布）、gen-icon.ps1（应用图标生成）
- **当前 Alt+Q 全局热键归 MyLauncher**；开机自启已切到 MyLauncher（HKCU Run 键）
- 托盘图标：双击唤起/隐藏；右键菜单：唤起 / 设置… / 开机自启 / 退出
- 设置页：托盘菜单"设置…"或 `MyLauncher.exe settings` 打开——可替换全局热键（冲突自动回滚）、开关开机自启、调结果行数、**切换深色/浅色主题**；改配置存于 `%LOCALAPPDATA%\MyLauncher\config.json`
- 应用图标：exe/任务栏/Alt-Tab 统一使用生成的蓝色 M 图标（1.3.0 起）
- Flow Launcher 保留安装（`%LOCALAPPDATA%\FlowLauncher`）作为后备，但其自启项已移除、进程未运行
- uTools 未做任何改动（用户自行决定去留；两者热键不冲突：uTools 占 Alt+Space）

## 三方内存实测（同机同时段）

| | uTools | Flow Launcher | **MyLauncher** |
|---|---|---|---|
| 进程数 | 5 | 1 | 1 |
| 使用中/刚用完 | 364 MB | 416 MB | ~140 MB |
| 隐藏闲置 10 分钟后 | — | — | 自动回收至 ~20~30 MB |

（uTools/Flow 数据为 2026-09-11 实测稳态。MyLauncher 采用"暖态优先"策略：日常保持热缓存换丝滑，闲置 10 分钟自动瘦身。）

## 操作方式

| 操作 | 方式 |
|---|---|
| 唤起 / 隐藏 | **Alt+Q**（全局热键） |
| 搜索 | 直接打字：应用在前（前缀 > 词边界 > 子序列打分），Everything 文件结果在后 |
| 拼音 | 支持全拼与首拼（`wx` → 微信，TinyPinyin） |
| 启动/打开 | 回车或鼠标点击 |
| 打开文件所在目录 | Ctrl+Enter |
| 隐藏 | Esc、点击其他窗口（失焦即隐藏） |
| 空查询 | 显示应用列表（usage.json 在记录启动频次） |
| 主题 | 设置页"主题"下拉：深色（默认）/ 浅色，即时生效并存 config.json |
| 搜索响应 | 防抖 60ms；应用行即时上屏（图标全预热），文件行 +30ms 左右流式追加 |

配置文件：`%LOCALAPPDATA%\MyLauncher\`（usage.json 启动频次；暂无设置界面，不打算做）。

## 架构

```
src/Launcher/
  Launcher.csproj            net8.0-windows / WPF / x64 / 框架依赖发布
  App.xaml(.cs)              单实例（命名 Mutex）；二次启动→通知已有实例唤起
  MainWindow.xaml(.cs)       无边框置顶窗、热键（RegisterHotKey）、防抖搜索、
                             混排结果、键盘导航、隐藏时 TrimMemory
  Services/EverythingApi.cs  voidtools SDK P/Invoke（SDK 内嵌于 exe，IPC 需 Everything.exe 常驻）
  Services/AppIndex.cs       应用索引：开始菜单 .lnk/.appref-ms + 注册表 App Paths +
                             UWP（shell:AppsFolder COM 枚举）；FileSystemWatcher 增量重建；
                             重建后后台预热全部应用图标
  Services/Fuzzy.cs          模糊打分 + PinyinProvider（反射调用 TinyPinyin，包缺失自动降级）
  Services/IconCache.cs      图标缓存 LRU 2000：应用按路径、文件按扩展名；UsageStore（频次）
                             + TimingLog（每次搜索的 IPC 耗时日志）
  Services/ThemeManager.cs   主题热切换：整体替换 MergedDictionaries，DynamicResource 全局重算
  Services/AppConfig.cs      config.json（热键/行数/自启/主题）
  Services/TrayIcon.cs       托盘图标（程序生成，双击唤起/右键菜单）
  SettingsWindow.xaml(.cs)   设置页：热键录制/行数/主题/自启，含自绘 ComboBox 主题模板
  Themes/Dark.xaml           深色主题（默认）—— 10 个颜色键
  Themes/Light.xaml          浅色主题 —— 键与 Dark 一一对应
  assets/app.ico             应用图标（tools/gen-icon.ps1 生成，16~256 七尺寸）
```

内存与速度的策略（2026-09-11 提速改造后）：图标全量预热 + 大缓存（常驻约 10~20MB）换零提取延迟；窗口隐藏后保持暖态，**闲置持续 10 分钟才自动回收**工作集（缩回 ~20~30MB）——日常使用不再有冷启动钝感。

## 构建与发布

```powershell
# 一条命令出两种产物（tools/publish.ps1）
powershell -File tools\publish.ps1
```

| 产物 | 体积 | 用途 |
|---|---|---|
| `publish\MyLauncher.exe` | ~0.4MB | **自用**：框架依赖，依赖本机已装的 .NET 8 Desktop Runtime 8（桌面副本/开机自启指向它） |
| `dist\MyLauncher.exe` | ~63MB | **发朋友**：自包含单文件，运行时已打包，任何 x64 Win10/11 双击即用、无需安装任何东西 |

注意：

- `Everything.dll` 已嵌入 exe，首次做文件搜索时自解压到 `%LOCALAPPDATA%\Temp\.net\MyLauncher\`（DllImport 按 exe 目录解析）。
- dist 的自包含构建需要 NuGet 运行时包。本机对 nuget.org/Azure DevOps 的大文件 TLS 传输会被中断，一次性引导方法见 `tools/publish.ps1` 头部注释（curl 断点续传 → `%USERPROFILE%\nuget-local` 本地源）。网络正常的机器直接 `dotnet publish --self-contained true` 即可。
- **发给朋友的说明**：应用搜索开箱即用；文件搜索需要对方自行安装并常驻 [Everything](https://www.voidtools.com/)（免费），未装时应用搜索不受影响，文件区会显示提示行。

## 回滚到 Flow Launcher（如需）

1. 删 Run 键里的 `MyLauncher`，恢复 `Flow.Launcher`（原值：`C:\Users\Administrator\AppData\Local\FlowLauncher\app-2.1.3\Flow.Launcher.exe`）
2. 结束 MyLauncher 进程，启动 `%LOCALAPPDATA%\FlowLauncher\Flow.Launcher.exe`
3. Flow 的精简配置（只留 Program/Explorer 插件、Everything 引擎、拼音匹配）仍在 `%APPDATA%\FlowLauncher\Settings\` 下，无需重配

## 已知限制 / 注意

- **Everything 必须常驻**（本机 1.4.1.1026 正常运行中）。未运行时文件搜索区显示提示行，回车可启动 Everything。
- UWP 应用可搜可启动，但图标是占位符（Appx 图标提取未做）。
- 一切电脑上的巧合崩溃都值得先查事件查看器 `.NET Runtime` 来源——本项目曾因 COM `IEnumIDList.Next` 被 CLR 按 SAFEARRAY 封送导致 c0000005 闪退，已改为 `out IntPtr` 声明。
- 若日后升级 Everything 到 1.5（命名管道 IPC3），捆绑 SDK 仍按 1.4 协议通信；届时关闭 1.5 命名实例或换用 SDK3。

## 调研附录（2026-09-11，当时结论）

最初按"优先成熟开源"原则调研并配置过 **Flow Launcher**（MIT，内置 Program 应用搜索 + Explorer 插件的 Everything 引擎，配置精简后可只用这两个功能），实测稳态内存 416MB 高于预期，遂按需求转向自研。调研中确认的技术事实仍然有效：

- Everything SDK 1.4 走 `WM_COPYDATA`（窗口类 `EVERYTHING_TASKBAR_NOTIFICATION`），1.5 改命名管道（SDK3/`Everything3.dll`）；SDK 为 MIT 许可可随应用分发，但 Everything 客户端本体必须单独安装常驻。
- 捆绑的 `Everything.dll` 就是从 Flow Launcher 官方插件目录取的（`app-2.1.3\Plugins\Flow.Launcher.Plugin.Explorer\EverythingSDK\x64\`），与 Flow 的 Explorer 插件用同一份。
- 其他候选：PowerToys Run/CmdPal（Everything 靠已停更的社区插件）、Wox v2（长期预览版）、ueli v9（活跃度一般）、Listary/Keypirinha（闭源免费）、uTools（闭源、插件市场，即当初想替代的对象）。
