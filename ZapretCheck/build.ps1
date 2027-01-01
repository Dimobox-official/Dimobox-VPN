[CmdletBinding()]
param(
    [string] $Toolchain=(Join-Path $PSScriptRoot '..\tools\w64devkit\bin'),
    [string] $OutputDir=(Join-Path $PSScriptRoot '..\..\outputs')
)
$ErrorActionPreference='Stop'
$bin=(Resolve-Path -LiteralPath $Toolchain).Path
$src=(Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..\app47\src')).Path
$null=New-Item -ItemType Directory -Path $OutputDir -Force
$exe=Join-Path $OutputDir 'Dimobox-Zapret-Check-1.0.exe'
$obj=Join-Path $OutputDir 'ZapretCheck.res.o'
$old=$env:Path
try {
    $env:Path=$bin+';'+$env:Path
    $machine=& "$bin\gcc.exe" -dumpmachine
    if($machine -notmatch '^i[3-6]86-'){throw 'Use the i686 build of w64devkit.'}
    & "$bin\windres.exe" -I $src "$PSScriptRoot\check.rc" -o $obj
    if($LASTEXITCODE){throw 'Resource compiler failed.'}
    & "$bin\gcc.exe" -Os -s -mwindows -D_WIN32_WINNT=0x0601 '-Wl,--major-subsystem-version,5,--minor-subsystem-version,0,--major-os-version,5,--minor-os-version,0' "$PSScriptRoot\check.c" $obj -ladvapi32 -lcomdlg32 -lgdi32 -o $exe
    if($LASTEXITCODE){throw 'Build failed.'}
    Get-FileHash -LiteralPath $exe
} finally {
    $env:Path=$old
}
