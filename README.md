# MyLauncher

Windows 极简启动器：**模糊搜应用回车启动 + Everything 秒搜文件**，仅此而已。

A minimal Windows launcher (uTools / Flow Launcher alternative): fuzzy app search with pinyin support, instant file search powered by Everything. Single executable, ~60MB RAM while in use.

![深色主题](docs/images/screenshot-dark.png)

![浅色主题](docs/images/screenshot-light.png)

## 为什么做这个

uTools / Flow Launcher 功能全面，但常驻内存 350MB+。MyLauncher 砍掉一切只留两个核心功能，
换取一个数量级的资源占用（同机同时段实测）：

| | uTools | Flow Launcher | **MyLauncher** |
|---|---|---|---|
| 进程数 | 5 | 1 | **1** |
| 使用中内存 | 364 MB | 416 MB | **~140 MB** |
| 隐藏闲置 10 分钟后 | — | — | **自动回收至 ~20-30 MB** |

（2026-09 于 Windows 10 x64 实测。策略：保持暖缓存换丝滑，闲置 10 分钟自动瘦身。）

## 特性

- **应用搜索**：开始菜单 / App Paths 注册表 / UWP 三来源自动索引，前缀 > 词边界 > 子序列打分；
  支持全拼与首拼（`wx` → 微信），按启动频次排序
- **文件搜索**：基于 [Everything](https://www.voidtools.com/) IPC，实测单次 20~35ms，
  与应用结果混排流式上屏
- **即时响应**：应用行 <10ms 上屏（图标全量预热），文件行后台追加；无冷启动钝感
- **托盘常驻**：双击唤起/隐藏，右键菜单
- **设置页**：替换全局热键（冲突自动回滚）、深色/浅色主题热切换、结果行数、开机自启
- **绿色分发**：单文件 exe，自包含版零安装双击即用

设置窗口：

![设置](docs/images/screenshot-settings.png)

## 下载

前往 [Releases](../../releases) 下载：

| 文件 | 适用 |
|---|---|
| `MyLauncher-standalone-win-x64.exe`（~63MB） | 任何 x64 Windows 10/11，**无需安装 .NET** |
| `MyLauncher.exe`（~0.4MB） | 已装有 .NET 8 Desktop Runtime 的机器 |

> 文件搜索依赖 [Everything](https://www.voidtools.com/)（免费）常驻运行；未安装时应用搜索不受影响。

## 使用

| 操作 | 方式 |
|---|---|
| 唤起 / 隐藏 | 全局热键（默认 Alt+Q，可在设置页改） |
| 搜索 | 直接打字；应用在前，文件在后 |
| 拼音 | 全拼与首拼均支持（`weixin` / `wx`） |
| 启动 / 打开 | Enter 或鼠标点击 |
| 打开文件所在目录 | Ctrl+Enter |
| 隐藏 | Esc、点击其他窗口 |
| 空查询 | 显示常用应用（按启动频次） |

配置存于 `%LOCALAPPDATA%\MyLauncher\`（config.json / usage.json / timing.log）。

## 从源码构建

前提：.NET 8 SDK（Windows x64）。

```powershell
powershell -File tools/publish.ps1
```

产出两种形态：`publish\`（框架依赖，~0.4MB）与 `dist\`（自包含，~63MB）。
推送 `v*` 标签时 GitHub Actions 会自动构建并附到 Release。

其他脚本：`tools/gen-icon.ps1`（重新生成应用图标）、`tools/window-shot.ps1`（截窗口图）。

## 架构

```
src/Launcher/
  Launcher.csproj            net8.0-windows / WPF + WinForms 托盘 / x64
  App.xaml(.cs)              单实例（命名 Mutex）；二次启动→通知已有实例唤起
  MainWindow.xaml(.cs)       无边框置顶窗、全局热键、两阶段流式搜索、闲置瘦身
  SettingsWindow.xaml(.cs)   设置页（热键录制/主题/行数/自启），自绘 ComboBox 模板
  Services/AppIndex.cs       应用索引：开始菜单 + App Paths + UWP COM 枚举；FSW 增量重建
  Services/EverythingApi.cs  voidtools SDK P/Invoke（WM_COPYDATA IPC）
  Services/Fuzzy.cs          模糊打分 + TinyPinyin 拼音（包缺失自动降级）
  Services/IconCache.cs      图标缓存 LRU / 启动频次 / 耗时日志
  Services/ThemeManager.cs   主题热切换（DynamicResource 整字典替换）
  Services/TrayIcon.cs       托盘图标与菜单
  Themes/Dark.xaml|Light.xaml 两套配色字典
```

开发过程与每一步的动机/实测数据见 [docs/devlog](docs/devlog/README.md)。

## 已知限制

- 文件搜索依赖 Everything 1.4 常驻（未运行时显示提示行，回车可启动它）
- UWP 应用可搜可启动，但图标为占位符（Appx 图标提取未实现）
- 仅支持 Windows x64

## License

[MIT](LICENSE) · 第三方组件声明见 [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md)
（[Everything SDK](https://www.voidtools.com/support/everything/sdk/) MIT ·
[TinyPinyin.Net](https://github.com/hueifeng/TinyPinyin.Net) Apache-2.0）
