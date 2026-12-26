; MewPaw v0.2.2 Windows installer (NSIS, MUI2).
; Branding: Midnight #0D1117 / Electric Violet #8B5CF6 / Cloud #F3F4F6,
; same paw-shield logo and sounds as the app. Per-user install, no
; admin rights needed. Unsigned unless CI signing secrets ran.
Unicode True
!include "MUI2.nsh"
!include "nsDialogs.nsh"
!include "LogicLib.nsh"

!define APPNAME "MewPaw"
!define VERSION "0.2.2"
!define PUBLISHER "Yasin Mohammed Miah"

Name "${APPNAME} ${VERSION}"
OutFile "MewPaw-Setup-${VERSION}-Windows-x64.exe"
InstallDir "$LOCALAPPDATA\Programs\MewPaw"
InstallDirRegKey HKCU "Software\Mewlith\MewPaw" "InstallDir"
RequestExecutionLevel user
; zlib (not SOLID lzma): NSIS solid-LZMA stubs are a frequent
; Windows Defender heuristic trigger. CRC stays on so a truncated
; download cannot launch as a half-written installer.
SetCompressor zlib
CRCCheck on
ManifestDPIAware true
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
UninstPage custom un.BackupPage un.BackupPageLeave
UninstPage custom un.ComponentsPage un.ComponentsPageLeave
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

VIProductVersion "0.2.2.0"
VIAddVersionKey "ProductName" "MewPaw"
VIAddVersionKey "CompanyName" "Yasin Mohammed Miah"
VIAddVersionKey "FileDescription" "MewPaw - privacy-first browser by Mewlith"
VIAddVersionKey "FileVersion" "0.2.2.0"
VIAddVersionKey "LegalCopyright" "Copyright (c) 2026 Yasin Mohammed Miah"
VIAddVersionKey "Comments" "https://github.com/ymmiah/MewPaw"
VIAddVersionKey "InternalName" "MewPawSetup"
VIAddVersionKey "OriginalFilename" "MewPaw-Setup-${VERSION}-Windows-x64.exe"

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
  ; Default-browser registration (cleaned fully on uninstall).
  WriteRegStr HKCU "Software\Classes\MewPawHTML" "" "MewPaw Document"
  WriteRegStr HKCU "Software\Classes\MewPawHTML\DefaultIcon" "" "$INSTDIR\mewpaw.exe,0"
  WriteRegStr HKCU "Software\Classes\MewPawHTML\shell\open\command" "" '"$INSTDIR\mewpaw.exe" "%1"'
  WriteRegStr HKCU "Software\Mewlith\MewPaw\Capabilities" "ApplicationName" "MewPaw"
  WriteRegStr HKCU "Software\Mewlith\MewPaw\Capabilities" "ApplicationDescription" "Privacy-first browser by Mewlith"
  WriteRegStr HKCU "Software\Mewlith\MewPaw\Capabilities\URLAssociations" "http" "MewPawHTML"
  WriteRegStr HKCU "Software\Mewlith\MewPaw\Capabilities\URLAssociations" "https" "MewPawHTML"
  WriteRegStr HKCU "Software\RegisteredApplications" "MewPaw" "Software\\Mewlith\\MewPaw\\Capabilities"
  WriteRegStr HKCU "Software\Clients\StartMenuInternet\MewPaw\shell\open\command" "" '"$INSTDIR\mewpaw.exe"'
SectionEnd

Var UnBackup
Var UnEncrypted
Var UnPass
Var UnVaultPw
Var UnPin
Var UnBackupCtl
Var UnEncryptedCtl
Var UnPassCtl
Var UnVaultCtl
Var UnPinCtl
Var KeepEngine
Var KeepFilters
Var KeepShared
Var KeepEngineCtl
Var KeepFiltersCtl
Var KeepSharedCtl

