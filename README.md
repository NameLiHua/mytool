# MyLauncher（原生重写版）

Windows 10 x64 桌面检索启动器：一个快捷键唤起，统一搜索**应用、系统设置/系统工具、文件**。  
当前 `main` 分支是对 v1.x（C# / .NET 8 WPF）的原生重写版（**v2.0.0**），核心目标是：**环境变量等系统设置直达**、**文件检索更符合直觉**、**常驻内存尽可能小**。

- 构建产物：`dist\MyLauncher.exe`（单文件，约 0.72 MB，无 .NET / VC 运行库依赖）
- 发布包：GitHub Releases 的 `v2.0.0` 附件 `MyLauncher.exe`
- 旧版源码：保留在 `legacy-wpf` 分支（原 v1.x C#/.NET 8 WPF 实现与历史文档）
- 自检：`MyLauncher.exe --selftest --out selftest.txt`（43 项全部通过）

![浅色查询环境变量](screenshots/query-env.png)

## 功能

### 1. 系统设置 / 系统工具直达（解决核心痛点）

内置 110 条精选目录，覆盖 11 类：系统、网络、显示与声音、个性化、账户、时间与语言、应用、隐私与安全、硬件、文件夹、高级工具。每条带中文名、别名、全拼与首拼，只保留本机实际存在的目标。

环境变量是重点条目：输入以下任意关键词，第一条都是「环境变量」，按 Enter 直接弹出 Windows 原生「环境变量」对话框：

`环境`、`环境变量`、`env`、`path`、`huanjing`、`hj`

其它常用设置/工具也可直接搜索并打开，例如：

| 输入 | 第一条结果 |
|---|---|
| 服务 | 服务（services.msc） |
| 代理 | 代理（系统代理设置） |
| 网络连接 | 网络连接 |
| 设备管理器 | 设备管理器 |
| 蓝牙 | 蓝牙设置 |
| 回收站 | 回收站 |
| 任务管理器 | 任务管理器 |
| 默认应用 | 默认应用 |
| 启动文件夹 | 启动文件夹 |
| 设置 | Windows 设置 |
| 系统信息 | 系统信息（msinfo32） |
| cmd / powershell | 命令提示符 / Windows PowerShell |

### 2. 应用检索

- 三来源索引：开始菜单快捷方式、注册表 App Paths、UWP 应用（测试环境约 437 个）
- 支持全拼与首拼（如 `weixin`、`wx`）
- 匹配优先级：前缀 > 词边界 > 子序列；同分时结合类型权重与启动频次
- 空查询按启动频次展示常用应用
- Enter 启动；Ctrl+Enter 在资源管理器中定位应用文件

### 3. 文件检索

- 复用本机 Everything 索引：运行时把内嵌的 `Everything.dll` 解压到 `%LOCALAPPDATA%\MyLauncher\Everything.dll`，通过 Everything IPC 查询
- **字面搜索**：普通关键词（含中文、空格）按字面短语处理，不再把 `|`、`*`、`ext:` 等当作 Everything 运算符/通配符；输入含 Windows 文件名非法字符时直接返回空文件结果，避免误触发运算符语法
- **文件名相关度重排**：取 Everything 前 200 条后，按文件名匹配质量重新排序（前缀 > 连续包含 > 子序列），展示 12 条
- 文件结果永远排在应用/设置等内存结果之后，最多追加 `行数 + 18` 条，可滚动浏览
- Everything 未运行时显示提示行；选中提示行按 Enter 可自动查找并启动 Everything（支持 Program Files、App Paths、voidtools 注册表与卸载注册表项），下次唤起自动继续检索当前关键词

![Everything 未运行提示](screenshots/everything-off-hint.png)

### 4. 界面与交互

- 无边框圆角窗口，浅色 / 深色两套主题，可在设置中切换
- 扁平混排 + 类型标签：`系统设置` / `系统工具` / `应用` / `文件` / `提示`
- 选中态、悬停态、长文本省略号；底部快捷键提示与结果统计
- 图标按可见行懒加载，原生 `HICON` + `DrawIconEx` 绘制，透明区域透出当前主题/行背景（浅色、深色主题下均无黑底）
- 窗口高度随结果条数自适应（约 1 行到 6 行），不超出屏幕
- 默认全局快捷键 `Alt+Space`；托盘常驻，支持托盘唤起 / 打开设置 / 开机自启 / 退出
- 单实例：重复启动会唤起已有实例；`MyLauncher.exe settings` 在已有实例中打开设置窗
- 键盘：输入（兼容中文输入法组合期透传）、↑/↓/PageUp/PageDown 选择、Enter 执行、Ctrl+Enter 定位、Esc 隐藏、点击外部自动隐藏、Ctrl+A / Ctrl+V 正常
- 鼠标：悬停高亮、点击执行、滚轮逐行移动选择

