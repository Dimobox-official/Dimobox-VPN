[CmdletBinding()]
param(
    [string] $Toolchain = (Join-Path $PSScriptRoot 'tools\w64devkit\bin'),
    [string] $OutputRoot = (Join-Path $PSScriptRoot '..\outputs'),
    [switch] $Render
)
# Local regression checks. No external traffic, elevation or real network drivers.
$ErrorActionPreference = 'Stop'
$bin = (Resolve-Path -LiteralPath $Toolchain).Path
$src = Join-Path $PSScriptRoot 'app47\src'
$mb = Join-Path $PSScriptRoot 'mbedtls-3.6.8'
$gcc = Join-Path $bin 'gcc.exe'
$windres = Join-Path $bin 'windres.exe'
$previousPath = $env:Path
$work = [IO.Path]::GetFullPath((Join-Path $OutputRoot ('QA510-' + [guid]::NewGuid().ToString('N'))))
if ([Environment]::OSVersion.Version -lt [version]'6.1') {
    throw 'The full presence and fallback tests require Windows 7 or later.'
}
foreach ($file in $gcc,$windres,"$mb\library\libmbedcrypto.a","$src\ui.rc") {
    if (-not (Test-Path -LiteralPath $file -PathType Leaf)) { throw "Missing dependency $file" }
}
$null = New-Item -ItemType Directory -Path $work
$null = New-Item -ItemType Directory -Path "$work\Flowseal\bin","$work\no-pack"
# Empty placeholder solely for the executable presence check in flowAvailable().
$null = New-Item -ItemType File -Path "$work\Flowseal\bin\winws2.exe"
Write-Output "Test files: $work"
Push-Location -LiteralPath $work
try {
    $env:Path = $bin + ';' + $previousPath
    & $windres -I $src "$src\ui.rc" -o "$work\ui.o"
    if ($LASTEXITCODE) { throw 'Resource build failed' }
    $common = @('-Os','-s','-D_WIN32_WINNT=0x0501','-DMBEDTLS_NO_PLATFORM_ENTROPY',
        '-DMBEDTLS_ENTROPY_HARDWARE_ALT','-DMBEDTLS_THREADING_C','-DMBEDTLS_THREADING_ALT',
        '-DCJSON_NESTING_LIMIT=16',"-I$mb\include","-I$src","-L$mb\library")
    $libs = @("$src\cJSON.c","$work\ui.o",'-liphlpapi','-lshell32','-lmbedtls','-lmbedx509',
        '-lmbedcrypto','-lws2_32','-ladvapi32','-lcrypt32','-lcomdlg32','-lgdi32','-lpsapi')
    foreach ($test in 'uitest510','dialogtest510','errortest510','subscriptiontest511') {
        & $gcc @common "$PSScriptRoot\$test.c" @libs -o "$work\$test.exe"
        if ($LASTEXITCODE) { throw "Build failed for $test" }
        if ($test -eq 'uitest510') {
            Copy-Item -LiteralPath "$work\$test.exe" -Destination "$work\no-pack\"
            & "$work\no-pack\$test.exe" --no-pack
            if ($LASTEXITCODE) { throw "Missing pack test failed ($LASTEXITCODE)" }
            if ($Render) { & "$work\$test.exe" } else { & "$work\$test.exe" --check }
        } else { & "$work\$test.exe" }
        if ($LASTEXITCODE) { throw "$test failed ($LASTEXITCODE)" }
    }
} finally {
    $env:Path = $previousPath
    Pop-Location
}
