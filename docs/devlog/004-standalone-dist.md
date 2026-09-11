# 004 — 自包含分发版：修复朋友机器报"必须安装 .NET Desktop Runtime"

日期：2026-09-11 ｜ 版本：1.3.0（构建方式变更，无代码改动）｜ 前置：0df180f（003）

## 动机

把 exe 发给朋友，所有人都报错无法启动：
`You must install .NET Desktop Runtime to run this application. Required: 'Microsoft.NETCore.App', version '8.0.0' (x64)`。

## 根因

一直以来的 `publish\MyLauncher.exe` 是**框架依赖**发布（`--self-contained false`，约 0.4MB），
运行依赖目标机器已装 .NET 8 Desktop Runtime——只覆盖了"本机已装运行时"这一种场景。
朋友裸机必然弹错。不是程序 bug，是缺一个分发用的发布形态。

## 改动

### 双产物发布（`tools/publish.ps1`，一条命令）

| 产物 | 体积 | 场景 |
|---|---|---|
| `publish\MyLauncher.exe` | ~0.4MB | 自用（桌面副本/开机自启指向它，本机有运行时） |
| `dist\MyLauncher.exe` | **62.9MB** | 发朋友：`--self-contained true` 自包含单文件，零安装双击即用 |

- 压缩：`-p:EnableCompressionInSingleFile=true`（WPF 官方不支持 PublishTrimmed 裁剪，
  63MB 就是单文件自包含的下限区间）
- Everything.dll 嵌入沿用既有 csproj 设置；实测自解压目录为
  `%LOCALAPPDATA%\Temp\.net\MyLauncher\<hash>\`（此前文档误写为 `%LOCALAPPDATA%\.net`，已修正）
- `dist/` 加入 .gitignore（63MB 构建产物不入库）

### 本机网络现实（耗时最长的部分，记录在此避免重复踩）

自包含构建要向 NuGet 下载 win-x64 运行时包，本机网络三种姿势全军覆没，最终解法如下：

1. 直连 nuget.org → TLS 不通（curl exit 35）
2. 经本地代理 127.0.0.1:7890 走 NuGet → 连接能建立，但 **~40MB+ 的包传输到尾部被掐断**
   → 解压报 `参数错误`/`Central Directory corrupt`（两次复现，非偶发）
3. 微软 dnceng 镜像（pkgs.dev.azure.com）直连 → 小包（aspnetcore 40MB）成功，
   大包同样被中断（`SSL connection EOF`）
4. **最终方案**：`curl -x 代理 -C - 循环重试` 手动下载 nupkg 到 `%USERPROFILE%\nuget-local`
   （断点续传对掐断免疫；zip 用 tar -tf 验完整性），发布时
   `-p:RestoreSources=<本地源>`。两包 36MB+37MB 均一次通过。

以上引导过程已写入 publish.ps1 头部注释；升级 .NET SDK 补丁版本时按新版本号重新引导。
（网络正常的机器无此问题，直接 `--self-contained true` 即可。）

另一坑：Windows PowerShell 5.1 读**无 BOM UTF-8** 脚本按 GBK 解码，中文注释字节流错位可致
伪语法错误（`表达式或意外的标记"}"`，报错行号还是错的）。两个 tools 脚本均已补 BOM。

## 实测

| 项 | 结果 |
|---|---|
| dist 体积 | 62.9MB，v1.3.0，单文件 |
| dist 独立运行 | 换掉常驻实例后启动：托盘/搜索窗/浅色主题（config 加载）/应用索引/图标全部正常 |
| Everything.dll 自解压 | `Temp\.net\MyLauncher\<hash>\Everything.dll` 生成 ✓ |
| publish 产物 | 0.4MB 重建不受影响；日常实例已恢复（桌面副本） |

### 给朋友的说明（README 已写）

- 应用搜索开箱即用；文件搜索需对方自行安装并常驻 Everything（免费），未装时应用搜索不受影响
- 首次文件搜索时自解压 Everything.dll（一次性，无感）

## 遗留

- dist 与 publish 是两个独立产物，日常发朋友用 `dist\MyLauncher.exe`；不要拿 0.4MB 的
  publish 版发人（就是这次问题的来源）。
