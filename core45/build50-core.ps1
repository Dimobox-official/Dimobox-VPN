$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$zip="$PWD\go1.24.13.windows-amd64.zip"
if((Get-FileHash $zip).Hash -ne '40b16bc8f00540a2cb02dff4de72b73e966fdd8d65f95e33d8e4080b48a2459a'){throw "Incorrect Go release"}
if(Test-Path go){throw 'Use a fresh build directory'}
[IO.Compression.ZipFile]::ExtractToDirectory($zip,$PWD.Path)
$env:GOROOT="$PWD\go";$env:GOPATH="$PWD\gopath";$env:GOCACHE="$PWD\gocache";$env:GOTOOLCHAIN="local";$env:CGO_ENABLED='0';$env:GOARCH='386';$env:PATH="$env:GOROOT\bin;$PWD\tools\w64devkit\bin;$env:PATH";
& ./patch.ps1
$env:GOPROXY=([Uri]"$PWD\modules\").AbsoluteUri.TrimEnd('/')
go.exe mod download github.com/sagernet/tailscale github.com/sagernet/sing-box github.com/sagernet/wireguard-go
if($LASTEXITCODE){throw 'download'}
$mod="$env:GOPATH\pkg\mod\github.com\sagernet\sing-box@v1.12.25"
$net="$mod\route\network.go"
$replacements=@{}
$replacements[$net]="$PWD\network.go"
(Get-Content $net -Raw).Replace('usePlatformDefaultInterfaceMonitor :=','if !routeOptions.AutoDetectInterface && nm.platformInterface==nil{return nm,nil}
 usePlatformDefaultInterfaceMonitor :=')|Set-Content network.go
$ipc="$env:GOPATH\pkg\mod\github.com\sagernet\wireguard-go@v0.0.1-beta.7\ipc\uapi_windows.go"
$replacements[$ipc]="$PWD\uapi_windows.go"
(Get-Content $ipc -Raw).Replace('panic(err)','UAPISecurityDescriptor=nil').Replace('listener, err := (&namedpipe.ListenConfig{','if UAPISecurityDescriptor==nil{return nil,windows.ERROR_NOT_SUPPORTED}
 listener, err := (&namedpipe.ListenConfig{')|Set-Content uapi_windows.go
$local="$mod\dns\transport\local"
$replacements["$local\resolv_windows.go"]="$PWD\resolv_windows.go"
(Get-Content "$local\resolv_windows.go" -Raw).Replace('networkManager != nil {','networkManager != nil && networkManager.InterfaceMonitor() != nil {').Replace("if err != nil {`n`t`treturn nil`n`t}", "if err != nil {`n`t`treturn conf`n`t}") | Set-Content resolv_windows.go
$replacements["$local\local.go"]="$PWD\local.go"
$native=@"
        network := "ip4"
        if question.Qtype == mDNS.TypeAAAA { network = "ip6" }
        ips, err := net.DefaultResolver.LookupNetIP(ctx, network, dns.FqdnToDomain(question.Name))
        if err != nil { return nil, err }
        return dns.FixedResponse(message.Id, question, ips, C.DefaultDNSTTL), nil
    }
    systemConfig := getSystemDNSConfig(t.ctx)
"@
$s=(Get-Content "$local\local.go" -Raw).Replace('"math/rand"','"math/rand"
 "net"') -replace '\}\s+systemConfig := getSystemDNSConfig\(t.ctx\)', $native
$s | Set-Content local.go
gofmt.exe -w local.go resolv_windows.go

$bind="$env:GOPATH\pkg\mod\github.com\sagernet\wireguard-go@v0.0.1-beta.7\conn\bind_std.go"
$replacements[$bind]="$PWD\bind_std.go"
$replacement=@"
    v4port := port
    v6conn, port, err = listenNet(s.listener, "udp6", port)
    // Windows without IPv6 returns Winsock errors instead of POSIX EAFNOSUPPORT.
    if v4conn != nil && v6conn == nil && (errors.Is(err, syscall.EAFNOSUPPORT) ||
        errors.Is(err, syscall.Errno(10047)) || errors.Is(err, syscall.Errno(10043)) ||
        errors.Is(err, syscall.Errno(10045)) || errors.Is(err, syscall.Errno(10049))) {
        port, err = v4port, nil
    }
"@
(Get-Content $bind -Raw).Replace('v6conn, port, err = listenNet(s.listener, "udp6", port)', $replacement) | Set-Content bind_std.go
gofmt.exe -w bind_std.go

$send='_, _, err = conn.WriteMsgUDP(msg.Buffers[0], msg.OOB, msg.Addr.(*net.UDPAddr))'
$receive='msg.N, msg.NN, _, msg.Addr, err = conn.ReadMsgUDP(msg.Buffers[0], msg.OOB)'
$s=Get-Content bind_std.go -Raw
if(!$s.Contains($send) -or !$s.Contains($receive)){throw "unexpected bind source"}
$s.Replace($send,'_, err = conn.WriteToUDP(msg.Buffers[0], msg.Addr.(*net.UDPAddr))').Replace($receive,'msg.NN = 0
 msg.N, msg.Addr, err = conn.ReadFromUDP(msg.Buffers[0])') | Set-Content bind_std.go
gofmt.exe -w bind_std.go

$ts=(Get-Item "$env:GOPATH\pkg\mod\github.com\sagernet\tailscale@*").FullName
$replacements["$ts\net\netmon\interfaces_windows.go"]="$PWD\interfaces47.go"
$replacements["$ts\net\netmon\netmon_windows.go"]="$PWD\monitor47.go"
$replacements["$ts\net\netns\netns_windows.go"]="$PWD\netns47.go"
$replacements["$mod\protocol\tailscale\endpoint.go"]="$PWD\endpoint47.go"
$replacements["$env:GOROOT\src\syscall\syscall_windows.go"]="$PWD\truncate47.go"
$replacements["$env:GOROOT\src\os\dir_windows.go"]="$PWD\dir47.go"
@{Replace=$replacements}|ConvertTo-Json|Set-Content overlay.json
go.exe mod download github.com/sagernet/sing-tun
if($LASTEXITCODE){throw 'sing-tun'}
Copy-Item "$env:GOPATH\pkg\mod\github.com\sagernet\sing-tun@v0.7.13" tun45 -Recurse
Copy-Item tap45.go tun45/tun_windows.go -Force
Copy-Item go.mod mod45.mod
Copy-Item go.sum mod45.sum
Add-Content mod45.mod "replace github.com/sagernet/sing-tun => ./tun45"
node port50.cjs
if($LASTEXITCODE){throw 'Windows 2000 overlay'}
go.exe build '-modfile=mod45.mod' -overlay overlay50.json -p 6 -tags "with_quic,with_utls,with_wireguard,with_gvisor,with_tailscale" -trimpath -ldflags "-s -w" -o boxB.exe github.com/sagernet/sing-box/cmd/sing-box
if($LASTEXITCODE){throw 'build'}
$root=$PWD
$b=[IO.File]::ReadAllBytes("$PWD\boxB.exe")
$off=[BitConverter]::ToInt32($b,60)+24
if([BitConverter]::ToUInt16($b,$off) -ne 267){throw 'PE32'}
foreach($i in 40,48){$b[$off+$i]=5;$b[$off+$i+2]=0}
[IO.File]::WriteAllBytes("$root\box.exe",$b)