Function un.BackupPage
  nsDialogs::Create 1018
  Pop $0
  ${NSD_CreateLabel} 0 0 100% 36u "Before MewPaw is removed: back up first? The backup imports into any Chromium browser (bookmarks.html + passwords.csv + history/settings). Everything else - program, data, cache, containers, vault, shortcuts, registry - is removed, nothing left behind."
  Pop $0
  ${NSD_CreateCheckbox} 0 40u 100% 12u "Back up to Desktop\MewPaw-backup first"
  Pop $UnBackupCtl
  ${NSD_Check} $UnBackupCtl
  ${NSD_CreateCheckbox} 0 54u 100% 12u "Encrypt backup (single .mewpawbackup file)"
  Pop $UnEncryptedCtl
  ${NSD_CreateLabel} 0 70u 40% 12u "Backup passphrase:"
  Pop $0
  ${NSD_CreatePassword} 42% 68u 58% 12u ""
  Pop $UnPassCtl
  ${NSD_CreateLabel} 0 84u 40% 12u "Vault password (for passwords.csv):"
  Pop $0
  ${NSD_CreatePassword} 42% 82u 58% 12u ""
  Pop $UnVaultCtl
  ${NSD_CreateLabel} 0 100u 40% 12u "Uninstall PIN (if you set one):"
  Pop $0
  ${NSD_CreatePassword} 42% 98u 58% 12u ""
  Pop $UnPinCtl
  ${NSD_CreateLabel} 0 116u 100% 24u "passwords.csv is plain text - import it, then delete it. Leave vault password blank to skip CSV (encrypted vault copy is still backed up)."
  Pop $0
  nsDialogs::Show
FunctionEnd

Function un.BackupPageLeave
  ${NSD_GetState} $UnBackupCtl $UnBackup
  ${NSD_GetState} $UnEncryptedCtl $UnEncrypted
  ${NSD_GetText} $UnPassCtl $UnPass
  ${NSD_GetText} $UnVaultCtl $UnVaultPw
  ${NSD_GetText} $UnPinCtl $UnPin
  ; Helper verifies PIN (Argon2id hash) + writes backup. Secrets go
  ; in a temp config the helper deletes after reading - never on
  ; the command line.
  GetTempFileName $0
  FileOpen $1 $0 w
  FileWrite $1 "backup=$UnBackup$\nencrypted=$UnEncrypted$\n"
  FileWrite $1 "dest=$DESKTOP\MewPaw-backup$\n"
  FileWrite $1 "pin=$UnPin$\npassphrase=$UnPass$\n"
  FileWrite $1 "vault_password=$UnVaultPw$\n"
  ${If} $UnVaultPw != ""
    FileWrite $1 "include_passwords=1$\n"
  ${EndIf}
  FileClose $1
  ExecWait '"$INSTDIR\mewpaw.exe" --uninstall-prepare="$0"' $2
  Delete $0
  ${If} $2 == 3
    MessageBox MB_OK|MB_ICONSTOP "Wrong uninstall PIN. Uninstall blocked - nothing was removed."
    Abort
  ${ElseIf} $2 != 0
    MessageBox MB_YESNO|MB_ICONEXCLAMATION "Backup failed. Uninstall anyway and lose bookmarks, history and vault?" IDYES done
    Abort
    done:
  ${EndIf}
FunctionEnd

Function un.ComponentsPage
  nsDialogs::Create 1018
  Pop $0
  ${NSD_CreateLabel} 0 0 100% 28u "Third-party components MewPaw installed - choose keep or remove for each. Kept bundled parts are copied to Desktop\MewPaw-kept-components."
  Pop $0
  ${NSD_CreateCheckbox} 0 32u 100% 12u "Keep Chromium engine (CEF, bundled - default remove)"
  Pop $KeepEngineCtl
  ${NSD_CreateLabel} 0 46u 100% 12u "libsodium crypto: linked into MewPaw, no separate files - nothing to keep/remove."
  Pop $0
  ${NSD_CreateCheckbox} 0 60u 100% 12u "Keep downloaded filter lists (default remove)"
  Pop $KeepFiltersCtl
  ${NSD_CreateCheckbox} 0 74u 100% 12u "Keep system shared libraries + Visual C++ runtime if present (shared/pre-existing - default keep)"
  Pop $KeepSharedCtl
  ${NSD_Check} $KeepSharedCtl
  ${NSD_CreateLabel} 0 90u 100% 28u "Shared OS parts are never removed by MewPaw, even if unticked - other apps need them. Unticking only records your choice; we tell you plainly instead of breaking your system."
  Pop $0
  nsDialogs::Show
FunctionEnd

Function un.ComponentsPageLeave
  ${NSD_GetState} $KeepEngineCtl $KeepEngine
  ${NSD_GetState} $KeepFiltersCtl $KeepFilters
  ${NSD_GetState} $KeepSharedCtl $KeepShared
  ${If} $KeepShared == 0
    MessageBox MB_OK|MB_ICONINFORMATION "Shared system components will NOT be removed - other apps need them. Everything MewPaw owns is still removed."
  ${EndIf}
