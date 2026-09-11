# 双产物发布：
#   publish\  框架依赖单文件（自用，依赖本机已装 .NET 8 Desktop Runtime，体积最小）
#   dist\     自包含单文件（发朋友，零安装双击即用；EnableCompressionInSingleFile 压缩体积）
#
# 运行时包引导（一次性，已就位）：
#   本机对 nuget.org / Azure DevOps 的大文件 TLS 传输会被中断，须 curl 断点续传经本地代理下载
#   nupkg 到本地源 %USERPROFILE%\nuget-local（curl -x http://127.0.0.1:7890 -C - 循环重试）：
#     microsoft.netcore.app.runtime.win-x64        8.0.31
#     microsoft.windowsdesktop.app.runtime.win-x64 8.0.31
#   （microsoft.aspnetcore.app.runtime.win-x64 8.0.31 已在全局包缓存，经 Azure DevOps 镜像取得）
#   升级 .NET SDK 补丁版本导致要求新运行时包时，需按新版本号重新引导。
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$proj = Join-Path $root 'src\Launcher\Launcher.csproj'
$feed = Join-Path $env:USERPROFILE 'nuget-local'

Write-Host '== [1/2] publish\（框架依赖，自用）=='
dotnet publish $proj -c Release -r win-x64 --self-contained false `
  -p:PublishSingleFile=true `
  -o (Join-Path $root 'publish')
if ($LASTEXITCODE -ne 0) { throw 'publish (framework-dependent) failed' }

Write-Host '== [2/2] dist\（自包含，分发）=='
dotnet publish $proj -c Release -r win-x64 --self-contained true `
  -p:PublishSingleFile=true -p:EnableCompressionInSingleFile=true `
  -p:RestoreSources=$feed `
  -o (Join-Path $root 'dist')
if ($LASTEXITCODE -ne 0) { throw 'publish (self-contained) failed' }

foreach ($d in 'publish', 'dist') {
  $exe = Join-Path $root "$d\MyLauncher.exe"
  $i = Get-Item $exe
  Write-Host ("{0,-8} {1,8:N1} MB   v{2}" -f $d, ($i.Length / 1MB), $i.VersionInfo.FileVersion)
}
