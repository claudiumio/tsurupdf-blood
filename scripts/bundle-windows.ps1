# Packs TsuruPDF Blood for Windows (NSIS CurrentUser).
# Usage (PowerShell): powershell -ExecutionPolicy Bypass -File scripts/bundle-windows.ps1
# Output: dist/TsuruPDF-blood-{version}-x86_64-pc-windows-msvc-setup.exe
$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
Set-Location $Root

$Manifest = Get-Content "$Root\app\package.blood" -Raw
if ($Manifest -notmatch '(?m)^\s*version:\s*"([^"]+)"') { throw "version not found in app/package.blood" }
$Version = $Matches[1]

$Blood = Get-Command blood -ErrorAction SilentlyContinue
if (-not $Blood) { throw "blood 0.0.22 not found on PATH" }

$WinDir = Join-Path $Root "dist\windows"
$Out = Join-Path $Root "dist\TsuruPDF-blood-$Version-x86_64-pc-windows-msvc-setup.exe"
New-Item -ItemType Directory -Force -Path (Join-Path $Root "dist") | Out-Null
Remove-Item $WinDir -Recurse -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force -Path $WinDir | Out-Null

& $Blood.Source build app -o (Join-Path $WinDir "tsuro-app.exe")
if ($LASTEXITCODE -ne 0) { throw "blood build app failed" }

New-Item -ItemType Directory -Force -Path (Join-Path $WinDir "assets") | Out-Null
New-Item -ItemType Directory -Force -Path (Join-Path $WinDir "samples") | Out-Null
Copy-Item (Join-Path $Root "assets\*") (Join-Path $WinDir "assets") -Recurse
Copy-Item (Join-Path $Root "samples\*") (Join-Path $WinDir "samples") -Recurse
Copy-Item (Join-Path $Root "LICENSE") (Join-Path $WinDir "LICENSE")
Copy-Item (Join-Path $Root "THIRD_PARTY_NOTICES.md") (Join-Path $WinDir "THIRD_PARTY_NOTICES.md")
Copy-Item (Join-Path $Root "licenses") (Join-Path $WinDir "licenses") -Recurse
[System.IO.File]::WriteAllText((Join-Path $WinDir "VERSION"), "$Version`n", [System.Text.UTF8Encoding]::new($false))

$UninstallList = Get-ChildItem -Path $WinDir -Recurse -File | Sort-Object FullName | ForEach-Object {
  $rel = $_.FullName.Substring($WinDir.Length + 1)
  'Delete "$INSTDIR\' + $rel + '"'
}
[System.IO.File]::WriteAllLines((Join-Path $WinDir "uninstall-files.nsh"), $UninstallList, [System.Text.UTF8Encoding]::new($false))

$Makensis = $null
foreach ($candidate in @(
  "${env:ProgramFiles(x86)}\NSIS\makensis.exe",
  "$env:ProgramFiles\NSIS\makensis.exe",
  "makensis"
)) {
  if ($candidate -eq "makensis") {
    $cmd = Get-Command makensis -ErrorAction SilentlyContinue
    if ($cmd) { $Makensis = $cmd.Source; break }
  } elseif (Test-Path $candidate) {
    $Makensis = $candidate
    break
  }
}
if (-not $Makensis) { throw "NSIS makensis not found (choco install nsis)" }

$Nsi = Join-Path $Root "scripts\windows\tsuro.nsi"
& $Makensis "/DVERSION=$Version" "/DSRC=$WinDir" "/DOUT=$Out" $Nsi
if ($LASTEXITCODE -ne 0) { throw "makensis failed" }
if (-not (Test-Path $Out)) { throw "installer not created: $Out" }
Write-Host "Built $Out"
