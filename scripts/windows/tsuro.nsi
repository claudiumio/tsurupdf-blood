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
  File "${SRC}\LICENSE"
  File "${SRC}\THIRD_PARTY_NOTICES.md"
  SetOutPath "$INSTDIR\assets"
  File /r "${SRC}\assets\*.*"
  SetOutPath "$INSTDIR\samples"
  File /r "${SRC}\samples\*.*"
  SetOutPath "$INSTDIR\licenses"
  File /r "${SRC}\licenses\*.*"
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
  ; PDF handler, per user. Windows still asks the person to choose the default.
  WriteRegStr HKCU "Software\Classes\TsuruPDF.pdf" "" "PDF"
  WriteRegStr HKCU "Software\Classes\TsuruPDF.pdf\DefaultIcon" "" "$INSTDIR\assets\brand\tsuru-blood-icon.ico"
  WriteRegStr HKCU "Software\Classes\TsuruPDF.pdf\shell\open\command" "" '"$INSTDIR\tsuro-app.exe" "%1"'
  WriteRegStr HKCU "Software\Classes\.pdf\OpenWithProgids" "TsuruPDF.pdf" ""
  WriteRegStr HKCU "Software\TsuruPDF Blood\Capabilities" "ApplicationName" "TsuruPDF Blood"
  WriteRegStr HKCU "Software\TsuruPDF Blood\Capabilities" "ApplicationDescription" "PDF reader"
  WriteRegStr HKCU "Software\TsuruPDF Blood\Capabilities\FileAssociations" ".pdf" "TsuruPDF.pdf"
  WriteRegStr HKCU "Software\RegisteredApplications" "TsuruPDF Blood" "Software\TsuruPDF Blood\Capabilities"
  System::Call 'shell32::SHChangeNotify(i 0x08000000, i 0, p 0, p 0)'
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
  RMDir "$INSTDIR\licenses"
  RMDir "$INSTDIR"
  DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\TsuruPDF Blood"
  DeleteRegValue HKCU "Software\RegisteredApplications" "TsuruPDF Blood"
  DeleteRegValue HKCU "Software\Classes\.pdf\OpenWithProgids" "TsuruPDF.pdf"
  DeleteRegKey HKCU "Software\Classes\TsuruPDF.pdf"
  DeleteRegKey HKCU "Software\TsuruPDF Blood"
  System::Call 'shell32::SHChangeNotify(i 0x08000000, i 0, p 0, p 0)'
SectionEnd
