# Smoke-tests the Windows installer and the headless probe.
# Usage (PowerShell): powershell -ExecutionPolicy Bypass -File scripts/test-bundle-windows.ps1 [-Installer path]
param([string]$Installer = "")
$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
Set-Location $Root

$Manifest = Get-Content "$Root\app\package.blood" -Raw
if ($Manifest -notmatch '(?m)^\s*version:\s*"([^"]+)"') { throw "version not found in app/package.blood" }
$Version = $Matches[1]
if ([string]::IsNullOrWhiteSpace($Installer)) {
  $Installer = Join-Path $Root "dist\TsuruPDF-blood-$Version-x86_64-pc-windows-msvc-setup.exe"
}
if (-not (Test-Path $Installer)) { throw "installer not found: $Installer" }

$Tmp = if ($env:RUNNER_TEMP) { $env:RUNNER_TEMP } else { [System.IO.Path]::GetTempPath() }
$InstallDir = Join-Path $Tmp ("tsuro-install-" + [guid]::NewGuid().ToString())
try {
  $install = Start-Process -FilePath $Installer -ArgumentList @("/S", "/D=$InstallDir") -Wait -PassThru
  if ($install.ExitCode -ne 0) { throw "installer exited $($install.ExitCode)" }
  foreach ($rel in @("tsuro-app.exe", "Uninstall.exe", "VERSION", "assets\fonts\Inter-Regular.ttf", "assets\icons\ori\catalog.tsv", "samples\guia-folio.pdf")) {
    if (-not (Test-Path (Join-Path $InstallDir $rel))) { throw "missing installed file: $rel" }
  }
  $installed = (Get-Content (Join-Path $InstallDir "VERSION") -Raw).Trim()
  if ($installed -ne $Version) { throw "installed VERSION '$installed' != '$Version'" }

  $uninstall = Start-Process -FilePath (Join-Path $InstallDir "Uninstall.exe") -ArgumentList "/S" -Wait -PassThru
  if ($uninstall.ExitCode -ne 0) { throw "uninstaller exited $($uninstall.ExitCode)" }
  $gone = $false
  for ($i = 0; $i -lt 60; $i++) {
    if (-not (Test-Path (Join-Path $InstallDir "tsuro-app.exe"))) { $gone = $true; break }
    Start-Sleep -Milliseconds 500
  }
  if (-not $gone) { throw "uninstaller left tsuro-app.exe behind" }
  Write-Host "ok installer $Version"
} finally {
  Remove-Item $InstallDir -Recurse -Force -ErrorAction SilentlyContinue
}

$Probe = Join-Path $Tmp ("probe-" + [guid]::NewGuid().ToString() + ".exe")
$Png = Join-Path $Tmp ("guia-" + [guid]::NewGuid().ToString() + ".png")
try {
  & blood build probe -o $Probe
  if ($LASTEXITCODE -ne 0) { throw "blood build probe failed" }
  $text = & $Probe (Join-Path $Root "samples\guia-folio.pdf") --text 0
  if ($LASTEXITCODE -ne 0) { throw "probe --text failed" }
  if (-not (($text -join "`n").Contains("FOLIO"))) { throw "unexpected probe text" }
  & $Probe (Join-Path $Root "samples\guia-folio.pdf") $Png 0 0.5
  if ($LASTEXITCODE -ne 0) { throw "probe render failed" }
  if ((Get-Item $Png).Length -lt 1000) { throw "probe png too small" }
  Write-Host "ok probe.exe"
} finally {
  Remove-Item $Probe, $Png -Force -ErrorAction SilentlyContinue
}
