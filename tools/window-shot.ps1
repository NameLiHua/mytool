# 按进程精确截取其可见顶层窗口（PrintWindow，无背景渗入）
# 用法：window-shot.ps1 -Out <路径.png> [-ProcName MyLauncher] [-Title <标题包含>]
param(
  [Parameter(Mandatory=$true)][string]$Out,
  [string]$ProcName = 'MyLauncher',
  [string]$Title = ''
)
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System;
using System.Runtime.InteropServices;
using System.Text;
public static class WinShot {
  public delegate bool EnumWindowsProc(IntPtr hWnd, IntPtr lParam);
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumWindowsProc cb, IntPtr lParam);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint procId);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint flags);
  [DllImport("user32.dll")] public static extern int GetWindowText(IntPtr h, StringBuilder sb, int max);
  public struct RECT { public int Left, Top, Right, Bottom; }
}
"@

$procs = Get-Process -Name $ProcName -ErrorAction SilentlyContinue
if (-not $procs) { throw "process $ProcName not found" }
$pids = @($procs | ForEach-Object { $_.Id })

$script:hwnd = [IntPtr]::Zero
$script:bestArea = 0
$cb = [WinShot+EnumWindowsProc]{
  param($h, $l)
  $procId = 0
  [WinShot]::GetWindowThreadProcessId($h, [ref]$procId) | Out-Null
  if (-not $pids.Contains([int]$procId)) { return $true }
  if (-not [WinShot]::IsWindowVisible($h)) { return $true }
  if ($Title) {
    $sb = New-Object System.Text.StringBuilder 256
    [WinShot]::GetWindowText($h, $sb, 256) | Out-Null
    if (-not $sb.ToString().Contains($Title)) { return $true }
  }
  $r = New-Object WinShot+RECT
  [WinShot]::GetWindowRect($h, [ref]$r) | Out-Null
  $area = ($r.Right - $r.Left) * ($r.Bottom - $r.Top)
  if ($area -gt $script:bestArea) { $script:bestArea = $area; $script:hwnd = $h }
  return $true
}
[WinShot]::EnumWindows($cb, [IntPtr]::Zero) | Out-Null
if ($script:hwnd -eq [IntPtr]::Zero) { throw "no visible window found (title filter: '$Title')" }

$r = New-Object WinShot+RECT
[WinShot]::GetWindowRect($script:hwnd, [ref]$r) | Out-Null
$w = $r.Right - $r.Left; $h = $r.Bottom - $r.Top

$bmp = New-Object System.Drawing.Bitmap($w, $h)
$g = [System.Drawing.Graphics]::FromImage($bmp)
$hdc = $g.GetHdc()
# PW_RENDERFULLCONTENT(2)：含 DirectX 合成内容（WPF 必需）
[WinShot]::PrintWindow($script:hwnd, $hdc, 2) | Out-Null
$g.ReleaseHdc($hdc)
$g.Dispose()

$dir = Split-Path -Parent $Out
if (-not (Test-Path $dir)) { New-Item -ItemType Directory -Path $dir | Out-Null }
$bmp.Save($Out, [System.Drawing.Imaging.ImageFormat]::Png)
$bmp.Dispose()
Write-Output ("saved {0} ({1}x{2})" -f $Out, $w, $h)
