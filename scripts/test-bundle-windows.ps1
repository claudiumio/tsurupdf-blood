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

$Shortcut = Join-Path ([Environment]::GetFolderPath("Programs")) "TsuruPDF Blood.lnk"
$UninstallKey = "HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\TsuruPDF Blood"
if (Test-Path $UninstallKey) { throw "TsuruPDF Blood is already installed (HKCU uninstall entry present); refusing to overwrite it" }
if (Test-Path $Shortcut) { throw "TsuruPDF Blood shortcut already exists: $Shortcut" }

$Tmp = if ($env:RUNNER_TEMP) { $env:RUNNER_TEMP } else { [System.IO.Path]::GetTempPath() }
$InstallDir = Join-Path $Tmp ("tsuro-install-" + [guid]::NewGuid().ToString())
$Installed = $false
try {
  $install = Start-Process -FilePath $Installer -ArgumentList @("/S", "/D=$InstallDir") -Wait -PassThru
  if ($install.ExitCode -ne 0) { throw "installer exited $($install.ExitCode)" }
  $Installed = $true
  foreach ($rel in @("tsuro-app.exe", "Uninstall.exe", "VERSION", "LICENSE", "THIRD_PARTY_NOTICES.md", "licenses\BLOOD-MIT.txt", "licenses\WGPU-NATIVE-MIT.txt", "licenses\WGPU-NATIVE-APACHE.txt", "assets\fonts\Inter-Regular.ttf", "assets\icons\ori\catalog.tsv", "samples\guia-folio.pdf")) {
    if (-not (Test-Path (Join-Path $InstallDir $rel))) { throw "missing installed file: $rel" }
  }
  $installed = (Get-Content (Join-Path $InstallDir "VERSION") -Raw).Trim()
  if ($installed -ne $Version) { throw "installed VERSION '$installed' != '$Version'" }

  $openKey = "HKCU:\Software\Classes\TsuruPDF.pdf\shell\open\command"
  if (-not (Test-Path $openKey)) { throw "installer did not register the PDF handler" }
  $command = (Get-ItemProperty $openKey).'(default)'
  $expected = '"' + (Join-Path $InstallDir "tsuro-app.exe") + '" "%1"'
  if ($command -ne $expected) { throw "unexpected open command: $command" }
  $openWith = "HKCU:\Software\Classes\.pdf\OpenWithProgids"
  if (-not (Test-Path $openWith) -or -not ((Get-Item $openWith).GetValueNames() -contains "TsuruPDF.pdf")) {
    throw "installer did not register TsuruPDF.pdf in OpenWithProgids"
  }
  $caps = "HKCU:\Software\TsuruPDF Blood\Capabilities"
  if (-not (Test-Path $caps)) { throw "installer did not register the app capabilities" }
  $cap = Get-ItemProperty $caps
  if ($cap.ApplicationName -ne "TsuruPDF Blood") { throw "unexpected capabilities ApplicationName" }
  if ($cap.ApplicationDescription -ne "PDF reader") { throw "unexpected capabilities ApplicationDescription" }
  $fileAssoc = "HKCU:\Software\TsuruPDF Blood\Capabilities\FileAssociations"
  if (-not (Test-Path $fileAssoc)) { throw "installer did not register the .pdf file association" }
  if ((Get-ItemProperty $fileAssoc).'.pdf' -ne "TsuruPDF.pdf") { throw "unexpected .pdf file association" }
  $registered = "HKCU:\Software\RegisteredApplications"
  if (-not (Test-Path $registered)) { throw "installer did not register the app in RegisteredApplications" }
  $capPath = (Get-ItemProperty $registered).'TsuruPDF Blood'
  if ($capPath -ne 'Software\TsuruPDF Blood\Capabilities') { throw "unexpected RegisteredApplications entry: $capPath" }
  Write-Host "ok pdf association entries"
  # A file association starts the app outside its install directory.
  $check = Start-Process -FilePath (Join-Path $InstallDir "tsuro-app.exe") -ArgumentList "--check-assets" -WorkingDirectory $Tmp -Wait -PassThru
  if ($check.ExitCode -ne 0) { throw "app cannot find its assets from another directory (code $($check.ExitCode))" }
  Write-Host "ok pdf handler"

  $argPdf = Join-Path $Tmp ("argumento-" + [guid]::NewGuid().ToString() + ".pdf")
  $argName = Split-Path -Leaf $argPdf
  Copy-Item (Join-Path $InstallDir "samples\guia-folio.pdf") $argPdf
  $app = Start-Process -FilePath (Join-Path $InstallDir "tsuro-app.exe") -ArgumentList "`"$argPdf`"" -WorkingDirectory $InstallDir -PassThru
  try {
    $window = $false
    for ($i = 0; $i -lt 80; $i++) {
      Start-Sleep -Milliseconds 250
      $app.Refresh()
      if ($app.HasExited) { throw "installed app exited during startup (code $($app.ExitCode))" }
      if ($app.MainWindowHandle -ne 0) { $window = $true; break }
    }
    if (-not $window) { throw "installed app did not open a window within 20s" }
    # The title mirrors the loaded file; a unique copied name proves the argument
    # was opened instead of the sample or the restored session.
    $titled = $false
    for ($i = 0; $i -lt 40; $i++) {
      $app.Refresh()
      if ($app.HasExited) { throw "installed app exited while opening $argName (code $($app.ExitCode))" }
      $title = $app.MainWindowTitle
      if ($title -and $title.Contains($argName)) { $titled = $true; break }
      Start-Sleep -Milliseconds 250
    }
    if (-not $titled) { throw "app did not load the PDF passed as argument ($argName); window title: '$($app.MainWindowTitle)'" }
    Write-Host "ok app window and argument"
  } finally {
    $app.Refresh()
    if (-not $app.HasExited) {
      $app.CloseMainWindow() | Out-Null
      if (-not $app.WaitForExit(5000)) { $app.Kill(); $app.WaitForExit(5000) | Out-Null }
    }
    Remove-Item $argPdf -Force -ErrorAction SilentlyContinue
  }

  $assetsKeep = Join-Path $InstallDir "assets\user-keep.txt"
  $samplesKeep = Join-Path $InstallDir "samples\user-keep.txt"
  Set-Content -Path $assetsKeep -Value "keep" -Encoding Ascii
  Set-Content -Path $samplesKeep -Value "keep" -Encoding Ascii

  $uninstall = Start-Process -FilePath (Join-Path $InstallDir "Uninstall.exe") -ArgumentList "/S" -Wait -PassThru
  if ($uninstall.ExitCode -ne 0) { throw "uninstaller exited $($uninstall.ExitCode)" }
  $Installed = $false
  $gone = $false
  for ($i = 0; $i -lt 60; $i++) {
    if (-not (Test-Path (Join-Path $InstallDir "tsuro-app.exe"))) { $gone = $true; break }
    Start-Sleep -Milliseconds 500
  }
  if (-not $gone) { throw "uninstaller left tsuro-app.exe behind" }
  if (-not (Test-Path $assetsKeep)) { throw "uninstaller deleted a user file in assets" }
  if (-not (Test-Path $samplesKeep)) { throw "uninstaller deleted a user file in samples" }
  if (Test-Path $Shortcut) { throw "uninstaller left the Start Menu shortcut" }
  if (Test-Path $UninstallKey) { throw "uninstaller left the HKCU uninstall entry" }
  if (Test-Path "HKCU:\Software\Classes\TsuruPDF.pdf") { throw "uninstaller left the PDF handler" }
  if (Test-Path "HKCU:\Software\TsuruPDF Blood") { throw "uninstaller left the app capabilities" }
  $openWith = "HKCU:\Software\Classes\.pdf\OpenWithProgids"
  if ((Test-Path $openWith) -and ((Get-Item $openWith).GetValueNames() -contains "TsuruPDF.pdf")) {
    throw "uninstaller left TsuruPDF.pdf in OpenWithProgids"
  }
  $registered = "HKCU:\Software\RegisteredApplications"
  if ((Test-Path $registered) -and ((Get-Item $registered).GetValueNames() -contains "TsuruPDF Blood")) {
    throw "uninstaller left the RegisteredApplications entry"
  }
  Write-Host "ok installer $Version"
} finally {
  if ($Installed -and (Test-Path (Join-Path $InstallDir "Uninstall.exe"))) {
    $cleanup = Start-Process -FilePath (Join-Path $InstallDir "Uninstall.exe") -ArgumentList "/S" -Wait -PassThru
    if ($cleanup.ExitCode -ne 0) { Write-Warning "cleanup uninstaller exited $($cleanup.ExitCode)" }
  }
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
