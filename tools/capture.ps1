# 截取屏幕到 docs/images/：full 全屏 + 按 crop 参数裁剪
# 用法：capture.ps1 -Out <路径.png> [-X x -Y y -W w -H h]
param(
  [Parameter(Mandatory=$true)][string]$Out,
  [int]$X = -1, [int]$Y = -1, [int]$W = 0, [int]$H = 0
)
Add-Type -AssemblyName System.Drawing
Add-Type -AssemblyName System.Windows.Forms
$bounds = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
$bmp = New-Object System.Drawing.Bitmap($bounds.Width, $bounds.Height)
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.CopyFromScreen(0, 0, 0, 0, $bmp.Size)
$g.Dispose()

$dir = Split-Path -Parent $Out
if (-not (Test-Path $dir)) { New-Item -ItemType Directory -Path $dir | Out-Null }

if ($X -ge 0) {
  $crop = $bmp.Clone((New-Object System.Drawing.Rectangle($X, $Y, $W, $H)), $bmp.PixelFormat)
  $crop.Save($Out, [System.Drawing.Imaging.ImageFormat]::Png)
  $crop.Dispose()
  Write-Host "cropped $Out ($W x $H)"
} else {
  $bmp.Save($Out, [System.Drawing.Imaging.ImageFormat]::Png)
  Write-Host "full $Out ($($bounds.Width) x $($bounds.Height))"
}
$bmp.Dispose()
