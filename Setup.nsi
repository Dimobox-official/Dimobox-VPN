Unicode true
!include "MUI2.nsh"
Name "Dimobox XP 4.6"
OutFile "..\..\outputs\Dimobox-4.6-XP-x86-Setup.exe"
InstallDir "$LOCALAPPDATA\Dimobox XP 4.6"
RequestExecutionLevel user
SetCompressor /SOLID lzma
Icon "..\xp46\src\dimobox-vpn.ico"
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "Russian"
Section
SetOutPath "$INSTDIR"
File "Dimobox-4.6-XP-x86\*.exe"
File "Dimobox-4.6-XP-x86\cacert.pem"
File "Dimobox-4.6-XP-x86\LICENSE*.txt"
File "Dimobox-4.6-XP-x86\GPL-3.0.txt"
File "Dimobox-4.6-XP-x86\README.txt"
File "Dimobox-4.6-XP-x86\LanGateway.ps1"
WriteUninstaller "$INSTDIR\Uninstall.exe"
CreateShortcut "$DESKTOP\Dimobox XP 4.6.lnk" "$INSTDIR\DimoboxVPNClient.exe"
CreateShortcut "$SMPROGRAMS\Dimobox XP 4.6.lnk" "$INSTDIR\DimoboxVPNClient.exe"
WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\DimoboxXP46" "DisplayName" "Dimobox XP 4.6"
WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\DimoboxXP46" "UninstallString" '"$INSTDIR\Uninstall.exe"'
SectionEnd
Section "Uninstall"
ReadRegStr $0 HKCU "Software\Microsoft\Windows\CurrentVersion\Run" "DimoboxZapretXP46"
StrCmp $0 '"$INSTDIR\DimoboxVPNClient.exe" --zap-start' 0 +2
DeleteRegValue HKCU "Software\Microsoft\Windows\CurrentVersion\Run" "DimoboxZapretXP46"
Delete "$INSTDIR\LICENSE-Zapret.txt"
Delete "$DESKTOP\Dimobox XP 4.6.lnk"
Delete "$SMPROGRAMS\Dimobox XP 4.6.lnk"
DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\DimoboxXP46"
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
Delete "$INSTDIR\README.txt"
Delete "$INSTDIR\LanGateway.ps1"
Delete "$INSTDIR\TgBridge.exe"
Delete "$INSTDIR\Uninstall.exe"
RMDir "$INSTDIR"
SectionEnd


