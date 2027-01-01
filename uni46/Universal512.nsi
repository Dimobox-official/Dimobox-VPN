Unicode true
RequestExecutionLevel user
ManifestDPIAware true
ManifestSupportedOS all
!include "MUI2.nsh"
!include "LogicLib.nsh"
!include "FileFunc.nsh"
Name "Dimobox VPN 5.1.2"
OutFile "..\..\outputs\Dimobox-VPN-5.1.2-Universal-Setup.exe"
InstallDir "$LOCALAPPDATA\Dimobox VPN 5.1.2"
CRCCheck force
SetCompressor /FINAL zlib
BrandingText "Dimobox VPN   /   5.1.2"
VIProductVersion "5.1.2.0"
VIAddVersionKey "ProductName" "Dimobox VPN"
VIAddVersionKey "ProductVersion" "5.1.2"
VIAddVersionKey "FileVersion" "5.1.2.0"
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
Var HasNative
!define KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\DimoboxVPN512"
!define MUI_ICON "..\app47\src\dimobox-vpn.ico"
!define MUI_UNICON "..\app47\src\dimobox-vpn.ico"
!define MUI_HEADERIMAGE
!define MUI_HEADERIMAGE_RIGHT
!define MUI_HEADERIMAGE_BITMAP "..\setup43\banner.bmp"
!define MUI_WELCOMEFINISHPAGE_BITMAP "..\setup43\side.bmp"
!define MUI_WELCOMEPAGE_TITLE "Dimobox VPN 5.1.2"
!define MUI_WELCOMEPAGE_TEXT "Обнаружена $OSLabel ($CPU).$\r$\n$\r$\n$Info$\r$\n$\r$\nНа Windows 10 и 11 с .NET Framework 4.8 доступен Dimobox Link 1.4. Для других систем предусмотрен режим Win32 ($CPU). Установка в профиль пользователя. Сетевые настройки и автозапуск не меняются."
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
 ReadRegStr $0 HKCU "${KEY}" "InstallLocation"
 ${If} $0 != ""
   MessageBox MB_OK|MB_ICONEXCLAMATION "Dimobox VPN 5.1.2 уже установлен. Сохраните свои данные и сначала удалите старую копию этой версии." /SD IDOK
   SetErrorLevel 3
   Abort
 ${EndIf}
 IfFileExists "$INSTDIR\*.*" 0 +4
 MessageBox MB_OK|MB_ICONEXCLAMATION "Папка $INSTDIR уже занята. Сначала сохраните свои файлы и удалите предыдущую установку 5.1.2." /SD IDOK
 SetErrorLevel 3
 Abort
 Return
 bad:
 MessageBox MB_OK|MB_ICONSTOP "Нужна настольная Windows 2000 SP4, XP, Vista, 7 или новее с процессором x86 или x64." /SD IDOK
 SetErrorLevel 2
 Abort
FunctionEnd

!macro Associate50 protocol
 WriteRegStr HKCU "Software\DimoboxVPN512\Capabilities\URLAssociations" "${protocol}" "DimoboxVPN512.Link"
!macroend

