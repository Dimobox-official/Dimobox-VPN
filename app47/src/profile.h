typedef struct{char cipher[32],congestion[16];char priv[45],peer[45],ips[200],reserved[20];char uuid[37],pbk[44],sid[17],fp[20],obfs[513],service[256];int reality,vision,grpc,salamander;char host[256],sni[256];unsigned char id[16];int port,proto,ws,method;char password[513],path[1025],wsHost[256];wchar_t title[121];} Profile;
static int hex(unsigned char c){return c>='0'&&c<='9'?c-'0':tolower(c)>='a'&&tolower(c)<='f'?tolower(c)-'a'+10:-1;}
static int decode(char*s){
 char*d=s;while(*s){if(*s=='%'){
 if(!s[1]||!s[2]||hex(s[1])<0||hex(s[2])<0)return 0;
 int n=hex(s[1])*16+hex(s[2]);if(n<32||n==127)return 0;*d++=n;s+=3;
 }else *d++=*s++;}*d=0;return 1;
}
static char *unwrap(char*s){
 const char*prefix[]={"dimobox://import/","dimobox://add/","quattro://import/","quattrovpn://import/","quattro://add/","hiddify://import/","hiddify://install-config?url=","v2raytun://add/","incy://add/","incy://import/","happ://add/","v2raytun://import/","happ://import/","v2rayng://install-config?url=","streisand://import/",NULL};
 for(int i=0;prefix[i];i++)if(starts(s,prefix[i])){
  s+=strlen(prefix[i]);if(starts(s,"vmess%3a")||starts(s,"anytls%3a")||starts(s,"tuic%3a")||starts(s,"https%3a")||starts(s,"vless%3a")||starts(s,"trojan%3a")||starts(s,"ss%3a")||starts(s,"hy2%3a")||starts(s,"hysteria2%3a"))if(!decode(s))return NULL;break;
 }return s;
}

