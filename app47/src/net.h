#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <wspiapi.h>
static int legacy50(void){return LOWORD(GetVersion())==5;}
#include <wincrypt.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <process.h>
#include <ctype.h>
#include "mbedtls/ssl.h"
#include "mbedtls/base64.h"
#include "mbedtls/threading.h"
#include "psa/crypto.h"
#define CAP 1048576
#define EQ(a,b) (!stricmp((a),(b)))
#define starts(a,b) (!strnicmp((a),(b),strlen(b)))
static int random_os(void *ctx,unsigned char *out,size_t len){
 HCRYPTPROV h=0;
 if(!CryptAcquireContextA(&h,NULL,NULL,PROV_RSA_FULL,CRYPT_VERIFYCONTEXT|CRYPT_SILENT))return -1;
 int good=CryptGenRandom(h,len,out); CryptReleaseContext(h,0);return good?0:-1;
}
int mbedtls_hardware_poll(void *d,unsigned char *out,size_t n,size_t *got){
 *got=0;if(random_os(d,out,n))return -1;*got=n;return 0;
}
static void mi(mbedtls_threading_mutex_t *m){m->cs=malloc(sizeof(CRITICAL_SECTION));if(m->cs)InitializeCriticalSection(m->cs);}
static void mf(mbedtls_threading_mutex_t *m){if(m->cs){DeleteCriticalSection(m->cs);free(m->cs);m->cs=NULL;}}
static int ml(mbedtls_threading_mutex_t *m){if(!m->cs)return -1;EnterCriticalSection(m->cs);return 0;}
static int mu(mbedtls_threading_mutex_t *m){if(!m->cs)return -1;LeaveCriticalSection(m->cs);return 0;}
static unsigned char *roots;
static int initnet(void){
 WSADATA w;if(WSAStartup(MAKEWORD(2,2),&w))return 0;
 mbedtls_threading_set_alt(mi,mf,ml,mu);
 if(psa_crypto_init()!=PSA_SUCCESS)return 0;
 wchar_t path[MAX_PATH+16];DWORD n=GetModuleFileNameW(NULL,path,MAX_PATH);
 if(!n||n>=MAX_PATH)return 0;
 wcscpy(wcsrchr(path,L'\\')+1,L"cacert.pem");
 FILE *f=_wfopen(path,L"rb");if(!f)return 0;
 roots=calloc(1,CAP+1);size_t l=fread(roots,1,CAP,f);fclose(f);return l>50000&&l<CAP;
}
typedef struct {SOCKET s;mbedtls_ssl_context ssl;mbedtls_ssl_config conf;mbedtls_x509_crt ca;} TLS;
static int snd(void *p,const unsigned char*b,size_t n){int r=send(*(SOCKET*)p,(const char*)b,n,0);return r==SOCKET_ERROR?-1:r;}
static int rcv(void *p,unsigned char*b,size_t n){int r=recv(*(SOCKET*)p,(char*)b,n,0);return r==SOCKET_ERROR?-1:r;}
static void drop(TLS*t){
 if(!t)return;
 if(t->s!=INVALID_SOCKET)closesocket(t->s);
 mbedtls_ssl_free(&t->ssl);mbedtls_ssl_config_free(&t->conf);mbedtls_x509_crt_free(&t->ca);free(t);
}
static TLS* verified(TLS*t,const char*sni){
 mbedtls_ssl_init(&t->ssl);mbedtls_ssl_config_init(&t->conf);mbedtls_x509_crt_init(&t->ca);
 if(mbedtls_x509_crt_parse(&t->ca,roots,strlen((char*)roots)+1)<0||
  mbedtls_ssl_config_defaults(&t->conf,MBEDTLS_SSL_IS_CLIENT,MBEDTLS_SSL_TRANSPORT_STREAM,MBEDTLS_SSL_PRESET_DEFAULT))goto fail;
 mbedtls_ssl_conf_authmode(&t->conf,MBEDTLS_SSL_VERIFY_REQUIRED);
 mbedtls_ssl_conf_ca_chain(&t->conf,&t->ca,NULL);mbedtls_ssl_conf_rng(&t->conf,random_os,NULL);
 if(mbedtls_ssl_setup(&t->ssl,&t->conf)||mbedtls_ssl_set_hostname(&t->ssl,sni))goto fail;
 mbedtls_ssl_set_bio(&t->ssl,&t->s,snd,rcv,NULL);
 if(mbedtls_ssl_handshake(&t->ssl)||mbedtls_ssl_get_verify_result(&t->ssl))goto fail;
 return t;
fail:drop(t);return NULL;
}
static TLS* openlink(const char*host,int port,const char*sni){
 struct addrinfo hint={0},*list=NULL;char svc[12];snprintf(svc,sizeof svc,"%d",port);
 hint.ai_socktype=SOCK_STREAM;hint.ai_family=AF_INET;
 if(getaddrinfo(host,svc,&hint,&list))return NULL;
 TLS*t=calloc(1,sizeof *t);if(!t){freeaddrinfo(list);return NULL;}
 t->s=INVALID_SOCKET;
 for(struct addrinfo*a=list;a;a=a->ai_next){
  SOCKET s=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);if(s==INVALID_SOCKET)continue;
  DWORD timeout=15000;setsockopt(s,SOL_SOCKET,SO_RCVTIMEO,(char*)&timeout,sizeof timeout);setsockopt(s,SOL_SOCKET,SO_SNDTIMEO,(char*)&timeout,sizeof timeout);
  if(!connect(s,a->ai_addr,a->ai_addrlen)){t->s=s;break;}closesocket(s);
 }
 freeaddrinfo(list);if(t->s==INVALID_SOCKET){free(t);return NULL;}
 if(!sni)return t;
 return verified(t,sni);
}
static TLS* dial(const char*host,int port,const char*sni){return sni&&*sni?openlink(host,port,sni):NULL;}
static int tlswrite(TLS*t,const void*p,int n){
 const unsigned char*b=p;while(n>0){int r=mbedtls_ssl_write(&t->ssl,b,n);if(r<=0)return 0;b+=r;n-=r;}return 1;
}
static int tlsread(TLS*t,void*b,int n){
 int r;do{r=mbedtls_ssl_read(&t->ssl,b,n);}while(r==MBEDTLS_ERR_SSL_RECEIVED_NEW_SESSION_TICKET);return r;
}
static int validhost(const char*h){
 if(!*h||strlen(h)>253)return 0;
 while(*h){if(!isalnum((unsigned char)*h)&&*h!='.'&&*h!='-')return 0;h++;}return 1;
}
static char *fetch(const char *url){
 if(!starts(url,"https://")||strlen(url)>8192||strpbrk(url," \t\r\n\\"))return NULL;
 char host[256],req[8900];const char *base=url+8,*path=strchr(base,'/');if(!path||path==base||path-base>253)return NULL;
 memcpy(host,base,path-base);host[path-base]=0;int port=443;char *sep=strchr(host,':');
 if(sep){*sep++=0;char *end;long v=strtol(sep,&end,10);if(*end||v<1||v>65535)return NULL;port=v;}
 if(!validhost(host))return NULL;
 snprintf(req,sizeof req,"GET %.*s HTTP/1.1\r\nHost: %.*s\r\nUser-Agent: DimoboxVPNClient/1.0\r\nAccept: */*\r\nAccept-Encoding: identity\r\nConnection: close\r\n\r\n",(int)strcspn(path,"#"),path,(int)(path-base),base);
 TLS*t=dial(host,port,host);if(!t)return NULL;
 char *buf=calloc(1,CAP+32769);int n=0,r=0;if(!buf||!tlswrite(t,req,strlen(req)))goto bad;
 while(n<CAP+32768&&(r=tlsread(t,buf+n,CAP+32768-n))>0)n+=r;
 if((r<0&&r!=MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY)||n>=CAP+32768||memchr(buf,0,n))goto bad;
 char *data=strstr(buf,"\r\n\r\n");if(!data||data-buf>32768||(!starts(buf,"HTTP/1.1 200 ")&&!starts(buf,"HTTP/1.0 200 ")))goto bad;
 *data=0;data+=4;int chunked=0,len=-1;
 for(char *p=strstr(buf,"\r\n");p;p=strstr(p,"\r\n")){
  p+=2;if(starts(p,"Transfer-Encoding: chunked"))chunked=1;
  if(starts(p,"Content-Length:"))len=atoi(p+15);
 }
 if(chunked){
  char *end=buf+n,*src=data,*dest=data;for(;;){
   char *line=strstr(src,"\r\n");if(!line||line==src||!isxdigit((unsigned char)*src))goto bad;
   unsigned long z=strtoul(src,NULL,16);src=line+2;
   if(z>CAP||end-src<(int)z+2||src[z]!='\r'||src[z+1]!='\n')goto bad;
   if(!z)break;memmove(dest,src,z);dest+=z;src+=z+2;
  }*dest=0;
 }else if(len!=-1&&len!=buf+n-data)goto bad;
 if(strlen(data)>CAP)goto bad;
 memmove(buf,data,strlen(data)+1);drop(t);return buf;
bad:drop(t);free(buf);return NULL;
}