Section
 SetShellVarContext current
 SetOutPath "$INSTDIR"
 SetOverwrite off
 File "..\app47\box.exe"
 File "..\app47\DimoboxCheck.exe"
 File "..\app47\DimoboxHost.exe"
 File "..\app47\DimoGram.exe"
 File "..\app47\DimoMedia.exe"
 File "..\app47\DimoSticker.exe"
 File "..\app47\enroll.exe"
 File "..\app47\TgBridge.exe"
 File "..\app47\DimoboxVPNClient.exe"
   SetOutPath "$INSTDIR\Link"
   StrCpy $HasNative 0
   StrCpy $2 0
   ${If} $Family == 4
    ClearErrors
    ReadRegDWORD $2 HKLM "SOFTWARE\Microsoft\NET Framework Setup\NDP\v4\Full" "Release"
    ${If} ${Errors}
      StrCpy $2 0
    ${EndIf}
   ${EndIf}
   ${If} $Family == 4
   ${AndIf} $2 >= 528040
     StrCpy $HasNative 1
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
 File "..\app47\LICENSE-cJSON.txt"
 File "..\app47\LICENSE-core.txt"
 File "..\app47\LICENSE-DimoGram.txt"
 File "..\app47\LICENSE-DimoMedia.txt"
 File "..\app47\LICENSE-Flowseal.txt"
 File "..\app47\LICENSE-Go.txt"
 File "..\app47\LICENSE-MbedTLS.txt"
 File "..\app47\LICENSE-MPL-2.0.txt"
 File "..\app47\LICENSE-Tailscale.txt"
 File "..\app47\LICENSE-TgBridge.txt"
 File "..\app47\LICENSE-Zapret.txt"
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
 WriteRegStr HKCU "Software\Classes\DimoboxVPN512.Link" "" "URL:Dimobox VPN"
 WriteRegStr HKCU "Software\Classes\DimoboxVPN512.Link" "URL Protocol" ""
 WriteRegStr HKCU "Software\Classes\DimoboxVPN512.Link\shell\open\command" "" '"$INSTDIR\DimoboxVPNClient.exe" --import "%1"'
 WriteRegStr HKCU "Software\DimoboxVPN512\Capabilities" "ApplicationName" "Dimobox VPN"
 WriteRegStr HKCU "Software\DimoboxVPN512\Capabilities" "ApplicationDescription" "Импорт подписок и профилей VPN"
 WriteRegStr HKCU "Software\RegisteredApplications" "Dimobox VPN 5.1.2" "Software\DimoboxVPN512\Capabilities"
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
 WriteRegStr HKCU "${KEY}" "DisplayName" "Dimobox VPN 5.1.2 ($OSLabel $CPU)"
 WriteRegStr HKCU "${KEY}" "DisplayVersion" "5.1.2"
 WriteRegStr HKCU "${KEY}" "InstallLocation" "$INSTDIR"
 WriteRegStr HKCU "${KEY}" "DisplayIcon" "$INSTDIR\DimoboxVPNClient.exe"
 WriteRegStr HKCU "${KEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
 WriteRegStr HKCU "${KEY}" "CPU" "$CPU"
 WriteRegStr HKCU "${KEY}" "Family" "$Family"
 WriteRegStr HKCU "${KEY}" "Driver" "$Driver"
 WriteRegStr HKCU "${KEY}" "HasNative" "$HasNative"
 CreateDirectory "$SMPROGRAMS\Dimobox VPN 5.1.2"
 CreateShortcut "$DESKTOP\Dimobox VPN 5.1.2.lnk" "$INSTDIR\DimoboxVPNClient.exe"
 CreateShortcut "$SMPROGRAMS\Dimobox VPN 5.1.2\Dimobox Link.lnk" "$INSTDIR\Link\DimoboxLink.exe"
 CreateShortcut "$SMPROGRAMS\Dimobox VPN 5.1.2\DimoGram.lnk" "$INSTDIR\DimoGram.exe"
 CreateShortcut "$SMPROGRAMS\Dimobox VPN 5.1.2\Dimobox VPN.lnk" "$INSTDIR\DimoboxVPNClient.exe"
 ${If} $Driver != ""
 CreateShortcut "$SMPROGRAMS\Dimobox VPN 5.1.2\TAP-Windows $Driver.lnk" "$INSTDIR\TAP-Setup.exe"
 ${EndIf}

 CreateShortcut "$SMPROGRAMS\Dimobox VPN 5.1.2\Инструкция.lnk" "$INSTDIR\README.txt"
 CreateShortcut "$SMPROGRAMS\Dimobox VPN 5.1.2\Удалить.lnk" "$INSTDIR\Uninstall.exe"
 ${If} $Family >= 3
   CreateShortcut "$SMPROGRAMS\Dimobox VPN 5.1.2\Дополнения.lnk" "$INSTDIR\Extras"
 ${EndIf}
