Unicode true
RequestExecutionLevel user
ManifestDPIAware true
ManifestSupportedOS all
!include "MUI2.nsh"
!include "LogicLib.nsh"
!include "FileFunc.nsh"
Name "Dimobox VPN 5.0.9"
OutFile "..\..\outputs\Dimobox-VPN-5.0.9-Universal-Setup.exe"
InstallDir "$LOCALAPPDATA\Dimobox VPN 5.0.9"
CRCCheck force
SetCompressor /FINAL zlib
BrandingText "Dimobox VPN   /   5.0.9"
VIProductVersion "5.0.9.0"
VIAddVersionKey "ProductName" "Dimobox VPN"
VIAddVersionKey "ProductVersion" "5.0.9"
VIAddVersionKey "FileVersion" "5.0.9.0"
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
!define MUI_WELCOMEPAGE_TITLE "Dimobox VPN 5.0.9"
!define MUI_WELCOMEPAGE_TEXT "Обнаружена $OSLabel ($CPU).$\r$\n$\r$\n$Info$\r$\n$\r$\nКлиент x86 с Dimobox Link для $CPU. Для старых ОС есть режим Win32 без .NET. Установка в профиль пользователя. Сетевые настройки и автозапуск не меняются."
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_TITLE "Dimobox VPN установлен"
!define MUI_FINISHPAGE_TEXT "$OSLabel ($CPU)$\r$\n$\r$\nДля туннеля на XP и новее нужен отдельный TAP с именем Dimobox и DHCP. Инструкция и установщик драйвера доступны в меню «Пуск». Для обычного прокси драйвер не нужен."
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
  ${If} $Minor == 0
  ${AndIf} $Arch == 0
    StrCpy $OSLabel "Windows 2000 (экспериментально)"
    StrCpy $Family 1
    StrCpy $Driver ""
    StrCpy $Info "Экспериментальная сборка для SP4 x86. Встроенный SOCKS5 для части профилей. Ядро box, TG WS и WARP экспериментальные. OpenRad требует установленную Java 6 x86. Пакет TAP доступен только для ручной проверки."
    Return
  ${ElseIf} $Minor == 1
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
    ${ElseIf} $Minor == 3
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
  ${If} $Family == 4
   StrCpy $Info "$Info Для $OSLabel выбраны обновлятор $CPU и OpenRad с Java 8u514."
  ${EndIf}
 ${EndIf}
FunctionEnd
Function .onInit
 SetShellVarContext current
 System::Alloc 284
 Pop $0
 System::Call '*$0(i 284)'
 System::Call 'kernel32::GetVersionExW(p r0)i.r1'
 ${If} $1 == 0
   System::Free $0
   Goto bad
 ${EndIf}
 System::Call '*$0(i,i .r1)'
 ${If} $1 >= 6
   System::Call 'ntdll::RtlGetVersion(p r0)i.r1'
 ${EndIf}
 System::Call '*$0(i,i .r1,i .r2,i .r3)'
 StrCpy $Major $1
 StrCpy $Minor $2
 StrCpy $Build $3
 IntOp $4 $0 + 282
 System::Call '*$4(&i1 .r1)'
 StrCpy $Kind $1
 ${If} $Major == 5
 ${AndIf} $Minor == 0
   System::Call 'kernel32::GetSystemInfo(p r0)'
 ${Else}
   System::Call 'kernel32::GetNativeSystemInfo(p r0)'
 ${EndIf}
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
 MessageBox MB_OK|MB_ICONEXCLAMATION "Папка $INSTDIR уже занята. Сначала сохраните свои файлы и удалите предыдущую установку 5.0.9." /SD IDOK
 SetErrorLevel 3
 Abort
 Return
 bad:
 MessageBox MB_OK|MB_ICONSTOP "Нужна настольная Windows 2000 SP4, XP, Vista, 7 или новее с процессором x86 или x64." /SD IDOK
 SetErrorLevel 2
 Abort
FunctionEnd

