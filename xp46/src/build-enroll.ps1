param([Parameter(Mandatory=$true)][string]$sdk)
$ErrorActionPreference='Stop'
# Run inside Dimobox41 with the locally patched Go SDK from Dimobox4-Core-Source.

$env:GOROOT=(Resolve-Path $sdk).Path
$env:GOTOOLCHAIN="local"
$env:GOARCH="386"
$env:CGO_ENABLED="0"
$env:GOOS="windows"
& "$env:GOROOT\bin\go.exe" test src/enroll.go src/enroll_test.go
if($LASTEXITCODE){throw "Offline tests"}
& "$env:GOROOT\bin\go.exe" build -trimpath -ldflags "-s -w" -o enroll-raw.exe src/enroll.go
if($LASTEXITCODE){throw "Build failed"}
$b=[IO.File]::ReadAllBytes("$PWD\enroll-raw.exe")
$off=[BitConverter]::ToInt32($b,60)+24
if([BitConverter]::ToUInt16($b,$off) -ne 267){throw 'PE32'}
foreach($i in 40,48){$b[$off+$i]=5;$b[$off+$i+2]=1}
[IO.File]::WriteAllBytes("$PWD\enroll-rebuilt.exe",$b)
Get-FileHash enroll-rebuilt.exe
