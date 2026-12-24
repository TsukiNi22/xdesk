; Edition:
;;  24/12/2026 by Tsukini
;
; File Name:
;;  xdesk.nsi
;
; File Description:
;;  Windows installer of xdesk (NSIS): the files of the bundle, Start menu, firewall of the private networks,
;;  start with Windows (optional), Add or remove programs, uninstaller
;;  makensis -DVERSION=x.y.z -DSOURCE=<bundle folder> -DFILES=<list.nsh> -DOUTFILE=<setup.exe> packaging/windows/xdesk.nsi

Unicode true
SetCompressor /SOLID lzma
SetCompressorDictSize 64

!ifndef VERSION
    !define VERSION "0.0.0"
!endif
!ifndef SOURCE
    !error "SOURCE (folder of the bundle: xdesk.exe and its dll) is required"
!endif
!ifndef FILES
    !error "FILES (what the uninstaller removes, written by scripts/bundle_windows.sh) is required"
!endif
!ifndef OUTFILE
    !define OUTFILE "xdesk-windows-x64-setup.exe"
!endif
!define PORT 47800 ; tls + websocket port of xdesk
!define DISCOVERY_PORT 47801 ; udp announces on the LAN
!define UNINSTALL_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\xdesk"

!include "MUI2.nsh"
!include "x64.nsh"
!include "FileFunc.nsh"

Name "xdesk ${VERSION}"
OutFile "${OUTFILE}"
InstallDir "$PROGRAMFILES64\xdesk"
RequestExecutionLevel admin
BrandingText "xdesk ${VERSION}"
VIProductVersion "${VERSION}.0"
VIAddVersionKey "ProductName" "xdesk"
VIAddVersionKey "ProductVersion" "${VERSION}"
VIAddVersionKey "FileVersion" "${VERSION}"
VIAddVersionKey "FileDescription" "xdesk installer"
VIAddVersionKey "CompanyName" "TsukiNi22"
VIAddVersionKey "LegalCopyright" "MIT"

!define MUI_ICON "${__FILEDIR__}\xdesk.ico"
!define MUI_UNICON "${__FILEDIR__}\xdesk.ico"
!define MUI_ABORTWARNING
!define MUI_FINISHPAGE_RUN "$INSTDIR\xdesk.exe"
!define MUI_FINISHPAGE_RUN_PARAMETERS "host --gui"
!define MUI_FINISHPAGE_RUN_TEXT "Start xdesk"

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "${SOURCE}\LICENSE"
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "French"

Function .onInit
    ${IfNot} ${RunningX64}
        MessageBox MB_ICONSTOP "xdesk needs a 64 bits Windows." /SD IDOK
        Abort
    ${EndIf}
    SetRegView 64
    SetShellVarContext all

    ; An update goes where the program is (InstallDirRegKey would read the 32 bits view); /D= still wins
    ${If} $INSTDIR == "$PROGRAMFILES64\xdesk"
        ReadRegStr $0 HKLM "Software\xdesk" "InstallDir"
        ${If} $0 != ""
            StrCpy $INSTDIR $0
        ${EndIf}
    ${EndIf}
FunctionEnd

Function un.onInit
    SetRegView 64
    SetShellVarContext all
FunctionEnd

