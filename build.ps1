$ErrorActionPreference = "Stop"

$Root = Split-Path -Parent $MyInvocation.MyCommand.Path
$OutDir = Join-Path $Root "bin"
$Source = Join-Path $Root "theme_switcher.cpp"
$Exe = Join-Path $OutDir "ThemeSwitcher.exe"

New-Item -ItemType Directory -Force $OutDir | Out-Null

g++ `
  -std=c++17 `
  -municode `
  -mwindows `
  -O2 `
  -Wall `
  -Wextra `
  -Wno-cast-function-type `
  $Source `
  -o $Exe `
  -lshell32 `
  -luxtheme `
  -ldwmapi `
  -lgdi32 `
  -luser32 `
  -ladvapi32

if ($LASTEXITCODE -ne 0) {
  throw "Build failed with exit code $LASTEXITCODE"
}

Write-Host "Built $Exe"