SectionEnd
; Reject a copied uninstaller, a changed install path, and junctions in the package tree.
!macro CheckLocalDirectory dir
 System::Call 'kernel32::GetFileAttributesW(w "${dir}") i .r4'
 ${If} $4 != -1
   IntOp $4 $4 & 0x400
   ${If} $4 != 0
     Goto invalid_install
   ${EndIf}
 ${EndIf}
!macroend

Function un.onInit
 SetShellVarContext current
 ReadRegStr $0 HKCU "${KEY}" "InstallLocation"
 ReadRegStr $1 HKCU "${KEY}" "DisplayVersion"
 ${If} $0 == ""
 ${OrIf} $0 != $INSTDIR
 ${OrIf} $1 != "5.1.2"
   Goto invalid_install
 ${EndIf}
 IfFileExists "$INSTDIR\Uninstall.exe" 0 invalid_install
 !insertmacro CheckLocalDirectory "$INSTDIR"
 !insertmacro CheckLocalDirectory "$INSTDIR\Link"
 !insertmacro CheckLocalDirectory "$INSTDIR\Extras"
 !insertmacro CheckLocalDirectory "$INSTDIR\OpenRad"
 !insertmacro CheckLocalDirectory "$INSTDIR\TAP-2000"
 !insertmacro CheckLocalDirectory "$INSTDIR\Flowseal"
 !insertmacro CheckLocalDirectory "$INSTDIR\Extras\Win7"
 !insertmacro CheckLocalDirectory "$INSTDIR\Flowseal\bin"
 !insertmacro CheckLocalDirectory "$INSTDIR\Flowseal\lua"
 !insertmacro CheckLocalDirectory "$INSTDIR\Flowseal\lists"
 !insertmacro CheckLocalDirectory "$INSTDIR\OpenRad\runtime"
 !insertmacro CheckLocalDirectory "$INSTDIR\OpenRad\runtime\lib"
 !insertmacro CheckLocalDirectory "$INSTDIR\OpenRad\runtime\bin"
 !insertmacro CheckLocalDirectory "$SMPROGRAMS\Dimobox VPN 5.1.2"
 !insertmacro CheckLocalDirectory "$INSTDIR\OpenRad\runtime\lib\jfr"
 !insertmacro CheckLocalDirectory "$INSTDIR\OpenRad\runtime\lib\ext"
 !insertmacro CheckLocalDirectory "$INSTDIR\OpenRad\runtime\lib\cmm"
 !insertmacro CheckLocalDirectory "$INSTDIR\OpenRad\runtime\lib\i386"
 !insertmacro CheckLocalDirectory "$INSTDIR\OpenRad\runtime\lib\images"
 !insertmacro CheckLocalDirectory "$INSTDIR\OpenRad\runtime\lib\applet"
 !insertmacro CheckLocalDirectory "$INSTDIR\OpenRad\runtime\bin\client"
 !insertmacro CheckLocalDirectory "$INSTDIR\OpenRad\runtime\lib\security"
 !insertmacro CheckLocalDirectory "$INSTDIR\OpenRad\runtime\lib\management"
 !insertmacro CheckLocalDirectory "$INSTDIR\OpenRad\runtime\lib\images\cursors"
 !insertmacro CheckLocalDirectory "$INSTDIR\OpenRad\runtime\lib\security\policy"
 !insertmacro CheckLocalDirectory "$INSTDIR\Extras\zapret-discord-youtube-2.0.0"
 !insertmacro CheckLocalDirectory "$INSTDIR\Extras\zapret-discord-youtube-2.0.0\lua"
 !insertmacro CheckLocalDirectory "$INSTDIR\Extras\zapret-discord-youtube-2.0.0\bin"
 !insertmacro CheckLocalDirectory "$INSTDIR\Extras\zapret-discord-youtube-2.0.0\utils"
 !insertmacro CheckLocalDirectory "$INSTDIR\Extras\zapret-discord-youtube-2.0.0\lists"
 !insertmacro CheckLocalDirectory "$INSTDIR\OpenRad\runtime\lib\security\policy\limited"
 !insertmacro CheckLocalDirectory "$INSTDIR\OpenRad\runtime\lib\security\policy\unlimited"
 !insertmacro CheckLocalDirectory "$INSTDIR\Extras\zapret-discord-youtube-2.0.0\utils\curl"
 Return
 invalid_install:
 MessageBox MB_OK|MB_ICONSTOP "Не удалось подтвердить папку установки Dimobox VPN 5.1.2. Файлы сохранены." /SD IDOK
 SetErrorLevel 4
 Abort