enum {VL,TR,SS,HY,WG,VM,TUIC,ANY,TS};
static const wchar_t*labeltype(Profile*p){
 if(p->proto==VM)return p->ws?L"VMess WSS":L"VMess TLS";
 if(p->proto==TUIC)return L"TUIC v5";
 if(p->proto==ANY)return L"AnyTLS";
 if(p->proto==WG)return L"WireGuard / WARP";
 if(p->proto==HY)return p->salamander?L"Hysteria 2 + Salamander":L"Hysteria 2";
 if(p->reality)return p->grpc?L"REALITY gRPC":p->vision?L"REALITY Vision":L"VLESS REALITY";
 if(p->grpc)return L"VLESS TLS gRPC";
 if(p->vision)return L"VLESS TLS Vision";
 if(p->proto==SS)return p->method==1?L"SS AES-128-GCM":p->method==2?L"SS AES-256-GCM":L"SS ChaCha20-Poly1305";
 if(p->proto==TR)return p->ws?L"Trojan WSS":L"Trojan TLS";
 return p->ws?L"VLESS WSS":L"VLESS TLS";
}
static int ssdecode(char*s,Profile*p){
 if(strlen(s)>1024||!decode(s))return 0;
 char cred[1100]={0};size_t n=0;
 if(strchr(s,':'))strcpy(cred,s);
 else {
  char b[1030];strcpy(b,s);
  for(char*x=b;*x;++x)if(*x=='-')*x='+';else if(*x=='_')*x='/';
  while(strlen(b)%4)strcat(b,"=");
  if(mbedtls_base64_decode((unsigned char*)cred,sizeof cred-1,&n,(unsigned char*)b,strlen(b))||memchr(cred,0,n))return 0;
 }
 char*pw=strchr(cred,':');if(!pw)return 0;*pw++=0;
 if(!*pw||strlen(pw)>512)return 0;
 p->method=EQ(cred,"aes-128-gcm")?1:EQ(cred,"aes-256-gcm")?2:EQ(cred,"chacha20-ietf-poly1305")?3:0;
 strcpy(p->password,pw);SecureZeroMemory(cred,sizeof cred);return p->method!=0;
}
// Labels are display-only. Never substitute them for a host or TLS name.
static int title513(Profile*p,const char*utf){
 if(!utf||!*utf||strlen(utf)>8192)return 0;
 wchar_t tmp[8193],clean[121];int n=0,space=0;
 if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,utf,-1,tmp,8193))return 0;
 for(int i=0;tmp[i]&&n<120;i++){
  unsigned c=tmp[i];
  if(c<=32||(c>=127&&c<=160)||c==0x2028||c==0x2029){space=n>0;continue;}
  if((c>=0x202a&&c<=0x202e)||(c>=0x2066&&c<=0x2069)||c==0x200b||c==0xfeff||c==0x200e||c==0x200f)continue;
  int pair=c>=0xd800&&c<=0xdbff;
  if(n+space+1+pair>120)break;
  if(space)clean[n++]=' ';space=0;
  clean[n++]=c;if(pair)clean[n++]=tmp[++i];
 }
 if(!n)return 0;
 clean[n]=0;lstrcpyW(p->title,clean);return 1;
}
static const wchar_t*display513(Profile*p,wchar_t fallback[280]){
 if(*p->title)return p->title;
 swprintf(fallback,280,L"%hs:%d",p->host,p->port);return fallback;
}
#include "vmimport.h"
static int parse(char *s,Profile*p){
 if(strlen(s)>8192||strpbrk(s,"\r\n\t"))return 0;
 memset(p,0,sizeof *p);strcpy(p->path,"/");
 strcpy(p->fp,"chrome");
 char*fragment=strchr(s,'#');
 if(fragment){
  *fragment++=0;
  if(decode(fragment))title513(p,fragment);
 }
 if(starts(s,"vmess://"))return vmparse(s+8,p);
 if(starts(s,"tuic://")){s+=7;p->proto=TUIC;}
 else if(starts(s,"anytls://")){s+=9;p->proto=ANY;}
 else if(starts(s,"hy2://")){s+=6;p->proto=HY;}
 else if(starts(s,"hysteria2://")){s+=12;p->proto=HY;}
 else if(starts(s,"vless://")){s+=8;p->proto=VL;}
 else if(starts(s,"trojan://")){s+=9;p->proto=TR;}
 else if(starts(s,"ss://")){s+=5;p->proto=SS;}
 else return 0;
 char *at=strchr(s,'@');if(!at||s==at)return 0;*at=0;
 if(p->proto==SS){if(!ssdecode(s,p))return 0;}
 else if(p->proto==TR||p->proto==HY||p->proto==ANY){if(!decode(s)||!*s||strlen(s)>512)return 0;strcpy(p->password,s);}
 else {
  if(p->proto==TUIC){
   char*pass=strchr(s,':');if(!pass||pass-s!=36)return 0;*pass++=0;
   if(!*pass||!decode(pass)||strlen(pass)>512)return 0;strcpy(p->password,pass);
  }
  if(strlen(s)!=36)return 0;strcpy(p->uuid,s);
  for(int i=0;i<16;i++){
   if(i==4||i==6||i==8||i==10){if(*s++!='-')return 0;}
   if(hex(s[0])<0||hex(s[1])<0)return 0;
   p->id[i]=16*hex(s[0])+hex(s[1]);s+=2;
  }
 }
 char*h=at+1,*c=strchr(h,':');if(!c)return 0;*c++=0;
 if(!validhost(h))return 0;strcpy(p->host,h);strcpy(p->sni,h);
 char*q;p->port=strtol(c,&q,10);if(p->port<1||p->port>65535)return 0;
 if(*q=='/')q++;
 if(*q&&*q!='?')return 0;
 if(p->proto==SS)return !*q||!q[1];
 int tls=p->proto==TR||p->proto==HY||p->proto==ANY||p->proto==TUIC,hasSni=0;
 if(*q)q++;while(q&&*q){
  char*key=q;q=strchr(key,'&');if(q)*q++=0;
  if(!*key)continue;
  char*v=strchr(key,'=');if(!v)return 0;*v++=0;
  if(EQ(key,"remarks")||EQ(key,"remark")||EQ(key,"name")||EQ(key,"ps")){
   if(!*p->title&&decode(v))title513(p,v);continue;
  }
  if(!decode(v))return 0;if(!*v)continue;
  if(EQ(key,"security")&&EQ(v,"tls")&&!p->reality)tls=1;
  else if(EQ(key,"security")&&EQ(v,"reality")&&p->proto==VL&&!tls)p->reality=1;
  else if(EQ(key,"pbk")&&strlen(v)==43&&strspn(v,"0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-_")==43)strcpy(p->pbk,v);
  else if(EQ(key,"sid")&&strlen(v)<=16&&strlen(v)%2==0&&strspn(v,"abcdefABCDEF0123456789")==strlen(v))strcpy(p->sid,v);
  else if(EQ(key,"flow")&&EQ(v,"xtls-rprx-vision")&&p->proto==VL)p->vision=1;
  else if(EQ(key,"type")&&EQ(v,"grpc")&&p->proto==VL)p->grpc=1;
  else if(EQ(key,"serviceName")&&strlen(v)<256)strcpy(p->service,v);
  else if(EQ(key,"obfs")&&EQ(v,"salamander")&&p->proto==HY)p->salamander=1;
  else if(EQ(key,"obfs-password")&&strlen(v)<=512&&p->proto==HY)strcpy(p->obfs,v);
  else if(p->proto==TUIC&&(EQ(key,"congestion_control")||EQ(key,"congestion-control"))&&(EQ(v,"bbr")||EQ(v,"cubic")||EQ(v,"new_reno")))strcpy(p->congestion,v);
  else if(p->proto==TUIC&&EQ(key,"alpn")&&EQ(v,"h3"))p->method=1;
  else if(p->proto==TUIC&&EQ(key,"udp_relay_mode")&&EQ(v,"native"))continue;
  else if(EQ(key,"insecure")&&(EQ(v,"false")||EQ(v,"0")))continue;
  else if(EQ(key,"alpn")&&EQ(v,"h3")&&p->proto==HY)continue;
  else if(EQ(key,"spx")&&EQ(v,"/"))continue;
  else if(EQ(key,"sni")&&validhost(v)){strcpy(p->sni,v);hasSni=1;}
  else if(EQ(key,"type")&&(EQ(v,"tcp")||EQ(v,"raw")||EQ(v,"ws")))p->ws=EQ(v,"ws");
  else if(EQ(key,"host")&&validhost(v))strcpy(p->wsHost,v);
  else if(EQ(key,"path")&&v[0]=='/'&&strlen(v)<=1024&&!strpbrk(v," \t\r\n"))strcpy(p->path,v);
  else if((EQ(key,"encryption")||EQ(key,"headerType"))&&EQ(v,"none"))continue;
  else if(EQ(key,"allowInsecure")&&(EQ(v,"false")||EQ(v,"0")))continue;
  else if(EQ(key,"fp")&&strlen(v)<20&&strspn(v,"abcdefghijklmnopqrstuvwxyz0123456789")==strlen(v))strcpy(p->fp,v);
  else return 0;
 }
 if((p->proto==TUIC||p->proto==ANY)&&p->ws)return 0;
 if(!p->ws&&(p->wsHost[0]||strcmp(p->path,"/")))return 0;
 if(p->reality&&(!p->pbk[0]||!hasSni||p->ws))return 0;
 if(!p->reality&&(p->pbk[0]||p->sid[0]))return 0;
 if((p->vision&&(p->ws||p->grpc))||(p->grpc&&p->ws)||(!p->grpc&&p->service[0]))return 0;
 if(p->proto==HY&&(p->ws||p->salamander!=!!p->obfs[0]))return 0;
 return tls||p->reality;
}
static int unpack(char*s){
 if(!s)return 0;
 size_t len=strlen(s);if(!len||len>CAP)return 0;
 // A leading comment can contain a support URL even before a Base64 body.
 const char*body=s;
 for(;;){
  while(isspace((unsigned char)*body))body++;
  if(!strncmp(body,"\xef\xbb\xbf",3)){body+=3;continue;}
  if(*body!='#')break;
  body+=strcspn(body,"\r\n");
 }
 if(!*body)return 0;
 if(strstr(body,"://")){
  if(body!=s)memmove(s,body,strlen(body)+1);
  return 1;
 }
 // The caller may own exactly strlen(s)+1 bytes. Pad and decode off-buffer.
 size_t size=len+3+len;
 unsigned char*encoded=malloc(size);if(!encoded)return 0;
 unsigned char*raw=encoded+len+3;
 size_t used=0,n=0;
 for(const char*p=body;*p;p++)if(!isspace((unsigned char)*p))
  encoded[used++]=*p=='-'?'+':*p=='_'?'/':(unsigned char)*p;
 while(used%4)encoded[used++]='=';
 int ok=!mbedtls_base64_decode(raw,len,&n,encoded,used)&&n>0&&!memchr(raw,0,n);
 if(ok){
  size_t skip=n>=3&&!memcmp(raw,"\xef\xbb\xbf",3)?3:0;
  if(n==skip)ok=0;
  else{memcpy(s,raw+skip,n-skip);s[n-skip]=0;}
 }
 SecureZeroMemory(encoded,size);free(encoded);return ok;
}
static int getprofilelines511(char*src,Profile*arr,int*bad){
 int count=0;*bad=0;
 for(char*s=src;s&&*s;){
  char*e=strpbrk(s,"\r\n");if(e)*e++=0;
  while(isspace((unsigned char)*s))s++;
  if(!strncmp(s,"\xef\xbb\xbf",3))s+=3;
  while(isspace((unsigned char)*s))s++;
  char*d=s+strlen(s);while(d>s&&isspace((unsigned char)d[-1]))*--d=0;
  if(*s&&*s!='#'){
   char*v=unwrap(s);if(v&&count<512&&parse(v,arr+count))count++;else (*bad)++;
  }s=e;
 }return count;
}
static int getprofiles(char*src,Profile*arr,int*bad){
 *bad=0;
 return unpack(src)?getprofilelines511(src,arr,bad):0;
}









