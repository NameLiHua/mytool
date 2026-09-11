# 002 - 托盘图标 + 设置页（热键替换 / 开机自启 / 结果行数）

- 日期：2026-09-11
- 状态：已上线
- 前置：001-speed

## 动机

用户要求：像 uTools 一样有桌面托盘运行时图标；支持替换快捷键和基础设置。

## 改动

| 文件 | 内容 |
|---|---|
| `Services/TrayIcon.cs`（新） | NotifyIcon 托盘图标（程序生成的"蓝色圆角+M"图标，无外部素材）；双击唤起/隐藏；右键菜单：唤起 / 设置… / 开机自启（勾选态）/ 退出；退出前先摘图标防幽灵图标 |
| `Services/AppConfig.cs`（新） | 配置层：`%LOCALAPPDATA%\MyLauncher\config.json`（热键/行数/自启），启动加载、修改即存；热键文本解析（修饰键掩码+虚拟键码）；开机自启 = HKCU Run 键读写 |
| `MainWindow.xaml.cs` | 热键从配置加载；新增 `TrySetHotkey`（失败自动回滚旧热键）；`SetMaxRows`；`PrepareExit`（配合托盘"退出"真正结束进程） |
| `SettingsWindow.xaml(.cs)`（新） | 设置页（浅色主题）：热键录制框（点击后直接按组合键，即时应用+冲突回滚提示）、开机自启勾选、结果行数 4~12 |
| `App.xaml.cs` | 托盘生命周期接线；二次启动 `MyLauncher.exe settings` 直开设置页；退出流程 |
| `Launcher.csproj` | `UseWindowsForms=true`（仅用 NotifyIcon） |

## 踩坑记录

1. **WPF+WinForms 混用类型歧义**：`Application`/`KeyEventArgs`/`MessageBox` 都要用别名指明是 WPF 侧；.NET Core WinForms 已移除旧 `MenuItem`，用 `ToolStripMenuItem`。
2. **IEnumIDList.Next 的 SAFEARRAY 封送崩溃**（001 期间引入的 UWP 枚举，002 测试中爆发）：`IntPtr[]` 参数被 CLR 按 SAFEARRAY 封送 → c0000005。改为 `out IntPtr`（celt 恒为 1）根治。
3. **WPF ComboBox 默认模板不吃自定义背景色**：深色主题下"白字白底"不可见。设置页改用浅色主题（标准控件原生渲染），不再与模板搏斗。
4. **热键录制框会吞掉 Tab/方向键/Enter**（录制控件的既有行为，Esc 可退出焦点），自动化测试时注意用鼠标点其他控件。
5. 本机键盘发 Alt 组合键会伴随杂散 NumLock 事件（SendKeys 观察到两次）——录制框正确拒绝了无修饰键/非法组合（防御逻辑顺带得到验证）。

## 实测验收

| 项 | 结果 |
|---|---|
| 托盘图标（溢出区可见蓝色"M"）+ 右键菜单四项 | ✓ |
| `MyLauncher.exe settings` 直开设置页 | ✓ |
| 热键替换 Alt+Q→Alt+R：即时生效、config.json 同步 | ✓ |
| 非法/被占用组合（NumLock、Space、Return）：拒绝并保留原热键 | ✓（红色提示） |
| 开机自启开关：勾选↔取消，注册表 Run 键同步增删 | ✓（双向） |
| 结果行数 8→6：config 同步 + 主窗即时变 6 行 | ✓ |
| 配置加载：改 config.json 重启后生效 | ✓ |
| 退出路径：托盘"退出"正常结束进程（PrepareExit 绕过 Closing 取消逻辑） | ✓ |

## 内存

托盘 + 设置页带来约 +5~10MB（设置窗打开时）；策略不变：使用中 ~140MB，闲置 10 分钟自动缩回 ~20~30MB。

## 遗留

- 主窗托盘菜单里"开机自启"勾选态与设置页双向同步已做；若用户在设置页外手动删注册表，托盘勾选态只在重启后刷新
- 热键录制暂不支持标点键位
