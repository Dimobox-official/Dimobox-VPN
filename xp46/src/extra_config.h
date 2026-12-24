static int extraConfig(Profile*p,int port,char*out,size_t cap){
 char cred[1100]={0},path[2100]={0},extra[3000]={0},trans[2460]={0};
 if(!jsonstr(cred,p->password)||!jsonstr(path,p->path))return 0;
 int n=0;
 if(p->proto==TS){
  n=snprintf(out,cap,"{\"log\":{\"disabled\":true},\"certificate\":{\"store\":\"mozilla\",\"certificate_path\":[\"cacert.pem\"]},\"inbounds\":[{\"type\":\"mixed\",\"listen\":\"127.0.0.1\",\"listen_port\":%d}],\"endpoints\":[{\"type\":\"tailscale\",\"tag\":\"ts\",\"hostname\":\"dimobox\",\"ephemeral\":true,\"state_directory\":\"$APPDATA/Dimobox/Tailscale\",\"accept_routes\":false,\"auth_key\":\"%s\"}],\"route\":{\"final\":\"ts\"}}",port,cred);
 }else{
  if(p->proto==TUIC){
   snprintf(extra,sizeof extra,"\"uuid\":\"%s\",\"password\":\"%s\"%s%s%s",p->uuid,cred,*p->congestion?",\"congestion_control\":\"":"",p->congestion,*p->congestion?"\"":"");
  }else if(p->proto==ANY)snprintf(extra,sizeof extra,"\"password\":\"%s\"",cred);
  else if(p->proto==VM){
   snprintf(extra,sizeof extra,"\"uuid\":\"%s\",\"security\":\"%s\",\"alter_id\":0",p->uuid,p->cipher);
   if(p->ws)snprintf(trans,sizeof trans,",\"transport\":{\"type\":\"ws\",\"path\":\"%s\",\"headers\":{\"Host\":\"%s\"}}",path,*p->wsHost?p->wsHost:p->sni);
  }else return 0;
  n=snprintf(out,cap,"{\"log\":{\"disabled\":true},\"inbounds\":[{\"type\":\"mixed\",\"listen\":\"127.0.0.1\",\"listen_port\":%d}],\"outbounds\":[{\"type\":\"%s\",\"server\":\"%s\",\"server_port\":%d,%s%s,\"tls\":{\"enabled\":true,\"server_name\":\"%s\",\"certificate_path\":\"cacert.pem\"%s}}]}",port,p->proto==TUIC?"tuic":p->proto==ANY?"anytls":"vmess",p->host,p->port,extra,trans,p->sni,p->proto==TUIC&&p->method?",\"alpn\":[\"h3\"]":"");
 }
 SecureZeroMemory(cred,sizeof cred);SecureZeroMemory(extra,sizeof extra);
 return n>0&&(size_t)n<cap?n:0;
}