!macro Associate50 protocol
 WriteRegStr HKCU "Software\DimoboxVPN509\Capabilities\URLAssociations" "${protocol}" "DimoboxVPN509.Link"
!macroend
!macro Remove50 protocol
 ReadRegStr $0 HKCU "Software\Classes\${protocol}\shell\open\command" ""
 ${If} $0 == '"$INSTDIR\DimoboxVPNClient.exe" --import "%1"'
   DeleteRegValue HKCU "Software\Classes\${protocol}\shell\open\command" ""
   DeleteRegKey /ifempty HKCU "Software\Classes\${protocol}\shell\open\command"
   DeleteRegKey /ifempty HKCU "Software\Classes\${protocol}\shell\open"
   DeleteRegKey /ifempty HKCU "Software\Classes\${protocol}\shell"
   DeleteRegValue HKCU "Software\Classes\${protocol}" "URL Protocol"
   DeleteRegValue HKCU "Software\Classes\${protocol}" ""
   DeleteRegKey /ifempty HKCU "Software\Classes\${protocol}"
 ${EndIf}
!macroend
!define KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\DimoboxVPN509"
Section
 SetShellVarContext current
 SetOutPath "$INSTDIR"
 SetOverwrite off
   File /x DimoboxDrivers.exe "..\app47\*.exe"
   SetOutPath "$INSTDIR\Link"
   StrCpy $2 0
   ${If} $Family == 4
    ClearErrors
    ReadRegDWORD $2 HKLM "SOFTWARE\Microsoft\NET Framework Setup\NDP\v4\Full" "Release"
    ${If} ${Errors}
      StrCpy $2 0
    ${EndIf}
   ${EndIf}
   ${If} $2 >= 528040
     File "..\app47\Link\DimoboxLink.exe"
     ${If} $Arch == 9
       File /oname=LinkNative.exe "..\app47\Link\Linkx64.exe"
     ${Else}
       File /oname=LinkNative.exe "..\app47\Link\Linkx86.exe"
     ${EndIf}
   ${ElseIf} $Arch == 9
     File /oname=DimoboxLink.exe "..\app47\Link\Linkx64.exe"
   ${Else}
     File /oname=DimoboxLink.exe "..\app47\Link\Linkx86.exe"
   ${EndIf}
   File "..\app47\Link\README.txt"
   SetOutPath "$INSTDIR"
 ${If} $Arch == 9
   File /oname=DimoboxDrivers.exe "Drivers64.exe"
 ${Else}
   File "..\app47\DimoboxDrivers.exe"
 ${EndIf}
 ${If} $Family >= 3
   SetOutPath "$INSTDIR\Flowseal"
   ${If} $Arch == 9
     File /r "..\flow504\x64\*"
   ${Else}
     File /r "..\flow504\x86\*"
   ${EndIf}
   SetOutPath "$INSTDIR"
 ${EndIf}
 File "..\app47\LICENSE*.txt"
 File "..\app47\GPL-3.0.txt"
 File "..\app47\README.txt"
 File "..\app47\cacert.pem"
 ${If} $Driver != ""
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
 ${Else}
   SetOutPath "$INSTDIR\OpenRad"
   File "rad50\RadTap.exe"
   File "rad50\engine.jar"
   File "rad50\kotlin.jar"
   File "bridge\OPENRAD-LICENSE.txt"
   File "KOTLIN-LICENSE.txt"
   SetOutPath "$INSTDIR\TAP-2000"
   File "tap50\OemWin2k.inf"
   File "tap50\tap0901.cat"
   File "tap50\tap0901.sys"
   File "tap50\license.txt"
 ${EndIf}
 ${If} $Family >= 3
   ${If} $CPU == "x64"
    !include "extra.nsh"
   ${Else}
    !include "x86.nsh"
   ${EndIf}
 ${EndIf}
 SetOutPath "$INSTDIR"
 WriteRegStr HKCU "Software\Classes\DimoboxVPN509.Link" "" "URL:Dimobox VPN"
 WriteRegStr HKCU "Software\Classes\DimoboxVPN509.Link" "URL Protocol" ""
 WriteRegStr HKCU "Software\Classes\DimoboxVPN509.Link\shell\open\command" "" '"$INSTDIR\DimoboxVPNClient.exe" --import "%1"'
 WriteRegStr HKCU "Software\DimoboxVPN509\Capabilities" "ApplicationName" "Dimobox VPN"
 WriteRegStr HKCU "Software\DimoboxVPN509\Capabilities" "ApplicationDescription" "Импорт подписок и профилей VPN"
 WriteRegStr HKCU "Software\RegisteredApplications" "Dimobox VPN 5.0.9" "Software\DimoboxVPN509\Capabilities"
 !insertmacro Associate50 dimobox
 !insertmacro Associate50 happ
 !insertmacro Associate50 incy
 !insertmacro Associate50 v2raytun
 !insertmacro Associate50 v2rayng
 !insertmacro Associate50 streisand
 !insertmacro Associate50 quattro
 !insertmacro Associate50 quattrovpn
 !insertmacro Associate50 hiddify
 !insertmacro Associate50 vless
 !insertmacro Associate50 vmess
 !insertmacro Associate50 trojan
 !insertmacro Associate50 ss
 !insertmacro Associate50 anytls
 !insertmacro Associate50 tuic
 !insertmacro Associate50 hy2
 !insertmacro Associate50 hysteria2
 WriteUninstaller "$INSTDIR\Uninstall.exe"
 WriteRegStr HKCU "${KEY}" "DisplayName" "Dimobox VPN 5.0.9 ($OSLabel $CPU)"
 WriteRegStr HKCU "${KEY}" "DisplayVersion" "5.0.9"
 WriteRegStr HKCU "${KEY}" "InstallLocation" "$INSTDIR"
 WriteRegStr HKCU "${KEY}" "DisplayIcon" "$INSTDIR\DimoboxVPNClient.exe"
 WriteRegStr HKCU "${KEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
 WriteRegStr HKCU "${KEY}" "CPU" "$CPU"
 WriteRegStr HKCU "${KEY}" "Family" "$Family"
 CreateDirectory "$SMPROGRAMS\Dimobox VPN 5.0.9"
 CreateShortcut "$DESKTOP\Dimobox VPN 5.0.9.lnk" "$INSTDIR\DimoboxVPNClient.exe"
 CreateShortcut "$SMPROGRAMS\Dimobox VPN 5.0.9\DimoGram.lnk" "$INSTDIR\DimoGram.exe"
 CreateShortcut "$SMPROGRAMS\Dimobox VPN 5.0.9\Dimobox VPN.lnk" "$INSTDIR\DimoboxVPNClient.exe"
 ${If} $Driver != ""
 CreateShortcut "$SMPROGRAMS\Dimobox VPN 5.0.9\TAP-Windows $Driver.lnk" "$INSTDIR\TAP-Setup.exe"
 ${EndIf}

 CreateShortcut "$SMPROGRAMS\Dimobox VPN 5.0.9\Инструкция.lnk" "$INSTDIR\README.txt"
 CreateShortcut "$SMPROGRAMS\Dimobox VPN 5.0.9\Удалить.lnk" "$INSTDIR\Uninstall.exe"
 ${If} $Family >= 3
   CreateShortcut "$SMPROGRAMS\Dimobox VPN 5.0.9\Дополнения.lnk" "$INSTDIR\Extras"
 ${EndIf}
