Unicode true
; TsuruPDF Blood — per-user NSIS installer (no admin).
; Silent: setup.exe /S [/D=C:\path]
; Build: makensis /DVERSION=0.1.0 /DSRC=dist\windows /DOUT=dist\TsuruPDF-blood-0.1.0-x86_64-pc-windows-msvc-setup.exe scripts\windows\tsuro.nsi

!ifndef VERSION
  !define VERSION "0.1.0"
!endif
!ifndef SRC
  !define SRC "..\..\dist\windows"
!endif
!ifndef OUT
  !define OUT "dist\TsuruPDF-blood-${VERSION}-x86_64-pc-windows-msvc-setup.exe"
!endif

Name "TsuruPDF Blood ${VERSION}"
OutFile "${OUT}"
InstallDir "$LOCALAPPDATA\Programs\TsuruPDF Blood"
Icon "${SRC}\assets\brand\tsuru-blood-icon.ico"
!define MUI_ICON "${SRC}\assets\brand\tsuru-blood-icon.ico"
!define MUI_UNICON "${SRC}\assets\brand\tsuru-blood-icon.ico"
RequestExecutionLevel user
SetCompressor /SOLID lzma
AllowRootDirInstall false

!include "MUI2.nsh"
!define MUI_ABORTWARNING
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "PortugueseBR"
!insertmacro MUI_LANGUAGE "English"

Section "TsuruPDF Blood" SecApp
  SetOutPath "$INSTDIR"
  File "${SRC}\tsuro-app.exe"
  File "${SRC}\VERSION"
  SetOutPath "$INSTDIR\assets"
  File /r "${SRC}\assets\*.*"
  SetOutPath "$INSTDIR\samples"
  File /r "${SRC}\samples\*.*"
  SetOutPath "$INSTDIR"
  CreateDirectory "$SMPROGRAMS"
  CreateShortCut "$SMPROGRAMS\TsuruPDF Blood.lnk" "$INSTDIR\tsuro-app.exe" "" "$INSTDIR\assets\brand\tsuru-blood-icon.ico"
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\TsuruPDF Blood" "DisplayName" "TsuruPDF Blood"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\TsuruPDF Blood" "DisplayVersion" "${VERSION}"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\TsuruPDF Blood" "Publisher" "TsuruPDF"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\TsuruPDF Blood" "InstallLocation" "$INSTDIR"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\TsuruPDF Blood" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\TsuruPDF Blood" "DisplayIcon" "$INSTDIR\assets\brand\tsuru-blood-icon.ico"
SectionEnd

Section "Uninstall"
  Delete "$SMPROGRAMS\TsuruPDF Blood.lnk"
  Delete "$INSTDIR\Uninstall.exe"
  !include "${SRC}\uninstall-files.nsh"
  RMDir "$INSTDIR\assets\brand"
  RMDir "$INSTDIR\assets\icons\ori"
  RMDir "$INSTDIR\assets\icons"
  RMDir "$INSTDIR\assets\fonts"
  RMDir "$INSTDIR\assets"
  RMDir "$INSTDIR\samples"
  RMDir "$INSTDIR"
  DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\TsuruPDF Blood"
SectionEnd
