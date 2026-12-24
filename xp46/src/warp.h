static char* strip(char*s){
 while(isspace((unsigned char)*s))s++;char*e=s+strlen(s);while(e>s&&isspace((unsigned char)e[-1]))*--e=0;return s;
}
static int wgkey(char*s,char*out){
 size_t n;unsigned char raw[34];if(strlen(s)!=44||mbedtls_base64_decode(raw,34,&n,(unsigned char*)s,44)||n!=32)return 0;
 SecureZeroMemory(raw,sizeof raw);strcpy(out,s);return 1;
}
static int wgparse(char*text,Profile*p){
 int sect=0,all=0;memset(p,0,sizeof *p);p->proto=WG;
 for(char*s=text;s;){
  char*l=s;s=strchr(s,'\n');if(s)*s++=0;
  l[strcspn(l,"#;")]=0;l=strip(l);if(!*l)continue;
  if(!sect&&EQ(l,"[Interface]")){sect=1;continue;}
  if(sect==1&&EQ(l,"[Peer]")){sect=2;continue;}
  char*v=strchr(l,'=');if(!v)return 0;*v++=0;v=strip(v);l=strip(l);if(!*v)return 0;
  if(sect==1&&EQ(l,"PrivateKey")){if(!wgkey(v,p->priv))return 0;}
  else if(sect==2&&EQ(l,"PublicKey")){if(!wgkey(v,p->peer))return 0;}
  else if(sect==1&&EQ(l,"Address")){
   while(v){char*a=v;v=strchr(v,',');if(v)*v++=0;a=strip(a);
    if(!strchr(a,'/')||strlen(a)>55||strspn(a,"0123456789abcdefABCDEF.:/")!=strlen(a)||strlen(p->ips)+strlen(a)+4>=sizeof p->ips)return 0;
    if(*p->ips)strcat(p->ips,",");strcat(p->ips,"\"");strcat(p->ips,a);strcat(p->ips,"\"");
   }
  }else if(sect==2&&EQ(l,"Endpoint")){
   char*c=strrchr(v,':'),*e;if(!c)return 0;*c++=0;if(!validhost(v))return 0;
   long n=strtol(c,&e,10);if(*e||n<1||n>65535)return 0;p->port=n;strcpy(p->host,v);
  }else if(sect==2&&EQ(l,"AllowedIPs")){
   while(v){char*a=v;v=strchr(v,',');if(v)*v++=0;a=strip(a);
    if(EQ(a,"0.0.0.0/0"))all|=1;else if(EQ(a,"::/0"))all|=2;else return 0;}
  }else if(EQ(l,"Reserved")){
   unsigned x,y,z;char c;if(sscanf(v,"%u , %u , %u %c",&x,&y,&z,&c)!=3||x>255||y>255||z>255)return 0;
   sprintf(p->reserved,"%u,%u,%u",x,y,z);
  }else if((sect==1&&(EQ(l,"DNS")||EQ(l,"MTU")))||(sect==2&&EQ(l,"PersistentKeepalive")))continue;
  else return 0;
 }
 p->method=all;return sect==2&&(all&1)&&*p->priv&&*p->peer&&*p->ips&&*p->host;
}
static int wgconfig(Profile*p,int port,char*out,size_t cap){
 int n=snprintf(out,cap,"{\"log\":{\"disabled\":true},\"inbounds\":[{\"type\":\"mixed\",\"listen\":\"127.0.0.1\",\"listen_port\":%d}],\"endpoints\":[{\"type\":\"wireguard\",\"tag\":\"wg\",\"system\":false,\"mtu\":1280,\"address\":[%s],\"private_key\":\"%s\",\"peers\":[{\"address\":\"%s\",\"port\":%d,\"public_key\":\"%s\",\"allowed_ips\":[\"0.0.0.0/0\"%s],\"reserved\":[%s],\"persistent_keepalive_interval\":25}]}],\"route\":{\"final\":\"wg\"}}",port,p->ips,p->priv,p->host,p->port,p->peer,p->method==3?",\"::/0\"":"",p->reserved[0]?p->reserved:"0,0,0");
 return n>0&&(size_t)n<cap?n:0;
}

