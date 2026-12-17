; MewPaw v0.1.0 Windows installer (NSIS, MUI2).
; Branding: Midnight #0D1117 / Electric Violet #8B5CF6 / Cloud #F3F4F6,
; same paw-shield logo and sounds as the app. Per-user install, no
; admin rights needed. Unsigned unless CI signing secrets ran.
Unicode True
!include "MUI2.nsh"

!define APPNAME "MewPaw"
!define VERSION "0.1.0"
!define PUBLISHER "Mewlith"

Name "${APPNAME} ${VERSION}"
OutFile "MewPaw-Setup-${VERSION}-Windows-x64.exe"
InstallDir "$LOCALAPPDATA\Programs\MewPaw"
InstallDirRegKey HKCU "Software\Mewlith\MewPaw" "InstallDir"
RequestExecutionLevel user
SetCompressor /SOLID lzma
BrandingText "MewPaw by Mewlith - Browse safe. Stay private."

!define MUI_ICON "mewpaw.ico"
!define MUI_UNICON "mewpaw.ico"
!define MUI_HEADERIMAGE
!define MUI_HEADERIMAGE_BITMAP "header.bmp"
!define MUI_WELCOMEFINISHPAGE_BITMAP "welcome.bmp"
!define MUI_ABORTWARNING

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "..\..\LICENSE"
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_RUN "$INSTDIR\mewpaw.exe"
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

VIProductVersion "0.1.0.0"
VIAddVersionKey "ProductName" "MewPaw"
VIAddVersionKey "CompanyName" "Mewlith"
VIAddVersionKey "FileDescription" "MewPaw - privacy-first browser by Mewlith"
VIAddVersionKey "FileVersion" "0.1.0.0"

Section "MewPaw" SecMain
  SetOutPath "$INSTDIR"
  ; Payload staged by CI into packaging\windows\stage (app, engine,
  ; shell pages, logo, sounds, lists, licences).
  File /r "stage\*.*"
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  WriteRegStr HKCU "Software\Mewlith\MewPaw" "InstallDir" "$INSTDIR"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\MewPaw" \
    "DisplayName" "MewPaw ${VERSION}"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\MewPaw" \
    "DisplayVersion" "${VERSION}"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\MewPaw" \
    "Publisher" "${PUBLISHER}"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\MewPaw" \
    "UninstallString" "$INSTDIR\Uninstall.exe"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\MewPaw" \
    "DisplayIcon" "$INSTDIR\mewpaw.exe"
  CreateDirectory "$SMPROGRAMS\MewPaw"
  CreateShortcut "$SMPROGRAMS\MewPaw\MewPaw.lnk" "$INSTDIR\mewpaw.exe" "" "$INSTDIR\mewpaw.exe"
  CreateShortcut "$SMPROGRAMS\MewPaw\Uninstall MewPaw.lnk" "$INSTDIR\Uninstall.exe"
  CreateShortcut "$DESKTOP\MewPaw.lnk" "$INSTDIR\mewpaw.exe" "" "$INSTDIR\mewpaw.exe"
SectionEnd

Section "Uninstall"
  RMDir /r "$INSTDIR"
  Delete "$SMPROGRAMS\MewPaw\MewPaw.lnk"
  Delete "$SMPROGRAMS\MewPaw\Uninstall MewPaw.lnk"
  RMDir "$SMPROGRAMS\MewPaw"
  Delete "$DESKTOP\MewPaw.lnk"
  DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\MewPaw"
  DeleteRegKey HKCU "Software\Mewlith\MewPaw"
  ; User data (vault, settings) is deliberately NOT deleted.
SectionEnd
