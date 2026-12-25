$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$env:GOROOT="$PWD\core45\go";$env:GOPATH="$PWD\core45\gopath";$env:GOCACHE="$PWD\core45\gocache"
$env:GOTOOLCHAIN='local';$env:CGO_ENABLED='0';$env:GOARCH='386';$env:GOPROXY='off'
$env:PATH="$env:GOROOT\bin;$env:PATH"
$o="$PWD\core45\overlay50.json";$d="$PWD\core45\port50"
go.exe build -overlay $o -trimpath -ldflags "-s -w" -o "$d/enroll.exe" app47/src/enroll.go
if($LASTEXITCODE){throw 'enroll'}
Push-Location xp46/telegram-proxy-HEAD
$old386=$env:GO386
$env:GO386='softfloat'
try {
 go.exe build -overlay $o -trimpath -ldflags "-s -w" -o "$d/TgBridge.exe" .
 if($LASTEXITCODE){throw 'TgBridge'}
} finally {$env:GO386=$old386;Pop-Location}
foreach($name in 'enroll','TgBridge'){
 $b=[IO.File]::ReadAllBytes("$d/$name.exe")
 $off=[BitConverter]::ToInt32($b,60)+24
 if([BitConverter]::ToUInt16($b,$off) -ne 267){throw 'PE32'}
 foreach($i in 40,48){$b[$off+$i]=5;$b[$off+$i+2]=0}
 [IO.File]::WriteAllBytes("$PWD/app47/$name.exe",$b)
 $target=if($name -eq 'enroll'){'app47/src/account.h'}else{'app47/src/extras.h'}
 $pattern=if($name -eq 'enroll'){'(?<=checked\(file,")[A-F0-9]{64}'}else{'(?<=tgProcess\|\|!checked\(file,")[A-F0-9]{64}'}
 $s=Get-Content $target -Raw
 if([regex]::Matches($s,$pattern).Count -ne 1){throw "Check SHA256 in $target"}
 Set-Content $target ($s -creplace $pattern,(Get-FileHash "app47/$name.exe").Hash) -NoNewline -Encoding utf8
}
