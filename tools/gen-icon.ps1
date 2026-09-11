# 生成 src/Launcher/assets/app.ico —— 复刻 TrayIcon.GenerateIcon 的设计（蓝色渐变圆角方块 + 白色 M），
# 输出 16~256 共 7 个尺寸，PNG 载荷打包为 Vista+ ICO 格式。无需美术素材，可随时重跑。
param([string]$OutPath = "")
if (-not $OutPath) { $OutPath = Join-Path $PSScriptRoot "..\src\Launcher\assets\app.ico" }

Add-Type -AssemblyName System.Drawing

$sizes = 16, 24, 32, 48, 64, 128, 256
$pngs = @()

foreach ($s in $sizes) {
  $bmp = New-Object System.Drawing.Bitmap $s, $s
  $g = [System.Drawing.Graphics]::FromImage($bmp)
  $g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
  $g.TextRenderingHint = [System.Drawing.Text.TextRenderingHint]::AntiAliasGridFit

  # TrayIcon 32px 基准设计按比例缩放：边距 2、圆角半径 5、字号 15、下移 1
  $m = [Math]::Round($s * 2.0 / 32)
  $r = [Math]::Round($s * 5.0 / 32)
  $d = $r * 2
  $x0 = $m; $y0 = $m
  $w = $s - 2 * $m; $h = $s - 2 * $m

  $bg = New-Object System.Drawing.Drawing2D.LinearGradientBrush(
    (New-Object System.Drawing.Rectangle 0, 0, $s, $s),
    [System.Drawing.Color]::FromArgb(0x5B, 0x8D, 0xEF),
    [System.Drawing.Color]::FromArgb(0x2D, 0x5B, 0xFF), 45.0)

  $path = New-Object System.Drawing.Drawing2D.GraphicsPath
  $path.AddArc($x0, $y0, $d, $d, 180, 90)
  $path.AddArc($x0 + $w - $d, $y0, $d, $d, 270, 90)
  $path.AddArc($x0 + $w - $d, $y0 + $h - $d, $d, $d, 0, 90)
  $path.AddArc($x0, $y0 + $h - $d, $d, $d, 90, 90)
  $path.CloseFigure()
  $g.FillPath($bg, $path)

  $font = New-Object System.Drawing.Font("Segoe UI", [float]($s * 15.0 / 32), [System.Drawing.FontStyle]::Bold, [System.Drawing.GraphicsUnit]::Pixel)
  $ms = $g.MeasureString("M", $font)
  $brush = New-Object System.Drawing.SolidBrush([System.Drawing.Color]::White)
  $g.DrawString("M", $font, $brush, ($s - $ms.Width) / 2.0, ($s - $ms.Height) / 2.0 + [Math]::Round($s / 32.0))

  $stream = New-Object System.IO.MemoryStream
  $bmp.Save($stream, [System.Drawing.Imaging.ImageFormat]::Png)
  $pngs += , @($s, $stream.ToArray())
  $g.Dispose(); $bmp.Dispose(); $bg.Dispose(); $path.Dispose(); $font.Dispose(); $brush.Dispose(); $stream.Dispose()
}

$dir = Split-Path -Parent $OutPath
if (-not (Test-Path $dir)) { New-Item -ItemType Directory -Path $dir | Out-Null }

$fs = [System.IO.File]::Create($OutPath)
$bw = New-Object System.IO.BinaryWriter($fs)
$bw.Write([uint16]0); $bw.Write([uint16]1); $bw.Write([uint16]$pngs.Count)
$offset = 6 + 16 * $pngs.Count
foreach ($entry in $pngs) {
  $sz = $entry[0]; $data = $entry[1]
  $dim = if ($sz -eq 256) { 0 } else { $sz }   # 256 在 ICO 目录里记 0
  $bw.Write([byte]$dim); $bw.Write([byte]$dim)
  $bw.Write([byte]0); $bw.Write([byte]0)
  $bw.Write([uint16]1); $bw.Write([uint16]32)
  $bw.Write([uint32]$data.Length)
  $bw.Write([uint32]$offset)
  $offset += $data.Length
}
foreach ($entry in $pngs) { $bw.Write($entry[1]) }
$bw.Flush(); $bw.Close()
Write-Host "written: $OutPath ($((Get-Item $OutPath).Length) bytes, $($pngs.Count) sizes)"
