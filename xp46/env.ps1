$env:GOROOT="$PSScriptRoot\..\go";$env:GOPATH="$PSScriptRoot\..\gopath";$env:GOCACHE="$PSScriptRoot\..\gocache";$env:GOTOOLCHAIN="local";$env:CGO_ENABLED='0';$env:GOARCH='386';$env:PATH="$env:GOROOT\bin;$PSScriptRoot\..\tools\w64devkit\bin;$env:PATH"; $env:GOPROXY='off'
function Set-XpImage($p){
$b=[IO.File]::ReadAllBytes($p)
$off=[BitConverter]::ToInt32($b,60)+24
if([BitConverter]::ToUInt16($b,$off) -ne 267){throw 'PE32'}
foreach($i in 40,48){$b[$off+$i]=5;$b[$off+$i+2]=1}
[IO.File]::WriteAllBytes($p,$b)
}