SectionEnd
Section "Uninstall"
 !insertmacro Remove50 dimobox
 !insertmacro Remove50 happ
 !insertmacro Remove50 incy
 !insertmacro Remove50 v2raytun
 !insertmacro Remove50 v2rayng
 !insertmacro Remove50 streisand
 !insertmacro Remove50 quattro
 !insertmacro Remove50 quattrovpn
 !insertmacro Remove50 hiddify
 !insertmacro Remove50 vless
 !insertmacro Remove50 vmess
 !insertmacro Remove50 trojan
 !insertmacro Remove50 ss
 !insertmacro Remove50 anytls
 !insertmacro Remove50 tuic
 !insertmacro Remove50 hy2
 !insertmacro Remove50 hysteria2
 ReadRegStr $0 HKCU "Software\Classes\DimoboxVPN509.Link\shell\open\command" ""
 ${If} $0 == '"$INSTDIR\DimoboxVPNClient.exe" --import "%1"'
   DeleteRegKey HKCU "Software\Classes\DimoboxVPN509.Link"
   DeleteRegValue HKCU "Software\RegisteredApplications" "Dimobox VPN 5.0.9"
   DeleteRegKey HKCU "Software\DimoboxVPN509\Capabilities"
   DeleteRegKey /ifempty HKCU "Software\DimoboxVPN509"
 ${EndIf}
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
 Delete "$INSTDIR\TAP-2000\OemWin2k.inf"
 Delete "$INSTDIR\TAP-2000\tap0901.cat"
 Delete "$INSTDIR\TAP-2000\tap0901.sys"
 Delete "$INSTDIR\TAP-2000\license.txt"
 RMDir "$INSTDIR\TAP-2000"
 Delete "$SMPROGRAMS\Dimobox VPN 5.0.9\DimoGram.lnk"
 Delete "$INSTDIR\Link\DimoboxLink.exe"
 Delete "$INSTDIR\Link\LinkNative.exe"
 Delete "$INSTDIR\Link\README.txt"
 RMDir "$INSTDIR\Link"
 Delete "$INSTDIR\DimoGram.exe"
 Delete "$INSTDIR\DimoMedia.exe"
 Delete "$INSTDIR\DimoSticker.exe"
 Delete "$INSTDIR\LICENSE-Flowseal.txt"
 Delete "$INSTDIR\Flowseal\bin\ACTIVE_DISCORD_UDP.bin"
 Delete "$INSTDIR\Flowseal\bin\ACTIVE_GAME_UDP.bin"
 Delete "$INSTDIR\Flowseal\bin\cygwin1.dll"
 Delete "$INSTDIR\Flowseal\bin\quic_initial_4pda_to.bin"
 Delete "$INSTDIR\Flowseal\bin\quic_initial_5ka_ru.bin"
 Delete "$INSTDIR\Flowseal\bin\quic_initial_lemana_pro.bin"
 Delete "$INSTDIR\Flowseal\bin\quic_initial_rutube_ru.bin"
 Delete "$INSTDIR\Flowseal\bin\quic_initial_steam_chat_com.bin"
 Delete "$INSTDIR\Flowseal\bin\quic_initial_steamcommunity_com.bin"
 Delete "$INSTDIR\Flowseal\bin\quic_initial_steamstatic_com.bin"
 Delete "$INSTDIR\Flowseal\bin\quic_initial_tencent_com.bin"
 Delete "$INSTDIR\Flowseal\bin\quic_initial_www_google_com_2.bin"
 Delete "$INSTDIR\Flowseal\bin\quic_initial_www_google_com_3.bin"
 Delete "$INSTDIR\Flowseal\bin\quic_initial_www_google_com.bin"
 Delete "$INSTDIR\Flowseal\bin\stun.bin"
 Delete "$INSTDIR\Flowseal\bin\stun2.bin"
 Delete "$INSTDIR\Flowseal\bin\tls_clienthello_4pda_to.bin"
 Delete "$INSTDIR\Flowseal\bin\tls_clienthello_5ka_ru.bin"
 Delete "$INSTDIR\Flowseal\bin\tls_clienthello_awswaf_com.bin"
 Delete "$INSTDIR\Flowseal\bin\tls_clienthello_max_ru.bin"
 Delete "$INSTDIR\Flowseal\bin\tls_clienthello_sochi_park.bin"
 Delete "$INSTDIR\Flowseal\bin\tls_clienthello_steam_chat_com.bin"
 Delete "$INSTDIR\Flowseal\bin\tls_clienthello_steamstatic_com.bin"
 Delete "$INSTDIR\Flowseal\bin\tls_clienthello_teamspeak_com.bin"
 Delete "$INSTDIR\Flowseal\bin\tls_clienthello_www_google_com_2.bin"
 Delete "$INSTDIR\Flowseal\bin\tls_clienthello_www_google_com_3.bin"
 Delete "$INSTDIR\Flowseal\bin\tls_clienthello_www_google_com.bin"
 Delete "$INSTDIR\Flowseal\bin\tls_clienthello_www_sferum_ru.bin"
 Delete "$INSTDIR\Flowseal\bin\WinDivert.dll"
 Delete "$INSTDIR\Flowseal\bin\WinDivert32.sys"
 Delete "$INSTDIR\Flowseal\bin\WinDivert64.sys"
 Delete "$INSTDIR\Flowseal\bin\winws2.exe"
 RMDir "$INSTDIR\Flowseal\bin"
 Delete "$INSTDIR\Flowseal\lists\ipset-all.txt"
 Delete "$INSTDIR\Flowseal\lists\ipset-all.txt.backup"
 Delete "$INSTDIR\Flowseal\lists\ipset-exclude.txt"
 Delete "$INSTDIR\Flowseal\lists\list-exclude.txt"
 Delete "$INSTDIR\Flowseal\lists\list-general.txt"
 Delete "$INSTDIR\Flowseal\lists\list-google.txt"
 RMDir "$INSTDIR\Flowseal\lists"
 Delete "$INSTDIR\Flowseal\lua\blobs.lua"
 Delete "$INSTDIR\Flowseal\lua\quic-upgrade.lua"
 Delete "$INSTDIR\Flowseal\lua\wssize-compensate.lua"
 Delete "$INSTDIR\Flowseal\lua\wssize-retry.lua"
 Delete "$INSTDIR\Flowseal\lua\zapret-antidpi.lua"
 Delete "$INSTDIR\Flowseal\lua\zapret-lib.lua"
 RMDir "$INSTDIR\Flowseal\lua"
 RMDir "$INSTDIR\Flowseal"
 Delete "$INSTDIR\LICENSE-DimoMedia.txt"
 Delete "$INSTDIR\LICENSE-DimoGram.txt"
 !include "remove47.nsh"
 Delete "$INSTDIR\DimoboxDrivers.exe"
 Delete "$SMPROGRAMS\Dimobox VPN 5.0.9\Обновить все драйверы.lnk"
 Delete "$DESKTOP\Dimobox VPN 5.0.9.lnk"
 Delete "$SMPROGRAMS\Dimobox VPN 5.0.9\Dimobox VPN.lnk"
 Delete "$SMPROGRAMS\Dimobox VPN 5.0.9\TAP-Windows 9.9.2_3.lnk"
 Delete "$SMPROGRAMS\Dimobox VPN 5.0.9\TAP-Windows 9.21.2.lnk"
 Delete "$SMPROGRAMS\Dimobox VPN 5.0.9\Инструкция.lnk"
 Delete "$SMPROGRAMS\Dimobox VPN 5.0.9\Удалить.lnk"
 Delete "$SMPROGRAMS\Dimobox VPN 5.0.9\Дополнения.lnk"
 RMDir "$SMPROGRAMS\Dimobox VPN 5.0.9"
 ReadRegStr $0 HKCU "Software\Microsoft\Windows\CurrentVersion\Run" "DimoboxZapretXP46"
 StrCmp $0 '"$INSTDIR\DimoboxVPNClient.exe" --zap-start' 0 +2
 DeleteRegValue HKCU "Software\Microsoft\Windows\CurrentVersion\Run" "DimoboxZapretXP46"
 StrCpy $1 '"$INSTDIR\DimoboxVPNClient.exe" --startup '
 StrLen $2 $1
 StrCpy $3 $0 $2
 StrCmp $3 $1 0 +2
 DeleteRegValue HKCU "Software\Microsoft\Windows\CurrentVersion\Run" "DimoboxZapretXP46"
 DeleteRegKey HKCU "${KEY}"
 Delete "$INSTDIR\Uninstall.exe"
 RMDir "$INSTDIR"
SectionEnd














