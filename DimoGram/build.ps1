$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$env:GOARCH='386'
$env:GO386='softfloat'
$env:CGO_ENABLED='0'
windres ui.rc -o ui.syso
if($LASTEXITCODE){throw 'resource compilation'}
$out='../../outputs/DimoGram.exe'
$overlay='../core45/overlay50.json'
if(!(Test-Path $overlay)){$overlay='../../work/box/overlay50.json'}
go.exe build -overlay $overlay -trimpath -ldflags "-s -w -H windowsgui" -o $out .
if($LASTEXITCODE){throw 'compilation'}
$b=[IO.File]::ReadAllBytes((Resolve-Path $out))
$p=[BitConverter]::ToInt32($b,60)+24
if([BitConverter]::ToUInt16($b,$p) -ne 267){throw 'PE32 expected'}
foreach($offset in 40,48){[BitConverter]::GetBytes([int]5).CopyTo($b,$p+$offset)}
[IO.File]::WriteAllBytes((Resolve-Path $out),$b)
$p=Start-Process $out -WindowStyle Hidden -ArgumentList '--test' -PassThru
if(!$p.WaitForExit(6000) -or $p.ExitCode){throw 'self test'}
Copy-Item $out ../app47/DimoGram.exe
if(Test-Path ../../work/app47){Copy-Item $out ../../work/app47/DimoGram.exe}
'UI OK'
