; WaveSketch - Windows installer (NSIS / Modern UI 2)
; Build with installer\build_setup.cmd

Unicode true
SetCompressor /SOLID lzma
SetCompressorDictSize 32

!include "MUI2.nsh"
!include "x64.nsh"

!define APPNAME      "WaveSketch"
!define APPVERSION   "1.0.0"
!define PUBLISHER    "Seater Saturn"
!define BUNDLE       "WaveSketch.vst3"
!define STAGEDIR     "D:\work\WaveSketch\build\WaveSketch_artefacts\Release\VST3"
!define LICFILE      "D:\work\WaveSketch\LICENSE"
!define REGKEY       "Software\Microsoft\Windows\CurrentVersion\Uninstall\WaveSketch"

Name "${APPNAME} ${APPVERSION}"
Caption "${APPNAME} ${APPVERSION} Setup"
BrandingText "${PUBLISHER}"
OutFile "D:\work\WaveSketch\dist\WaveSketch-Setup.exe"
InstallDir "$COMMONFILES64\VST3"
InstallDirRegKey HKLM "Software\${PUBLISHER}\WaveSketch" "InstallDir"
RequestExecutionLevel admin
ShowInstDetails show
ShowUninstDetails show
XPStyle on

VIProductVersion "1.0.0.0"
VIAddVersionKey /LANG=1033 "ProductName"     "${APPNAME}"
VIAddVersionKey /LANG=1033 "CompanyName"     "${PUBLISHER}"
VIAddVersionKey /LANG=1033 "FileDescription" "${APPNAME} ${APPVERSION} Setup"
VIAddVersionKey /LANG=1033 "FileVersion"     "1.0.0.0"
VIAddVersionKey /LANG=1033 "LegalCopyright"  "AGPL-3.0 - Seater Saturn"
VIAddVersionKey /LANG=1033 "Comments"        "Drawable wavetable synthesizer, VST3 64-bit"

!define MUI_ABORTWARNING
!define MUI_ICON   "${NSISDIR}\Contrib\Graphics\Icons\modern-install.ico"
!define MUI_UNICON "${NSISDIR}\Contrib\Graphics\Icons\modern-uninstall.ico"
!define MUI_HEADERIMAGE
!define MUI_HEADERIMAGE_RIGHT
!define MUI_FINISHPAGE_SHOWREADME ""
!define MUI_FINISHPAGE_SHOWREADME_TEXT "Open the WaveSketch project page"
!define MUI_FINISHPAGE_SHOWREADME_FUNCTION OpenProjectPage
!define MUI_FINISHPAGE_LINK "github.com/SeatrrrSaturn/WaveSketch"
!define MUI_FINISHPAGE_LINK_LOCATION "https://github.com/SeatrrrSaturn/WaveSketch"

; ---- pages --------------------------------------------------------------
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "${LICFILE}"
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "SimpChinese"

Function OpenProjectPage
  ExecShell "open" "https://github.com/SeatrrrSaturn/WaveSketch"
FunctionEnd

; ---- install ------------------------------------------------------------
Section "!WaveSketch VST3" SEC_MAIN
  SectionIn RO

  SetOutPath "$INSTDIR\${BUNDLE}\Contents\x86_64-win"
  File "${STAGEDIR}\${BUNDLE}\Contents\x86_64-win\${BUNDLE}"

  SetOutPath "$INSTDIR\${BUNDLE}\Contents"
  WriteUninstaller "$INSTDIR\${BUNDLE}\Contents\uninstall.exe"

  WriteRegStr HKLM "Software\${PUBLISHER}\WaveSketch" "InstallDir" "$INSTDIR"
  WriteRegStr HKLM "Software\${PUBLISHER}\WaveSketch" "Version" "${APPVERSION}"

  WriteRegStr   HKLM "${REGKEY}" "DisplayName"     "${APPNAME} (VST3)"
  WriteRegStr   HKLM "${REGKEY}" "Publisher"       "${PUBLISHER}"
  WriteRegStr   HKLM "${REGKEY}" "DisplayVersion"  "${APPVERSION}"
  WriteRegStr   HKLM "${REGKEY}" "InstallLocation" "$INSTDIR\${BUNDLE}"
  WriteRegStr   HKLM "${REGKEY}" "DisplayIcon"     "$INSTDIR\${BUNDLE}\Contents\uninstall.exe"
  WriteRegStr   HKLM "${REGKEY}" "UninstallString" '"$INSTDIR\${BUNDLE}\Contents\uninstall.exe"'
  WriteRegStr   HKLM "${REGKEY}" "QuietUninstallString" '"$INSTDIR\${BUNDLE}\Contents\uninstall.exe" /S'
  WriteRegDWORD HKLM "${REGKEY}" "NoModify" 1
  WriteRegDWORD HKLM "${REGKEY}" "NoRepair" 1
SectionEnd

; ---- uninstall ----------------------------------------------------------
Section "Uninstall"
  RMDir /r "$INSTDIR\${BUNDLE}"

  DeleteRegKey HKLM "${REGKEY}"
  DeleteRegKey HKLM "Software\${PUBLISHER}\WaveSketch"
SectionEnd
