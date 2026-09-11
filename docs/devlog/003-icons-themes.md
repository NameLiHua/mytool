# 003 — 应用图标 + 黑白主题切换

日期：2026-09-11 ｜ 版本：1.3.0 ｜ 前置：81bff98（002）

## 动机

用户验收 002 后提出三件事：
1. **exe 没有图标**——资源管理器/任务栏里是默认白框；
2. **设置窗口没有图标**——任务栏和 Alt-Tab 里是默认图标（设置窗是 WindowStyle=None 无标题栏，图标只出现在任务栏/Alt-Tab）；
3. **简单主题切换**——要求黑、白两个基础主题。

## 改动

### 1. 图标（无美术素材，脚本生成）
- `tools/gen-icon.ps1`：System.Drawing 复刻托盘图标设计（蓝渐变圆角方块 + 白 M，与
  `TrayIcon.GenerateIcon` 同一设计语言），画 16/24/32/48/64/128/256 七个尺寸，
  PNG 载荷手工打包成 Vista+ ICO 格式（ICONDIR + 16 字节目录项）→ `assets/app.ico`（19KB）。
- csproj：
  - `<ApplicationIcon>assets\app.ico</ApplicationIcon>` —— Win32 资源，管 exe 本身
    （资源管理器、任务栏、Alt-Tab）；单文件发布的 apphost 同样生效。
  - `<Resource Include="assets\app.ico" />` —— 同时作为 WPF 资源嵌入，供窗口经
    pack URI 加载。
- 版本号 1.0.0 → **1.3.0**（文件属性可见）。
- MainWindow / SettingsWindow 均 `Icon="pack://application:,,,/assets/app.ico"`。
- 托盘图标维持运行时生成不变（本来就是同款设计）。

### 2. 主题系统（黑白两套，热切换）
- `Themes/Dark.xaml` / `Themes/Light.xaml`：各定义 10 个颜色刷子键
  （Bg/Fg/Sub/Muted/Hover/Selected/Line/Accent/InputBg/Caret）。
- **所有窗口颜色一律 `{DynamicResource 键}`**（含模板 Trigger 里的 Setter）——
  这是热切换的前提，StaticResource 换字典不会重算。
- `Services/ThemeManager.Apply(name)`：把对应字典整体换进
  `Application.Resources.MergedDictionaries`（先移除旧的 Themes/ 字典），换完即全局生效，
  无需重建窗口。App 启动时在创建任何窗口之前 Apply（避免首帧闪错色）。
- `AppConfig` 新增 `Theme` 字段（"dark"/"light"，缺省 dark），随 config.json 持久化；
  加载时非法值归一为 dark。
- 设置页新增"主题"下拉（深色/浅色），选择即 Apply + Save。
- 深浅下的细节适配：热键状态提示色（红/绿）在浅色下用深色变体保证可读。

### 3. ComboBox 模板根治（002 遗留问题的正式了结）
002 时发现 WPF 默认 ComboBox 模板不吃窗口配色（深色页面上白字白底），当时用"整页浅色"绕过；
本次默认主题就是深色，问题复现，改为**自绘模板**（`SettingsWindow.xaml` 内 `ThemedCombo` 样式）：
ToggleButton（箭头）+ ContentPresenter + Popup（下拉面板）+ ComboBoxItem 模板，
每一层都走主题键，深浅主题都正确渲染。

## 实测（截图逐项验证）

| 项 | 结果 |
|---|---|
| exe 图标 | `ExtractAssociatedIcon` 提取成功；文件版本 1.3.0 |
| 任务栏/Alt-Tab 图标 | 设置窗在任务栏显示蓝色 M ✓ |
| 默认主题 | 深色，搜索窗/设置窗首帧即深色（无闪白）✓ |
| 深→浅 | 下拉选"浅色"，两窗**不重启**即时变浅 ✓ |
| 持久化 | config.json `"Theme": "light"`；杀进程重启后仍浅色 ✓ |
| 浅→深 | 即时变回，config 归位 "dark" ✓ |
| ComboBox | 深浅两主题下选中值与下拉项均清晰可读 ✓ |
| 内存 | 使用中 156MB（预算 100~200MB 内；较 002 约 +10MB，为图标资源+字典开销）|
| 回归 | 搜索/拼音/启动不受影响；热键冲突回滚顺带复验（按到无修饰键组合被拒绝并保留原热键）|

## 踩坑

- PowerShell `param()` 默认值里 `$PSScriptRoot` 为空（Windows PowerShell 5.1），
  移到脚本体里再取。
- C# 元组强转 `((byte,byte,byte),(...))(...)` 编译不过（CS1525），改用 `Color.FromRgb` 直接构造。
- `Application` 在 WPF+WinForms 混用工程里歧义（CS0104）——本项目第二次踩，别名解决。
- UIA 操作 ComboBox：对下拉项 `AXPress` 不提交选择（下拉开着不动），
  **`AXSelect` 才是正确语义动作**。
- 搜索主窗是 WS_EX_TOOLWINDOW 无边框窗，UIA 返回不了树——GUI 验收走截图。

## 遗留

- 设置窗无边框且无关闭按钮，关窗靠 Alt+F4 或任务栏右键（可考虑后续加关闭按钮/失焦即收起）。
- 托盘 tooltip 文案写死 "Alt+Q 唤起"，热键改成其他值后不同步（仅文案，功能正常）。
