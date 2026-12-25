$ErrorActionPreference='Stop'
$env:Path="$PSScriptRoot\tools\w64devkit\bin;$env:Path"
$m="$PSScriptRoot\mbedtls-3.6.8"
Set-Location "$PSScriptRoot\app47"
windres -I src src/ui.rc -o ../icon47.o
gcc -Os -D_WIN32_WINNT=0x0501 -DMBEDTLS_NO_PLATFORM_ENTROPY -DMBEDTLS_ENTROPY_HARDWARE_ALT -DMBEDTLS_THREADING_C -DMBEDTLS_THREADING_ALT -s '-Wl,--major-subsystem-version,5,--minor-subsystem-version,0,--major-os-version,5,--minor-os-version,0' "-I$m\include" "-L$m\library" -DCJSON_NESTING_LIMIT=16 src/sites.c -liphlpapi -lshell32 -lmbedtls -lmbedx509 -lmbedcrypto -lws2_32 -ladvapi32 -lcrypt32 -lcomdlg32 -lgdi32 -o DimoboxCheck.exe
if($LASTEXITCODE){throw 'check'}
gcc -Os -D_WIN32_WINNT=0x0501 -DMBEDTLS_NO_PLATFORM_ENTROPY -DMBEDTLS_ENTROPY_HARDWARE_ALT -DMBEDTLS_THREADING_C -DMBEDTLS_THREADING_ALT -s -mwindows '-Wl,--major-subsystem-version,5,--minor-subsystem-version,0,--major-os-version,5,--minor-os-version,0' "-I$m\include" "-L$m\library" -DCJSON_NESTING_LIMIT=16 src/client.c src/cJSON.c ../icon47.o -liphlpapi -lshell32 -lmbedtls -lmbedx509 -lmbedcrypto -lws2_32 -ladvapi32 -lcrypt32 -lcomdlg32 -lgdi32 -lpsapi -o DimoboxVPNClient.exe
if($LASTEXITCODE){throw 'client'}
windres -I src src/compat.rc -O res -o ../compat.res
windres -J res -O coff ../compat.res ../compat.o
if($LASTEXITCODE){throw "manifest"}
gcc -Os -s -mwindows -D_WIN32_WINNT=0x0501 '-Wl,--major-subsystem-version,5,--minor-subsystem-version,0,--major-os-version,5,--minor-os-version,0' src/host.c ../compat.o -lws2_32 -liphlpapi -lgdi32 -o DimoboxHost.exe
if($LASTEXITCODE){throw 'host'}



windres -I src src/risk.rc -O res -o ../risk.res
if($LASTEXITCODE){throw "risk dialog"}
windres -J res -O coff ../risk.res ../risk.o
if($LASTEXITCODE){throw "risk resource"}
g++ -std=c++14 -Os -s -static -municode -fno-exceptions -fno-rtti '-Wl,--major-subsystem-version,5,--minor-subsystem-version,0,--major-os-version,5,--minor-os-version,0' src/drivers.cpp ../risk.o ../compat.o -ladvapi32 -lsetupapi -lnewdev -lole32 -loleaut32 -lshell32 -luuid -o DimoboxDrivers.exe
if($LASTEXITCODE){throw 'driver updater'}
$env:Path="$PSScriptRoot\tools64\w64devkit\bin;$env:Path"
& "$PSScriptRoot/tools64/w64devkit/bin/windres.exe" -J res -O coff ../compat.res ../compat64.o
if($LASTEXITCODE){throw 'manifest64'}
& "$PSScriptRoot/tools64/w64devkit/bin/windres.exe" -J res -O coff ../risk.res ../risk64.o
if($LASTEXITCODE){throw 'risk64'}
& "$PSScriptRoot/tools64/w64devkit/bin/g++.exe" -std=c++14 -Os -s -static -municode -fno-exceptions -fno-rtti '-Wl,--major-subsystem-version,5,--minor-subsystem-version,2,--major-os-version,5,--minor-os-version,2' src/drivers.cpp ../risk64.o ../compat64.o -ladvapi32 -lsetupapi -lnewdev -lole32 -loleaut32 -lshell32 -luuid -o ../uni46/Drivers64.exe
if($LASTEXITCODE){throw 'x64'}

