@echo off
cd /d D:\lab
ver
start /min echo44.exe
start /min box.exe run -c server.json
ping -n 6 127.0.0.1 >nul
fulltest.exe
ztest.exe
echo Zapret local test result %errorlevel%
cd /d D:\
start "" DimoboxVPNClient.exe --zap-start
check.exe
pause
