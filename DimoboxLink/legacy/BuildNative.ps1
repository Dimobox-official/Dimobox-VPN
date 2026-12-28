param([string]$ToolRoot=(Join-Path $PSScriptRoot '..\..'))
$ErrorActionPreference='Stop'
$root=(Resolve-Path $ToolRoot).Path
$out=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..\app47\Link'))
$null=New-Item $out -ItemType Directory -Force
$old=$env:Path
Push-Location $PSScriptRoot
try {
    foreach($arch in 'x86','x64'){
        $tools=if($arch -eq 'x86'){'tools'}else{'tools64'}
        $minor=if($arch -eq 'x86'){0}else{2}
        $bin=Join-Path $root "$tools\w64devkit\bin"
        $env:Path="$bin;$old"
        $temp=Join-Path $env:TEMP ('DimoboxNative-'+[guid]::NewGuid().ToString('N'))
        & "$bin\windres.exe" -I ../../app47/src Link.rc -o "$temp.o"
        if($LASTEXITCODE){throw 'resources'}
        & "$bin\gcc.exe" -Os -s -mwindows -D_WIN32_WINNT=0x0501 -D__USE_MINGW_ANSI_STDIO=0 "-Wl,--major-subsystem-version,5,--minor-subsystem-version,$minor,--major-os-version,5,--minor-os-version,$minor" Link.c "$temp.o" -lws2_32 -lshell32 -lgdi32 -o "$out\Link$arch.exe"
        if($LASTEXITCODE){throw 'Link compilation failed'}
        & "$bin\gcc.exe" -Os -s -D_WIN32_WINNT=0x0501 -D__USE_MINGW_ANSI_STDIO=0 LoopTest.c -lws2_32 -lshell32 -lgdi32 -o "$temp.exe"
        if($LASTEXITCODE){throw 'Loop test compilation failed'}
        & "$temp.exe"
        if($LASTEXITCODE){throw "Local test failed $arch"}
        $p=Start-Process "$out\Link$arch.exe" -ArgumentList '--selftest' -WindowStyle Hidden -PassThru -Wait
        if($p.ExitCode){throw "Native test failed $arch"}
        Remove-Item -LiteralPath "$temp.o","$temp.exe"
    }
    Get-Content ..\README.txt -Encoding UTF8|Set-Content "$out\README.txt" -Encoding Unicode
} finally { Pop-Location; $env:Path=$old }