FunctionEnd

Section "Uninstall"
  ; Close MewPaw so no file is locked.
  nsExec::ExecToLog 'taskkill /IM mewpaw.exe /F'
  Sleep 500
  ; Kept bundled components copied out before deletion.
  ${If} $KeepEngine == 1
    CreateDirectory "$DESKTOP\MewPaw-kept-components"
    CopyFiles /SILENT "$INSTDIR\libcef.dll" "$DESKTOP\MewPaw-kept-components"
    CopyFiles /SILENT "$INSTDIR\chrome_elf.dll" "$DESKTOP\MewPaw-kept-components"
    CopyFiles /SILENT "$INSTDIR\*.pak" "$DESKTOP\MewPaw-kept-components"
    CopyFiles /SILENT "$INSTDIR\icudtl.dat" "$DESKTOP\MewPaw-kept-components"
    CopyFiles /SILENT "$INSTDIR\locales\*.*" "$DESKTOP\MewPaw-kept-components\locales"
  ${EndIf}
  ${If} $KeepFilters == 1
    CreateDirectory "$DESKTOP\MewPaw-kept-components\filters"
    CopyFiles /SILENT "$LOCALAPPDATA\MewPaw\filters\*.*" "$DESKTOP\MewPaw-kept-components\filters"
  ${EndIf}
  RMDir /r "$INSTDIR"
  ; User data: settings, library, containers, vault, cache, filters.
  RMDir /r "$LOCALAPPDATA\MewPaw"
  RMDir /r "$APPDATA\MewPaw"
  Delete "$SMPROGRAMS\MewPaw\MewPaw.lnk"
  Delete "$SMPROGRAMS\MewPaw\Uninstall MewPaw.lnk"
  RMDir "$SMPROGRAMS\MewPaw"
  Delete "$DESKTOP\MewPaw.lnk"
  Delete "$QUICKLAUNCH\MewPaw.lnk"
  ; Registry: uninstall entry, app keys, default-browser handler.
  DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\MewPaw"
  DeleteRegKey HKCU "Software\Mewlith\MewPaw"
  DeleteRegKey HKCU "Software\Classes\MewPawHTML"
  DeleteRegValue HKCU "Software\RegisteredApplications" "MewPaw"
  DeleteRegKey HKCU "Software\Clients\StartMenuInternet\MewPaw"
  DeleteRegValue HKCU "Software\Microsoft\Windows\CurrentVersion\Run" "MewPaw"
  DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\App Paths\mewpaw.exe"
  ; If MewPaw was default browser, clear only our UserChoice so
  ; Windows asks for a new default instead of pointing at nothing.
  ReadRegStr $0 HKCU "Software\Microsoft\Windows\Shell\Associations\UrlAssociations\http\UserChoice" "ProgId"
  ${If} $0 == "MewPawHTML"
    DeleteRegKey HKCU "Software\Microsoft\Windows\Shell\Associations\UrlAssociations\http\UserChoice"
  ${EndIf}
  ReadRegStr $0 HKCU "Software\Microsoft\Windows\Shell\Associations\UrlAssociations\https\UserChoice" "ProgId"
  ${If} $0 == "MewPawHTML"
    DeleteRegKey HKCU "Software\Microsoft\Windows\Shell\Associations\UrlAssociations\https\UserChoice"
  ${EndIf}
  ; Verify zero left.
  StrCpy $3 ""
  IfFileExists "$INSTDIR\*.*" 0 +2
    StrCpy $3 "$3 $INSTDIR"
  IfFileExists "$LOCALAPPDATA\MewPaw\*.*" 0 +2
    StrCpy $3 "$3 $LOCALAPPDATA\MewPaw"
  IfFileExists "$APPDATA\MewPaw\*.*" 0 +2
    StrCpy $3 "$3 $APPDATA\MewPaw"
  ${If} $3 != ""
    MessageBox MB_OK|MB_ICONEXCLAMATION "Some MewPaw files could not be removed (in use?):$3$\nRestart and delete them, or run uninstall again."
  ${Else}
    DetailPrint "Verified: no MewPaw program, data, cache, containers or vault left."
  ${EndIf}
SectionEnd
