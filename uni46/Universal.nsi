Unicode true
RequestExecutionLevel user
ManifestDPIAware true
!include "MUI2.nsh"
!include "LogicLib.nsh"
!include "FileFunc.nsh"
Name "Dimobox VPN 4.7"
OutFile "..\..\outputs\Dimobox-VPN-4.7-Universal-Setup.exe"
InstallDir "$LOCALAPPDATA\Dimobox VPN 4.7"
CRCCheck force
SetCompressor /FINAL zlib
BrandingText "Dimobox VPN   /   4.7"
VIProductVersion "4.7.0.0"
VIAddVersionKey "ProductName" "Dimobox VPN"
VIAddVersionKey "ProductVersion" "4.7"
VIAddVersionKey "FileVersion" "4.7.0.0"
VIAddVersionKey "FileDescription" "Dimobox VPN Universal Setup"
VIAddVersionKey "LegalCopyright" "Dimobox"
Var OSLabel
Var CPU
Var Family
Var Driver
Var Info
Var Major
Var Minor
Var Build
Var Kind
Var Arch
!define MUI_ICON "..\app47\src\dimobox-vpn.ico"
!define MUI_UNICON "..\app47\src\dimobox-vpn.ico"
!define MUI_HEADERIMAGE
!define MUI_HEADERIMAGE_RIGHT
!define MUI_HEADERIMAGE_BITMAP "..\setup43\banner.bmp"
!define MUI_WELCOMEFINISHPAGE_BITMAP "..\setup43\side.bmp"
!define MUI_WELCOMEPAGE_TITLE "Dimobox VPN 4.7"
!define MUI_WELCOMEPAGE_TEXT "Обнаружена $OSLabel ($CPU).$\r$\n$\r$\n$Info$\r$\n$\r$\nКлиент x86, Tailscale, OpenRad и Zapret XP. Установка в профиль пользователя. Сетевые настройки и автозапуск не меняются."
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_TITLE "Dimobox VPN установлен"
!define MUI_FINISHPAGE_TEXT "$OSLabel ($CPU)$\r$\n$\r$\nДля туннеля нужен отдельный TAP с именем Dimobox и DHCP. Инструкция и установщик драйвера доступны в меню «Пуск». Для обычного прокси драйвер не нужен."
!define MUI_FINISHPAGE_RUN "$INSTDIR\DimoboxVPNClient.exe"
!define MUI_FINISHPAGE_RUN_NOTCHECKED
!define MUI_FINISHPAGE_RUN_TEXT "Открыть Dimobox VPN"
!define MUI_FINISHPAGE_SHOWREADME "$INSTDIR\README.txt"
!define MUI_FINISHPAGE_SHOWREADME_NOTCHECKED
!define MUI_FINISHPAGE_SHOWREADME_TEXT "Прочитать инструкцию"
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "Russian"

Function SelectPack
 StrCpy $Family 0
 ${If} $Kind != 1
  Return
 ${EndIf}
 ${If} $Arch == 9
  StrCpy $CPU "x64"
 ${ElseIf} $Arch == 0
  StrCpy $CPU "x86"
 ${Else}
  Return
 ${EndIf}
 ${If} $Major == 5
  ${If} $Minor == 1
  ${AndIf} $Arch == 0
    StrCpy $OSLabel "Windows XP"
  ${ElseIf} $Minor == 2
  ${AndIf} $Arch == 9
    StrCpy $OSLabel "Windows XP Professional"
  ${Else}
    Return
  ${EndIf}
  StrCpy $Family 1
  StrCpy $Driver "9.9.2_3"
 ${ElseIf} $Major == 6
  StrCpy $Driver "9.21.2"
  ${If} $Minor == 0
    StrCpy $OSLabel "Windows Vista"
    StrCpy $Family 2
  ${Else}
    StrCpy $Family 3
    StrCpy $OSLabel "Windows 7"
    ${If} $Minor == 2
      StrCpy $OSLabel "Windows 8"
    ${ElseIf} $Minor >= 3
      StrCpy $OSLabel "Windows 8.1"
    ${EndIf}
  ${EndIf}
 ${ElseIf} $Major >= 10
  StrCpy $Driver "9.21.2"
  StrCpy $Family 4
  StrCpy $OSLabel "Windows 10"
  ${If} $Build >= 22000
   StrCpy $OSLabel "Windows 11"
  ${EndIf}
 ${EndIf}
 StrCpy $Info "Выбран TAP-Windows $Driver. Установщик драйвера запускается отдельно."
 ${If} $Family >= 3
  StrCpy $Info "$Info Дополнения для $CPU будут в папке Extras."
 ${EndIf}
FunctionEnd
Function .onInit
 SetShellVarContext current
 System::Alloc 284
 Pop $0
 System::Call '*$0(i 284)'
 System::Call 'ntdll::RtlGetVersion(p r0)i.r1'
 ${If} $1 != 0
   System::Free $0
   Goto bad
 ${EndIf}
 System::Call '*$0(i,i .r1,i .r2,i .r3)'
 StrCpy $Major $1
 StrCpy $Minor $2
 StrCpy $Build $3
 IntOp $4 $0 + 282
 System::Call '*$4(&i1 .r1)'
 StrCpy $Kind $1
 System::Call 'kernel32::GetNativeSystemInfo(p r0)'
 System::Call '*$0(&i2 .r1)'
 StrCpy $Arch $1
 System::Free $0
 Call SelectPack
 ${If} $Family == 0
  Goto bad
 ${EndIf}
 ${GetParameters} $0
 ClearErrors
 ${GetOptions} $0 "/DETECTONLY" $1
 ${IfNot} ${Errors}
  IntOp $0 $Family * 10
  IntOp $0 $0 + $Arch
  SetErrorLevel $0
  Quit
 ${EndIf}
 IfFileExists "$INSTDIR\*.*" 0 +4
 MessageBox MB_OK|MB_ICONEXCLAMATION "Папка $INSTDIR уже занята. Сначала сохраните свои файлы и удалите предыдущую установку 4.7." /SD IDOK
 SetErrorLevel 3
 Abort
 Return
 bad:
 MessageBox MB_OK|MB_ICONSTOP "Нужна настольная Windows XP, Vista, 7 или новее с процессором x86 или x64." /SD IDOK
 SetErrorLevel 2
 Abort