Section "xdesk" SecMain
    SectionIn RO
    ; A folder of its own or an update: never mixed with files of something else
    ${DirState} "$INSTDIR" $0
    ${If} $0 == 1
    ${AndIfNot} ${FileExists} "$INSTDIR\xdesk.exe"
        MessageBox MB_ICONSTOP "$INSTDIR is not empty: choose a folder of its own for xdesk." /SD IDOK
        SetErrorLevel 2
        Abort
    ${EndIf}

    nsExec::Exec 'taskkill /F /IM xdesk.exe' ; an update: the running one stops first
    Pop $0
    SetOutPath "$INSTDIR"
    File /r "${SOURCE}\*"
    File "/oname=xdesk.ico" "${__FILEDIR__}\xdesk.ico"
    WriteUninstaller "$INSTDIR\uninstall.exe"

    ; Start menu
    CreateDirectory "$SMPROGRAMS\xdesk"
    CreateShortcut "$SMPROGRAMS\xdesk\xdesk - share this PC.lnk" "$INSTDIR\xdesk.exe" "host --gui" "$INSTDIR\xdesk.ico"
    CreateShortcut "$SMPROGRAMS\xdesk\xdesk viewer.lnk" "$INSTDIR\xdesk.exe" "viewer --gui" "$INSTDIR\xdesk.ico"
    CreateShortcut "$SMPROGRAMS\xdesk\Uninstall xdesk.lnk" "$INSTDIR\uninstall.exe"

    ; Add or remove programs
    WriteRegStr HKLM "Software\xdesk" "InstallDir" "$INSTDIR"
    WriteRegStr HKLM "${UNINSTALL_KEY}" "DisplayName" "xdesk"
    WriteRegStr HKLM "${UNINSTALL_KEY}" "DisplayVersion" "${VERSION}"
    WriteRegStr HKLM "${UNINSTALL_KEY}" "Publisher" "TsukiNi22"
    WriteRegStr HKLM "${UNINSTALL_KEY}" "URLInfoAbout" "https://github.com/TsukiNi22/xdesk"
    WriteRegStr HKLM "${UNINSTALL_KEY}" "DisplayIcon" "$INSTDIR\xdesk.ico"
    WriteRegStr HKLM "${UNINSTALL_KEY}" "InstallLocation" "$INSTDIR"
    WriteRegStr HKLM "${UNINSTALL_KEY}" "UninstallString" '"$INSTDIR\uninstall.exe"'
    WriteRegDWORD HKLM "${UNINSTALL_KEY}" "NoModify" 1
    WriteRegDWORD HKLM "${UNINSTALL_KEY}" "NoRepair" 1

    ; The viewers of the private networks reach this PC (never the public ones)
    nsExec::Exec 'netsh advfirewall firewall delete rule name=xdesk'
    Pop $0
    nsExec::Exec 'netsh advfirewall firewall add rule name=xdesk dir=in action=allow program="$INSTDIR\xdesk.exe" protocol=TCP localport=${PORT} profile=private,domain'
    Pop $0
    nsExec::Exec 'netsh advfirewall firewall add rule name=xdesk dir=in action=allow program="$INSTDIR\xdesk.exe" protocol=UDP localport=${DISCOVERY_PORT} profile=private,domain'
    Pop $0
    Pop $0
SectionEnd

Section /o "Start with Windows" SecAutostart
    CreateShortcut "$SMSTARTUP\xdesk.lnk" "$INSTDIR\xdesk.exe" "host --gui" "$INSTDIR\xdesk.ico"
SectionEnd

LangString DESC_MAIN ${LANG_ENGLISH} "xdesk, its libraries, the Start menu and the firewall rule of the private networks."
LangString DESC_MAIN ${LANG_FRENCH} "xdesk, ses bibliothèques, le menu Démarrer et la règle du pare-feu des réseaux privés."
LangString DESC_AUTOSTART ${LANG_ENGLISH} "Start the xdesk host panel at every login."
LangString DESC_AUTOSTART ${LANG_FRENCH} "Lancer le panneau hôte de xdesk à chaque connexion."
!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
    !insertmacro MUI_DESCRIPTION_TEXT ${SecMain} $(DESC_MAIN)
    !insertmacro MUI_DESCRIPTION_TEXT ${SecAutostart} $(DESC_AUTOSTART)
!insertmacro MUI_FUNCTION_DESCRIPTION_END

Section "Uninstall"
    nsExec::Exec 'taskkill /F /IM xdesk.exe'
    Pop $0
    nsExec::Exec 'netsh advfirewall firewall delete rule name=xdesk'
    Pop $0
    Delete "$SMSTARTUP\xdesk.lnk"
    Delete "$SMPROGRAMS\xdesk\xdesk - share this PC.lnk"
    Delete "$SMPROGRAMS\xdesk\xdesk viewer.lnk"
    Delete "$SMPROGRAMS\xdesk\Uninstall xdesk.lnk"
    RMDir "$SMPROGRAMS\xdesk"
    ; Only what was installed, never "RMDir /r": the folder was chosen by the user and may hold other files
    !include "${FILES}"
    Delete "$INSTDIR\xdesk.ico"
    Delete "$INSTDIR\uninstall.exe"
    RMDir "$INSTDIR"
    DeleteRegKey HKLM "${UNINSTALL_KEY}"
    DeleteRegKey HKLM "Software\xdesk"
    ; the settings, the network and the logs stay in %LOCALAPPDATA%\xdesk and %APPDATA%\xdesk
SectionEnd
