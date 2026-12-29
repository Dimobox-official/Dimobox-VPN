$ErrorActionPreference='Stop'
$fx=Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319'
if(!(Test-Path "$fx\csc.exe")){ $fx=Join-Path $env:WINDIR 'Microsoft.NET\Framework\v4.0.30319' }
Push-Location $PSScriptRoot
try {
    $out=Join-Path $PSScriptRoot '..\app47\Link'
    $null=New-Item $out -ItemType Directory -Force
    $base=@('Relay.cs','Budget.cs','Endpoints.cs','SshRoute.cs','TunRoute.cs','Session.cs','Wifi.cs','WifiNetwork.cs','SystemRoute.cs')
    & "$fx\csc.exe" /langversion:5 /codepage:65001 /nologo /target:winexe /optimize+ /platform:anycpu "/out:$out\DimoboxLink.exe" "/r:$fx\WPF\PresentationFramework.dll" "/r:$fx\WPF\PresentationCore.dll" "/r:$fx\WPF\WindowsBase.dll" "/r:$fx\System.Xaml.dll" /resource:Main.xaml,Main.xaml "/win32icon:..\app47\src\swift.ico" @base App.cs
    if($LASTEXITCODE){throw 'Link compilation failed'}
    Copy-Item README.txt -Destination $out -Force
    $test=Join-Path $env:TEMP ('DimoboxTests-'+[guid]::NewGuid().ToString('N')+'.exe')
    foreach($name in 'RelayTests','Checks','WifiNetworkTests','WifiTests','SystemRouteTests','Benchmark'){
        & "$fx\csc.exe" /langversion:5 /codepage:65001 /nologo /target:exe /optimize+ /platform:anycpu "/out:$test" @base "$name.cs"
        if($LASTEXITCODE){throw "Build failed $name"}
        & $test
        if($LASTEXITCODE){throw "Test failed $name"}
        Remove-Item -LiteralPath $test
    }
} finally { Pop-Location }
