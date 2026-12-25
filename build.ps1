$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
Set-Location -LiteralPath $root
& cmd.exe /c "build.bat"
if ($LASTEXITCODE -ne 0) {
    Write-Error "Build failed with exit code $LASTEXITCODE"
    exit $LASTEXITCODE
}
$exe = Join-Path $root 'dist\MyLauncher.exe'
if (-not (Test-Path -LiteralPath $exe)) {
    Write-Error "Build finished but dist\MyLauncher.exe was not produced"
    exit 1
}
$len = (Get-Item -LiteralPath $exe).Length
Write-Output ("Built: {0} ({1:N0} bytes, {2:N2} MB)" -f $exe, $len, ($len / 1MB))