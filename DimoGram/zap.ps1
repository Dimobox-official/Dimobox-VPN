$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$m="$pwd\..\..\work\mbedtls-3.6.8"
$src='../app47/src'
$dst='../../outputs/Zapret2000'
New-Item -ItemType Directory -Force $dst|Out-Null
(Get-Content "$src/zui46.h" -Raw).Replace('DimoboxZapretXP46','DimoboxZapretStandalone').Replace('Zapret XP','Zapret 2000').Replace('DimoboxVPNClient.exe','Zapret2000.exe').Replace('Dimobox\\ZapretXP','Dimobox\\Zapret2000')|Set-Content standalone.h -Encoding utf8
windres zap2000.rc -o zap.o
if($LASTEXITCODE){throw 'resources'}
gcc -Os -D_WIN32_WINNT=0x0501 -DMBEDTLS_NO_PLATFORM_ENTROPY -DMBEDTLS_ENTROPY_HARDWARE_ALT -DMBEDTLS_THREADING_C -DMBEDTLS_THREADING_ALT -s -mwindows '-Wl,--major-subsystem-version,5,--minor-subsystem-version,0,--major-os-version,5,--minor-os-version,0' "-I$m/include" "-L$m/library" "-I$src" zap2000.c "$src/cJSON.c" zap.o -liphlpapi -lshell32 -lmbedtls -lmbedx509 -lmbedcrypto -lws2_32 -ladvapi32 -lcrypt32 -lcomdlg32 -lgdi32 -lpsapi -o "$dst/Zapret2000.exe"
if($LASTEXITCODE){throw 'build'}
Copy-Item ../../work/app47/cacert.pem,../app47/LICENSE-Zapret.txt $dst
$p=Start-Process "$dst/Zapret2000.exe" -WindowStyle Hidden -ArgumentList '--test' -PassThru -Wait
if($p.ExitCode){throw "SOCKS test $($p.ExitCode)"}
'SOCKS OK'
