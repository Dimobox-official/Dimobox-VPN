$ErrorActionPreference='Stop'
$env:Path="$PSScriptRoot\tools\w64devkit\bin;$env:Path"
$m="$PSScriptRoot\mbedtls-3.6.8"
Set-Location "$PSScriptRoot\xp46"
windres -I src src/ui.rc -o ../icon46.o
gcc -Os -D_WIN32_WINNT=0x0501 -DMBEDTLS_NO_PLATFORM_ENTROPY -DMBEDTLS_ENTROPY_HARDWARE_ALT -DMBEDTLS_THREADING_C -DMBEDTLS_THREADING_ALT -s -mwindows '-Wl,--major-subsystem-version,5,--minor-subsystem-version,1' "-I$m\include" "-L$m\library" -DCJSON_NESTING_LIMIT=16 src/client.c src/cJSON.c ../icon46.o -liphlpapi -lshell32 -lmbedtls -lmbedx509 -lmbedcrypto -lws2_32 -ladvapi32 -lcrypt32 -lcomdlg32 -lgdi32 -o DimoboxVPNClient.exe
if($LASTEXITCODE){throw 'client'}
gcc -Os -s -mwindows -D_WIN32_WINNT=0x0501 '-Wl,--major-subsystem-version,5,--minor-subsystem-version,1' src/host.c -lws2_32 -liphlpapi -lgdi32 -o DimoboxHost.exe
if($LASTEXITCODE){throw 'host'}