![深色主题](screenshots/dark-services.png)

### 5. 设置

- 全局快捷键录制（组合键必须含 Ctrl / Alt / Shift / Win；被占用时提示并自动回滚原快捷键）
- 浅色 / 深色主题即时切换
- 最大显示行数 4–12 即时生效
- 开机自启开关（写入 `HKCU\Software\Microsoft\Windows\CurrentVersion\Run` 的 `MyLauncher` 值，带 `--autostart` 参数）

## 使用

1. 双击 `MyLauncher.exe`，主窗出现，托盘常驻。
2. 随时按 `Alt+Space` 唤起或隐藏。
3. 输入关键词；↑↓ 选择，Enter 执行；Ctrl+Enter 定位文件所在位置；Esc 隐藏。
4. 托盘图标右键可打开设置、切换开机自启或退出。

命令行参数：

- `--autostart`：开机自启启动（不主动弹主窗）
- `--silent`：静默启动到托盘
- `settings`（或 `--settings`）：在已有实例中打开设置窗
- `--selftest --out <path>`：无界面自检并输出报告（默认写 `%LOCALAPPDATA%\MyLauncher\selftest.txt`）

## 配置与数据位置

| 文件 | 位置 | 说明 |
|---|---|---|
| 配置文件 | `%LOCALAPPDATA%\MyLauncher\config.json` | JSON：`Hotkey`、`MaxRows`、`Autostart`、`Theme` |
| 计时日志 | `%LOCALAPPDATA%\MyLauncher\timing.log` | 每次查询的 `mem/files/raw/memMs/ipcMs/totalMs` |
| Everything DLL | `%LOCALAPPDATA%\MyLauncher\Everything.dll` | 首次运行时从 EXE 资源释放 |

默认配置（兼容旧版）：`Hotkey=Alt+Space`、`MaxRows=6`、`Autostart=true`、`Theme=light`。

## 构建

环境要求：Windows 10 x64、Visual Studio 2017 Build Tools（MSVC 14.16，C++17）、Windows SDK 10.0.17763。

在项目根目录执行：

```bat
build.bat
```

脚本会调用 `vcvars64.bat`、用 `rc` 编译 `src\app.rc`（内嵌图标、manifest 与 `src\resources\Everything.dll`），再用 `cl` 以 `/MT` 静态链接 CRT 编译到 `dist\MyLauncher.exe`。

## 目录结构

```
mytool/
├─ build.bat / build.ps1     一键构建
├─ src/                      全部 C++17 源码与资源
│  ├─ main.cpp               入口、单实例、全局热键、托盘
│  ├─ main_window.*          主窗布局、绘制、查询与交互
│  ├─ settings_window.*      设置窗与快捷键录制
│  ├─ search_engine.*        内存搜索与结果排序
│  ├─ app_index.*            三来源应用索引与拼音匹配
│  ├─ system_index.cpp       110 条系统设置/工具目录
│  ├─ everything.*           Everything DLL 内嵌加载与字面查询
│  ├─ fuzzy.* / pinyin_data.* 模糊匹配与拼音数据
│  ├─ icon_cache.*           按需图标提取与缓存上限
│  ├─ launcher.*             启动、定位、查找 Everything
│  ├─ config.* / common.*    配置、路径与通用工具
│  ├─ selftest.cpp           43 项自动自检
│  └─ resources/             图标与 Everything.dll
├─ screenshots/              界面截图
├─ LICENSE                   MIT License
└─ THIRD-PARTY-NOTICES.md    第三方组件声明
```

## 设计与限制说明

- **只考虑 Windows 10 x64**（在 Win10 家庭中文版 20H2 build 19042 上验收）。
- 设置项只做「搜索并跳转到原生设置页/对话框」，不内置环境变量等编辑器，也不自动枚举全部控制面板项目；目录为精选 110 条。
- 文件搜索依赖本机已安装 Everything；未安装时应用检索与设置检索仍可用，文件区域会提示 Everything 未运行。
- 内存策略：静态 CRT；不预加载图标（仅可见行懒加载，缓存上限 56 个并在到达上限时释放重建）；搜索完成后调用 `SetProcessWorkingSetSize` 回收驻留页；隐藏 10 分钟后定时器再回收一次。实测使用中工作集约 8–10 MB、私有提交约 19–21 MB，隐藏回收后工作集约 1–3 MB。
- 历史版本 v1.x（C# / .NET 8 WPF）源码与开发日志见 `legacy-wpf` 分支。