FunctionEnd

!define KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\DimoboxVPN47"
Section
 SetShellVarContext current
 SetOutPath "$INSTDIR"
 SetOverwrite off
 File "..\app47\*.exe"
 File "..\app47\LICENSE*.txt"
 File "..\app47\GPL-3.0.txt"
 File "..\app47\README.txt"
 File "..\app47\cacert.pem"
 File "..\app47\LanGateway.ps1"
 ${If} $Family == 1
   File /oname=TAP-Setup.exe "..\tap-legacy.exe"
 ${Else}
   File /oname=TAP-Setup.exe "tap-vista.exe"
 ${EndIf}
 SetOutPath "$INSTDIR\OpenRad"
 File "RadTap.exe"
 File "engine.jar"
 File "kotlin.jar"
 File "bridge\OPENRAD-LICENSE.txt"
 File "KOTLIN-LICENSE.txt"
 SetOutPath "$INSTDIR\OpenRad\runtime"
 ${If} $Family == 4
   File /r "j514\*.*"
 ${Else}
   File /r "j292\*.*"
 ${EndIf}
 ${If} $Family >= 3
   ${If} $CPU == "x64"
    !include "extra.nsh"
   ${Else}
    !include "x86.nsh"
   ${EndIf}
 ${EndIf}
 SetOutPath "$INSTDIR"
 WriteUninstaller "$INSTDIR\Uninstall.exe"
 WriteRegStr HKCU "${KEY}" "DisplayName" "Dimobox VPN 4.7 ($OSLabel $CPU)"
 WriteRegStr HKCU "${KEY}" "DisplayVersion" "4.7"
 WriteRegStr HKCU "${KEY}" "InstallLocation" "$INSTDIR"
 WriteRegStr HKCU "${KEY}" "DisplayIcon" "$INSTDIR\DimoboxVPNClient.exe"
 WriteRegStr HKCU "${KEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
 WriteRegStr HKCU "${KEY}" "CPU" "$CPU"
 WriteRegStr HKCU "${KEY}" "Family" "$Family"
 CreateDirectory "$SMPROGRAMS\Dimobox VPN 4.7"
 CreateShortcut "$DESKTOP\Dimobox VPN 4.7.lnk" "$INSTDIR\DimoboxVPNClient.exe"
 CreateShortcut "$SMPROGRAMS\Dimobox VPN 4.7\Dimobox VPN.lnk" "$INSTDIR\DimoboxVPNClient.exe"
 CreateShortcut "$SMPROGRAMS\Dimobox VPN 4.7\TAP-Windows $Driver.lnk" "$INSTDIR\TAP-Setup.exe"
 CreateShortcut "$SMPROGRAMS\Dimobox VPN 4.7\Инструкция.lnk" "$INSTDIR\README.txt"
 CreateShortcut "$SMPROGRAMS\Dimobox VPN 4.7\Удалить.lnk" "$INSTDIR\Uninstall.exe"
 ${If} $Family >= 3
   CreateShortcut "$SMPROGRAMS\Dimobox VPN 4.7\Дополнения.lnk" "$INSTDIR\Extras"
 ${EndIf}
SectionEnd
Section "Uninstall"
 SetShellVarContext current
 ReadRegStr $CPU HKCU "${KEY}" "CPU"
 ReadRegStr $Family HKCU "${KEY}" "Family"
 ${If} $Family >= 3
   ${If} $CPU == "x64"
    !include "..\setup43\remove-extra.nsh"
   ${Else}
    !include "..\setup43\remove-x86.nsh"
   ${EndIf}
 ${EndIf}
 !include "remove47.nsh"
 Delete "$DESKTOP\Dimobox VPN 4.7.lnk"
 Delete "$SMPROGRAMS\Dimobox VPN 4.7\Dimobox VPN.lnk"
 Delete "$SMPROGRAMS\Dimobox VPN 4.7\TAP-Windows 9.9.2_3.lnk"
 Delete "$SMPROGRAMS\Dimobox VPN 4.7\TAP-Windows 9.21.2.lnk"
 Delete "$SMPROGRAMS\Dimobox VPN 4.7\Инструкция.lnk"
 Delete "$SMPROGRAMS\Dimobox VPN 4.7\Удалить.lnk"
 Delete "$SMPROGRAMS\Dimobox VPN 4.7\Дополнения.lnk"
 RMDir "$SMPROGRAMS\Dimobox VPN 4.7"
 ReadRegStr $0 HKCU "Software\Microsoft\Windows\CurrentVersion\Run" "DimoboxZapretXP46"
 StrCmp $0 '"$INSTDIR\DimoboxVPNClient.exe" --zap-start' 0 +2
 DeleteRegValue HKCU "Software\Microsoft\Windows\CurrentVersion\Run" "DimoboxZapretXP46"
 DeleteRegKey HKCU "${KEY}"
 Delete "$INSTDIR\Uninstall.exe"
 RMDir "$INSTDIR"
SectionEnd


