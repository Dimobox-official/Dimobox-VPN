# Run manually after reviewing a clean build from core45/build47-core.ps1.
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$old=(Get-FileHash app47/box.exe).Hash
$new=(Get-FileHash core45/box.exe).Hash
$files='app47/src/extras.h','app47/LanGateway.ps1'
foreach($f in $files){if(!(Get-Content $f -Raw).Contains($old)){throw "Unexpected pin in $f"}}
Copy-Item core45/box.exe app47/box.exe -Force
foreach($f in $files){$src=(Get-Content $f -Raw).Replace($old,$new);Set-Content $f $src -NoNewline -Encoding utf8}
& ./build47.ps1
if($LASTEXITCODE){throw 'build'}
