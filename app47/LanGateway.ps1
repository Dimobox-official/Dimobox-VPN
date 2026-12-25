# Windows PowerShell 5.1+ / PowerShell 7
[CmdletBinding()]
param(
 [Parameter(Mandatory=$true)][ipaddress]$LanIP,
 [Parameter(Mandatory=$true)][ipaddress]$XpIP,
 [Parameter(Mandatory=$true)][ipaddress]$PeerIP,
 [Parameter(Mandatory=$true)][ValidateRange(1,65535)][int]$PeerPort,
 [ValidateRange(1024,65535)][int]$ListenPort=18445,
 [switch]$CheckOnly
)
$ErrorActionPreference='Stop'
function Test-PrivateIPv4([ipaddress]$ip){
 $b=$ip.GetAddressBytes()
 return $b.Length -eq 4 -and ($b[0] -eq 10 -or ($b[0] -eq 172 -and $b[1] -ge 16 -and $b[1] -le 31) -or ($b[0] -eq 192 -and $b[1] -eq 168))
}
if(!$CheckOnly){
 if(!(Test-PrivateIPv4 $LanIP) -or !(Test-PrivateIPv4 $XpIP) -or $LanIP.Equals($XpIP)){throw 'Specify separate private IPv4 addresses of the gateway and XP.'}
 $b=$PeerIP.GetAddressBytes()
 if($b.Length -ne 4 -or $b[0] -in 0,127,169 -or $b[0] -ge 224 -or $PeerIP.Equals($XpIP)){throw 'Invalid remote peer.'}
 $onLan=$false;$onVPN=$false
 foreach($nic in [Net.NetworkInformation.NetworkInterface]::GetAllNetworkInterfaces()){
  if($nic.OperationalStatus -ne 'Up'){continue}
  foreach($addr in $nic.GetIPProperties().UnicastAddresses){
   if($addr.Address.AddressFamily -ne 'InterNetwork'){continue}
   if($addr.Address.Equals($PeerIP)){throw 'Select a remote peer, not the gateway.'}
   $mask=$addr.IPv4Mask.GetAddressBytes()
   $a=$addr.Address.GetAddressBytes()
   $samePeer=$true;$sameXP=$true
   for($i=0;$i -lt 4;$i++){
    if(($b[$i] -band $mask[$i]) -ne ($a[$i] -band $mask[$i])){$samePeer=$false}
    if(($XpIP.GetAddressBytes()[$i] -band $mask[$i]) -ne ($a[$i] -band $mask[$i])){$sameXP=$false}
   }
   if($addr.Address.Equals($LanIP) -and $sameXP -and !$samePeer){$onLan=$true}
   if($samePeer -and ($nic.Description -match 'ZeroTier|Radmin') -and !$addr.Address.Equals($LanIP)){$onVPN=$true;$vpnIP=$addr.Address.ToString()}
  }
 }
 if(!$onLan -or !$onVPN){throw 'XP must be on your LAN and the peer on a separate connected Radmin or ZeroTier subnet.'}
}else{
 if(!$LanIP.Equals([ipaddress]::Loopback) -or !$XpIP.Equals([ipaddress]::Loopback) -or !$PeerIP.Equals([ipaddress]::Loopback)){throw 'Offline checks use 127.0.0.1 only.'}
 $vpnIP='127.0.0.1'
}
$bytes=New-Object byte[] 24
$rng=[Security.Cryptography.RandomNumberGenerator]::Create()
try{$rng.GetBytes($bytes)}finally{$rng.Dispose()}
$secret=[Convert]::ToBase64String($bytes).Replace('+','-').Replace('/','_')
$cfg=@{
 log=@{level='error'}
 inbounds=@(@{type='shadowsocks';listen=$LanIP.ToString();listen_port=$ListenPort;method='aes-256-gcm';password=$secret})
 outbounds=@(@{type='direct';tag='peer';inet4_bind_address=$vpnIP})
 route=@{rules=@(
 @{source_ip_cidr=@("$XpIP/32");ip_cidr=@("$PeerIP/32");port=@($PeerPort);action='route';outbound='peer'},
 @{action='reject';method='drop'}
 )}
}
$json=$cfg|ConvertTo-Json -Depth 10 -Compress
$exe=Join-Path $PSScriptRoot 'box.exe'
if((Get-FileHash $exe -Algorithm SHA256).Hash -ne '0A6121C9807FEF700A2AD36378AF54FA77FA1DD37109957789DEE6C6E191C808'){throw 'Unexpected box.exe'}
$json | & $exe check -c stdin
if($LASTEXITCODE){throw 'Configuration rejected'}
if($CheckOnly){Write-Output 'Gateway config OK';return}
Write-Host "XP $XpIP -> $LanIP port $ListenPort -> $PeerIP port $PeerPort (TCP/UDP)"
if((Read-Host 'Type START to allow this one connection through your VPN adapter') -cne 'START'){return}
$credentials=[Convert]::ToBase64String([Text.Encoding]::ASCII.GetBytes("aes-256-gcm:"+$secret)).TrimEnd('=').Replace('+','-').Replace('/','_')
Write-Host 'Private one-session link for your XP computer. Do not share.'
Write-Host ("ss://"+$credentials+"@"+$LanIP.ToString()+":"+$ListenPort)
Write-Host 'Keep this window open. Ctrl+C stops the gateway.'
$json | & $exe run -c stdin







