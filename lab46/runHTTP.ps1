$ErrorActionPreference="Stop"
$pem=(Get-Content sample-pair.txt -Raw).Replace("`r","")
[regex]::Match($pem,'(?s)-----BEGIN CERTIFICATE-----.*?-----END CERTIFICATE-----').Value|Set-Content cacert.pem -Encoding ascii
[regex]::Match($pem,'(?s)-----BEGIN PRIVATE KEY-----.*?-----END PRIVATE KEY-----').Value|Set-Content server.key -Encoding ascii
Copy-Item cacert.pem leaf.pem
Get-Content ../xp46/cacert.pem | Add-Content cacert.pem -Encoding ascii
$id="11111111-2222-4333-8444-555555555555"
$tls=@{enabled=$true;server_name='test.invalid';certificate_path='leaf.pem';key_path='server.key'}
$types='vmess','tuic','anytls','vless','trojan','hysteria2','shadowsocks'
$i=18820;$inputs=@();$links=@()
foreach($type in $types){
 $i++
 $cfg=@{type=$type;listen='127.0.0.1';listen_port=$i;tag=$type}
 $u=@{name='test'}
 if($type -in 'vmess','tuic','vless'){$u.uuid=$id}
 if($type -in 'trojan','tuic','hysteria2','anytls'){$u.password='pass44'}
 if($type -eq 'shadowsocks'){$cfg.password='pass44';$cfg.method='aes-128-gcm'}else{$cfg.users=@($u);$cfg.tls=$tls}
 if($type -eq "tuic"){$cfg.tls=$tls.Clone();$cfg.tls.alpn=@("h3")}
 $link=switch($type){
  'vmess' { $cfg.transport=@{type='ws';path='/socket'}; $raw=@{add='127.0.0.1';port=$i;id=$id;net='ws';tls='tls';host='test.invalid';path='/socket'}|ConvertTo-Json -Compress; 'vmess://'+[Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes($raw)) }
  'tuic' {"tuic://${id}:pass44@127.0.0.1:${i}?sni=test.invalid&alpn=h3"}
  'vless' {"vless://$id@127.0.0.1:${i}?security=tls&sni=test.invalid"}
  'shadowsocks' {"ss://aes-128-gcm:pass44@127.0.0.1:$i"}
  default {"${type}://pass44@127.0.0.1:${i}?sni=test.invalid"}
 }
 $links+=$link;$inputs+=$cfg
}
@{log=@{level='warn'};inbounds=$inputs;outbounds=@(@{type='direct';tag='local'})}|ConvertTo-Json -Depth 10 | Set-Content server.json
$links | Set-Content links.txt
$server=Start-Process ./box.exe -ArgumentList 'run -c server.json' -WindowStyle Hidden -PassThru -RedirectStandardError errors.log -RedirectStandardOutput log.txt
$l=[Net.Sockets.TcpListener]::new([Net.IPAddress]::Loopback,18348)
try{
 $l.Start();Start-Sleep -Seconds 2
 if($server.HasExited){Get-Content errors.log;throw "test server"}
 $p=Start-Process ./http.exe -WindowStyle Hidden -PassThru -RedirectStandardInput links.txt -RedirectStandardOutput httpresult.txt
 $deadline=(Get-Date).AddSeconds(80)
 while(!$p.HasExited -and (Get-Date) -lt $deadline){
 if($l.Pending()){$c=$l.AcceptTcpClient();$c.ReceiveTimeout=3000;$s=$c.GetStream();$b=[byte[]]::new(7);try{$s.ReadExactly($b,0,7)}catch{};if([Text.Encoding]::ASCII.GetString($b) -eq 'hello44'){$s.Write([Text.Encoding]::ASCII.GetBytes('reply44'),0,7)};$c.Dispose()}
 Start-Sleep -Milliseconds 25
 }
 if(!$p.HasExited){$p.Kill()}
}finally{$l.Stop();if(!$server.HasExited){$server.Kill()}}
$p.ExitCode;Get-Content httpresult.txt,errors.log -Tail 10