FunctionEnd

Section "Uninstall"
 ; The installer registers its own capabilities, never another program's protocols.
 ReadRegStr $0 HKCU "Software\Classes\DimoboxVPN512.Link\shell\open\command" ""
 ${If} $0 == '"$INSTDIR\DimoboxVPNClient.exe" --import "%1"'
   DeleteRegKey HKCU "Software\Classes\DimoboxVPN512.Link"
   DeleteRegValue HKCU "Software\RegisteredApplications" "Dimobox VPN 5.1.2"
   DeleteRegKey HKCU "Software\DimoboxVPN512\Capabilities"
   DeleteRegKey /ifempty HKCU "Software\DimoboxVPN512"
 ${EndIf}
 SetShellVarContext current
 ReadRegStr $CPU HKCU "${KEY}" "CPU"
 ReadRegStr $Family HKCU "${KEY}" "Family"
 ReadRegStr $Driver HKCU "${KEY}" "Driver"
 ReadRegStr $HasNative HKCU "${KEY}" "HasNative"
 ${If} $Family >= 3
   ${If} $CPU == "x64"
    !include "..\setup43\remove-extra.nsh"
   ${Else}
    !include "..\setup43\remove-x86.nsh"
   ${EndIf}
 ${EndIf}
 ${If} $Family == 1
 ${AndIf} $Driver == ""
 Delete "$INSTDIR\TAP-2000\OemWin2k.inf"
 Delete "$INSTDIR\TAP-2000\tap0901.cat"
 Delete "$INSTDIR\TAP-2000\tap0901.sys"
 Delete "$INSTDIR\TAP-2000\license.txt"
 RMDir "$INSTDIR\TAP-2000"
 ${Else}
   Delete "$INSTDIR\TAP-Setup.exe"
   Delete "$INSTDIR\LanGateway.ps1"
 ${EndIf}
 Delete "$SMPROGRAMS\Dimobox VPN 5.1.2\Dimobox Link.lnk"
 Delete "$SMPROGRAMS\Dimobox VPN 5.1.2\DimoGram.lnk"
 Delete "$INSTDIR\Link\DimoboxLink.exe"
 ${If} $HasNative == 1
   Delete "$INSTDIR\Link\LinkNative.exe"
 ${EndIf}
 Delete "$INSTDIR\Link\README.txt"
 RMDir "$INSTDIR\Link"
 Delete "$INSTDIR\DimoGram.exe"
 Delete "$INSTDIR\DimoMedia.exe"
 Delete "$INSTDIR\DimoSticker.exe"
 Delete "$INSTDIR\LICENSE-Flowseal.txt"
 ${If} $Family >= 3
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
 ${If} $CPU == "x64"
   Delete "$INSTDIR\Flowseal\bin\WinDivert64.sys"
 ${Else}
   Delete "$INSTDIR\Flowseal\bin\WinDivert32.sys"
 ${EndIf}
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
 ${EndIf}
 Delete "$INSTDIR\LICENSE-DimoMedia.txt"
 Delete "$INSTDIR\LICENSE-DimoGram.txt"
 Delete "$INSTDIR\box.exe"
 Delete "$INSTDIR\cacert.pem"
 Delete "$INSTDIR\DimoboxCheck.exe"
 Delete "$INSTDIR\DimoboxHost.exe"
 Delete "$INSTDIR\DimoboxVPNClient.exe"
 Delete "$INSTDIR\enroll.exe"
 Delete "$INSTDIR\GPL-3.0.txt"
 Delete "$INSTDIR\LICENSE-cJSON.txt"
 Delete "$INSTDIR\LICENSE-core.txt"
 Delete "$INSTDIR\LICENSE-Go.txt"
 Delete "$INSTDIR\LICENSE-MbedTLS.txt"
 Delete "$INSTDIR\LICENSE-MPL-2.0.txt"
 Delete "$INSTDIR\LICENSE-Tailscale.txt"
 Delete "$INSTDIR\LICENSE-TgBridge.txt"
 Delete "$INSTDIR\LICENSE-Zapret.txt"
 Delete "$INSTDIR\OpenRad\engine.jar"
 Delete "$INSTDIR\OpenRad\KOTLIN-LICENSE.txt"
 Delete "$INSTDIR\OpenRad\kotlin.jar"
 Delete "$INSTDIR\OpenRad\OPENRAD-LICENSE.txt"
 Delete "$INSTDIR\OpenRad\RadTap.exe"
 Delete "$INSTDIR\README.txt"
 Delete "$INSTDIR\TgBridge.exe"
 ; Remove just the runtime selected on this installation, leaving other files alone.
 ${If} $Driver != ""
   Delete "$INSTDIR\OpenRad\runtime\ASSEMBLY_EXCEPTION"
   Delete "$INSTDIR\OpenRad\runtime\DISCLAIMER"
   Delete "$INSTDIR\OpenRad\runtime\LICENSE"
   Delete "$INSTDIR\OpenRad\runtime\readme.txt"
   Delete "$INSTDIR\OpenRad\runtime\release"
   Delete "$INSTDIR\OpenRad\runtime\THIRD_PARTY_README"
   Delete "$INSTDIR\OpenRad\runtime\Welcome.html"
   Delete "$INSTDIR\OpenRad\runtime\bin\awt.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\dt_shmem.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\dt_socket.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\fontmanager.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\freetype.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\hprof.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\instrument.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\j2pcsc.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\j2pkcs11.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\jaas_nt.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\jabswitch.exe"
   Delete "$INSTDIR\OpenRad\runtime\bin\java_crw_demo.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\java-rmi.exe"
   Delete "$INSTDIR\OpenRad\runtime\bin\java.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\java.exe"
   Delete "$INSTDIR\OpenRad\runtime\bin\JavaAccessBridge-32.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\JavaAccessBridge.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\javaw.exe"
   Delete "$INSTDIR\OpenRad\runtime\bin\jawt.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\JAWTAccessBridge-32.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\JAWTAccessBridge.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\jdwp.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\jfr.exe"
   Delete "$INSTDIR\OpenRad\runtime\bin\jjs.exe"
   Delete "$INSTDIR\OpenRad\runtime\bin\jli.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\jpeg.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\jsdt.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\jsound.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\jsoundds.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\keytool.exe"
   Delete "$INSTDIR\OpenRad\runtime\bin\kinit.exe"
   Delete "$INSTDIR\OpenRad\runtime\bin\klist.exe"
   Delete "$INSTDIR\OpenRad\runtime\bin\ktab.exe"
   Delete "$INSTDIR\OpenRad\runtime\bin\lcms.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\management.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\mlib_image.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\net.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\nio.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\npt.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\orbd.exe"
   Delete "$INSTDIR\OpenRad\runtime\bin\pack200.exe"
   Delete "$INSTDIR\OpenRad\runtime\bin\policytool.exe"
   Delete "$INSTDIR\OpenRad\runtime\bin\rmid.exe"
   Delete "$INSTDIR\OpenRad\runtime\bin\rmiregistry.exe"
   Delete "$INSTDIR\OpenRad\runtime\bin\servertool.exe"
   Delete "$INSTDIR\OpenRad\runtime\bin\splashscreen.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\sunec.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\sunmscapi.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\tnameserv.exe"
   Delete "$INSTDIR\OpenRad\runtime\bin\unpack.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\unpack200.exe"
   Delete "$INSTDIR\OpenRad\runtime\bin\verify.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\w2k_lsa_auth.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\WindowsAccessBridge-32.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\WindowsAccessBridge.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\zip.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\client\jvm.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\client\Xusage.txt"
   Delete "$INSTDIR\OpenRad\runtime\lib\accessibility.properties"
   Delete "$INSTDIR\OpenRad\runtime\lib\calendars.properties"
   Delete "$INSTDIR\OpenRad\runtime\lib\charsets.jar"
   Delete "$INSTDIR\OpenRad\runtime\lib\classlist"
   Delete "$INSTDIR\OpenRad\runtime\lib\content-types.properties"
   Delete "$INSTDIR\OpenRad\runtime\lib\currency.data"
   Delete "$INSTDIR\OpenRad\runtime\lib\flavormap.properties"
   Delete "$INSTDIR\OpenRad\runtime\lib\fontconfig.bfc"
   Delete "$INSTDIR\OpenRad\runtime\lib\fontconfig.properties.src"
   Delete "$INSTDIR\OpenRad\runtime\lib\hijrah-config-umalqura.properties"
   Delete "$INSTDIR\OpenRad\runtime\lib\jce.jar"
   Delete "$INSTDIR\OpenRad\runtime\lib\jfr.jar"
   Delete "$INSTDIR\OpenRad\runtime\lib\jsse.jar"
   Delete "$INSTDIR\OpenRad\runtime\lib\jvm.hprof.txt"
   Delete "$INSTDIR\OpenRad\runtime\lib\logging.properties"
   Delete "$INSTDIR\OpenRad\runtime\lib\management-agent.jar"
   Delete "$INSTDIR\OpenRad\runtime\lib\meta-index"
   Delete "$INSTDIR\OpenRad\runtime\lib\net.properties"
   Delete "$INSTDIR\OpenRad\runtime\lib\psfont.properties.ja"
   Delete "$INSTDIR\OpenRad\runtime\lib\psfontj2d.properties"
   Delete "$INSTDIR\OpenRad\runtime\lib\resources.jar"
   Delete "$INSTDIR\OpenRad\runtime\lib\rt.jar"
   Delete "$INSTDIR\OpenRad\runtime\lib\sound.properties"
   Delete "$INSTDIR\OpenRad\runtime\lib\tzdb.dat"
   Delete "$INSTDIR\OpenRad\runtime\lib\tzmappings"
   Delete "$INSTDIR\OpenRad\runtime\lib\cmm\CIEXYZ.pf"
   Delete "$INSTDIR\OpenRad\runtime\lib\cmm\GRAY.pf"
   Delete "$INSTDIR\OpenRad\runtime\lib\cmm\LINEAR_RGB.pf"
   Delete "$INSTDIR\OpenRad\runtime\lib\cmm\PYCC.pf"
   Delete "$INSTDIR\OpenRad\runtime\lib\cmm\sRGB.pf"
   Delete "$INSTDIR\OpenRad\runtime\lib\ext\access-bridge-32.jar"
   Delete "$INSTDIR\OpenRad\runtime\lib\ext\access-bridge.jar"
   Delete "$INSTDIR\OpenRad\runtime\lib\ext\cldrdata.jar"
   Delete "$INSTDIR\OpenRad\runtime\lib\ext\dnsns.jar"
   Delete "$INSTDIR\OpenRad\runtime\lib\ext\jaccess.jar"
   Delete "$INSTDIR\OpenRad\runtime\lib\ext\localedata.jar"
   Delete "$INSTDIR\OpenRad\runtime\lib\ext\meta-index"
   Delete "$INSTDIR\OpenRad\runtime\lib\ext\nashorn.jar"
   Delete "$INSTDIR\OpenRad\runtime\lib\ext\sunec.jar"
   Delete "$INSTDIR\OpenRad\runtime\lib\ext\sunjce_provider.jar"
   Delete "$INSTDIR\OpenRad\runtime\lib\ext\sunmscapi.jar"
   Delete "$INSTDIR\OpenRad\runtime\lib\ext\sunpkcs11.jar"
   Delete "$INSTDIR\OpenRad\runtime\lib\ext\zipfs.jar"
   Delete "$INSTDIR\OpenRad\runtime\lib\i386\jvm.cfg"
   Delete "$INSTDIR\OpenRad\runtime\lib\images\cursors\cursors.properties"
   Delete "$INSTDIR\OpenRad\runtime\lib\images\cursors\invalid32x32.gif"
   Delete "$INSTDIR\OpenRad\runtime\lib\images\cursors\win32_CopyDrop32x32.gif"
   Delete "$INSTDIR\OpenRad\runtime\lib\images\cursors\win32_CopyNoDrop32x32.gif"
   Delete "$INSTDIR\OpenRad\runtime\lib\images\cursors\win32_LinkDrop32x32.gif"
   Delete "$INSTDIR\OpenRad\runtime\lib\images\cursors\win32_LinkNoDrop32x32.gif"
   Delete "$INSTDIR\OpenRad\runtime\lib\images\cursors\win32_MoveDrop32x32.gif"
   Delete "$INSTDIR\OpenRad\runtime\lib\images\cursors\win32_MoveNoDrop32x32.gif"
   Delete "$INSTDIR\OpenRad\runtime\lib\jfr\default.jfc"
   Delete "$INSTDIR\OpenRad\runtime\lib\jfr\profile.jfc"
   Delete "$INSTDIR\OpenRad\runtime\lib\management\jmxremote.access"
   Delete "$INSTDIR\OpenRad\runtime\lib\management\jmxremote.password.template"
   Delete "$INSTDIR\OpenRad\runtime\lib\management\management.properties"
   Delete "$INSTDIR\OpenRad\runtime\lib\management\snmp.acl.template"
   Delete "$INSTDIR\OpenRad\runtime\lib\security\blacklisted.certs"
   Delete "$INSTDIR\OpenRad\runtime\lib\security\cacerts"
   Delete "$INSTDIR\OpenRad\runtime\lib\security\java.policy"
   Delete "$INSTDIR\OpenRad\runtime\lib\security\java.security"
   Delete "$INSTDIR\OpenRad\runtime\lib\security\policy\limited\local_policy.jar"
   Delete "$INSTDIR\OpenRad\runtime\lib\security\policy\limited\US_export_policy.jar"
   Delete "$INSTDIR\OpenRad\runtime\lib\security\policy\unlimited\local_policy.jar"
   Delete "$INSTDIR\OpenRad\runtime\lib\security\policy\unlimited\US_export_policy.jar"
   ${If} $Family == 4
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-core-console-l1-1-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-core-console-l1-2-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-core-datetime-l1-1-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-core-debug-l1-1-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-core-errorhandling-l1-1-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-core-fibers-l1-1-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-core-fibers-l1-1-1.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-core-file-l1-1-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-core-file-l1-2-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-core-file-l2-1-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-core-handle-l1-1-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-core-heap-l1-1-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-core-interlocked-l1-1-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-core-kernel32-legacy-l1-1-1.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-core-libraryloader-l1-1-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-core-localization-l1-2-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-core-memory-l1-1-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-core-namedpipe-l1-1-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-core-processenvironment-l1-1-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-core-processthreads-l1-1-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-core-processthreads-l1-1-1.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-core-profile-l1-1-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-core-rtlsupport-l1-1-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-core-string-l1-1-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-core-synch-l1-1-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-core-synch-l1-2-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-core-sysinfo-l1-1-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-core-sysinfo-l1-2-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-core-timezone-l1-1-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-core-util-l1-1-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\API-MS-Win-core-xstate-l2-1-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-crt-conio-l1-1-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-crt-convert-l1-1-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-crt-environment-l1-1-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-crt-filesystem-l1-1-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-crt-heap-l1-1-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-crt-locale-l1-1-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-crt-math-l1-1-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-crt-multibyte-l1-1-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-crt-private-l1-1-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-crt-process-l1-1-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-crt-runtime-l1-1-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-crt-stdio-l1-1-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-crt-string-l1-1-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-crt-time-l1-1-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\api-ms-win-crt-utility-l1-1-0.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\j2gss.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\msvcp140.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\sspi_bridge.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\ucrtbase.dll"
   Delete "$INSTDIR\OpenRad\runtime\bin\vcruntime140.dll"
   ${Else}
   Delete "$INSTDIR\OpenRad\runtime\CLASSPATH_EXCEPTION_NOTE"
   Delete "$INSTDIR\OpenRad\runtime\bin\msvcr100.dll"
   Delete "$INSTDIR\OpenRad\runtime\lib\crs-agent.jar"
   Delete "$INSTDIR\OpenRad\runtime\lib\ext\legacy8ujsse.jar"
   Delete "$INSTDIR\OpenRad\runtime\lib\ext\openjsse.jar"
   Delete "$INSTDIR\OpenRad\runtime\lib\security\legacy8ujsse.security"
   Delete "$INSTDIR\OpenRad\runtime\lib\security\openjsse.security"
   ${EndIf}
   RMDir "$INSTDIR\OpenRad\runtime\lib\security\policy\unlimited"
   RMDir "$INSTDIR\OpenRad\runtime\lib\security\policy\limited"
   RMDir "$INSTDIR\OpenRad\runtime\lib\security\policy"
   RMDir "$INSTDIR\OpenRad\runtime\lib\security"
   RMDir "$INSTDIR\OpenRad\runtime\lib\management"
   RMDir "$INSTDIR\OpenRad\runtime\lib\jfr"
   RMDir "$INSTDIR\OpenRad\runtime\lib\images\cursors"
   RMDir "$INSTDIR\OpenRad\runtime\lib\images"
   RMDir "$INSTDIR\OpenRad\runtime\lib\i386"
   RMDir "$INSTDIR\OpenRad\runtime\lib\ext"
   RMDir "$INSTDIR\OpenRad\runtime\lib\cmm"
   RMDir "$INSTDIR\OpenRad\runtime\lib\applet"
   RMDir "$INSTDIR\OpenRad\runtime\lib"
   RMDir "$INSTDIR\OpenRad\runtime\bin\client"
   RMDir "$INSTDIR\OpenRad\runtime\bin"
   RMDir "$INSTDIR\OpenRad\runtime"
 ${EndIf}
 RMDir "$INSTDIR\OpenRad"
 Delete "$INSTDIR\DimoboxDrivers.exe"
 Delete "$DESKTOP\Dimobox VPN 5.1.2.lnk"
 Delete "$SMPROGRAMS\Dimobox VPN 5.1.2\Dimobox VPN.lnk"
 ${If} $Driver == "9.9.2_3"
   Delete "$SMPROGRAMS\Dimobox VPN 5.1.2\TAP-Windows 9.9.2_3.lnk"
 ${ElseIf} $Driver == "9.21.2"
   Delete "$SMPROGRAMS\Dimobox VPN 5.1.2\TAP-Windows 9.21.2.lnk"
 ${EndIf}
 Delete "$SMPROGRAMS\Dimobox VPN 5.1.2\Инструкция.lnk"
 Delete "$SMPROGRAMS\Dimobox VPN 5.1.2\Удалить.lnk"
 ${If} $Family >= 3
   Delete "$SMPROGRAMS\Dimobox VPN 5.1.2\Дополнения.lnk"
 ${EndIf}
 RMDir "$SMPROGRAMS\Dimobox VPN 5.1.2"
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
