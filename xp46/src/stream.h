/* Framing adapters for the Dimobox XP client. */
#include "mbedtls/md.h"
#include "mbedtls/hkdf.h"
#include "mbedtls/gcm.h"
#include "mbedtls/chachapoly.h"
typedef struct {
 mbedtls_gcm_context g;
 mbedtls_chachapoly_context c;
 unsigned char nonce[12];
 int chacha,ready;
} Box;
typedef struct{
 TLS*t;Profile*p;Box tx,rx;
 unsigned char salt[32],master[32];
 size_t keylen;
 uint64_t remaining;int continuation;
} Stream;
static void freebox(Box*b){mbedtls_gcm_free(&b->g);mbedtls_chachapoly_free(&b->c);SecureZeroMemory(b,sizeof *b);}
static void freechannel(Stream*ch){freebox(&ch->tx);freebox(&ch->rx);drop(ch->t);SecureZeroMemory(ch,sizeof *ch);}
static int digest(mbedtls_md_type_t type,const void*input,int n,unsigned char*out){
 const mbedtls_md_info_t*md=mbedtls_md_info_from_type(type);return md&&mbedtls_md(md,input,n,out)==0;
}
static int initbox(Stream*ch,Box*b,const unsigned char*salt){
 unsigned char key[32];int rc;
 const mbedtls_md_info_t*sha=mbedtls_md_info_from_type(MBEDTLS_MD_SHA1);
 if(!sha||mbedtls_hkdf(sha,salt,ch->keylen,ch->master,ch->keylen,(unsigned char*)"ss-subkey",9,key,ch->keylen))return 0;
 mbedtls_gcm_init(&b->g);mbedtls_chachapoly_init(&b->c);
 b->chacha=ch->p->method==3;
 if(b->chacha)rc=mbedtls_chachapoly_setkey(&b->c,key);
 else rc=mbedtls_gcm_setkey(&b->g,MBEDTLS_CIPHER_ID_AES,key,8*ch->keylen);
 SecureZeroMemory(key,sizeof key);b->ready=!rc;return b->ready;
}
static int ssbegin(Stream*ch){
 unsigned char data[530];size_t n=strlen(ch->p->password);
 ch->keylen=ch->p->method==1?16:32;
 if(!digest(MBEDTLS_MD_MD5,ch->p->password,n,ch->master))return 0;
 if(ch->keylen>16){
  memcpy(data,ch->master,16);memcpy(data+16,ch->p->password,n);
  int ok=digest(MBEDTLS_MD_MD5,data,16+n,ch->master+16);
  SecureZeroMemory(data,sizeof data);if(!ok)return 0;
 }
 return random_os(NULL,ch->salt,ch->keylen)==0&&initbox(ch,&ch->tx,ch->salt)&&put(ch->t->s,ch->salt,ch->keylen);
}
static int boxstep(Box*b,int enc,const unsigned char*in,int n,unsigned char*out,unsigned char*tag){
 int rc;
 if(b->chacha){
  if(enc)rc=mbedtls_chachapoly_encrypt_and_tag(&b->c,n,b->nonce,NULL,0,in,out,tag);
  else rc=mbedtls_chachapoly_auth_decrypt(&b->c,n,b->nonce,NULL,0,tag,in,out);
 }else{
  if(enc)rc=mbedtls_gcm_crypt_and_tag(&b->g,MBEDTLS_GCM_ENCRYPT,n,b->nonce,12,NULL,0,in,out,16,tag);
  else rc=mbedtls_gcm_auth_decrypt(&b->g,n,b->nonce,12,NULL,0,tag,16,in,out);
 }
 if(rc)return 0;
 for(int k=0;k<12;k++)if(++b->nonce[k])return 1;
 return 0;
}
static int ssput(Stream*ch,const unsigned char*data,int n){
 if(n<1||n>0x3fff)return 0;
 unsigned char h[2]={n>>8,n},buf[16420];
 return boxstep(&ch->tx,1,h,2,buf,buf+2)&&boxstep(&ch->tx,1,data,n,buf+18,buf+18+n)&&put(ch->t->s,buf,n+34);
}
static int ssread(Stream*ch,unsigned char*data,int cap){
 unsigned char buf[16400],h[2];SOCKET s=ch->t->s;
 if(!ch->rx.ready){
  if(!exact(s,buf,ch->keylen)||!memcmp(buf,ch->salt,ch->keylen)||!initbox(ch,&ch->rx,buf))return -1;
 }
 if(!exact(s,buf,18)||!boxstep(&ch->rx,0,buf,2,h,buf+2))return -1;
 int n=h[0]*256+h[1];if(n<1||n>0x3fff||n>cap||!exact(s,buf,n+16)||!boxstep(&ch->rx,0,buf,n,data,buf+n))return -1;
 return n;
}
static int wsbegin(Stream*ch){
 unsigned char randkey[16],key[32],sha[20],expected[40];size_t n;
 if(random_os(NULL,randkey,16)||mbedtls_base64_encode(key,sizeof key,&n,randkey,16))return 0;
 char wire[8192];Profile*p=ch->p;
 int len=snprintf(wire,sizeof wire,"GET %s HTTP/1.1\r\nHost: %s\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: %s\r\nSec-WebSocket-Version: 13\r\n\r\n",p->path,p->wsHost[0]?p->wsHost:p->sni,key);
 if(len<=0||len>=(int)sizeof wire||!tlswrite(ch->t,wire,len))return 0;
 len=snprintf(wire,sizeof wire,"%s258EAFA5-E914-47DA-95CA-C5AB0DC85B11",key);
 if(!digest(MBEDTLS_MD_SHA1,wire,len,sha)||mbedtls_base64_encode(expected,sizeof expected,&n,sha,20))return 0;
 int i=0;
 while(i<(int)sizeof(wire)-1){
  if(!tread(ch->t,(unsigned char*)wire+i,1)||!wire[i])return 0;i++;
  if(i>=4&&!memcmp(wire+i-4,"\r\n\r\n",4))break;
 }
 if(i>=sizeof(wire)-1)return 0;
 wire[i]=0;if(!starts(wire,"HTTP/1.1 101 "))return 0;
 int valid=0,upgrade=0,connection=0;
 for(char*s=wire;;){
  char*end=strstr(s,"\r\n");if(!end)break;*end=0;
  char*v=strchr(s,':');if(v){*v++=0;while(*v==' '||*v=='\t')v++;
   if(EQ(s,"Sec-WebSocket-Accept"))valid=!strcmp(v,(char*)expected);
   if(EQ(s,"Upgrade"))upgrade=EQ(v,"websocket");
   if(EQ(s,"Connection"))connection=EQ(v,"Upgrade");
   if(EQ(s,"Sec-WebSocket-Extensions"))return 0;
  }s=end+2;
 }return valid&&upgrade&&connection;
}
static int wsput(Stream*ch,int opcode,const unsigned char*data,int n){
 if(n<0||n>16384)return 0;
 unsigned char buf[16400];buf[0]=128|opcode;int k=2;
 if(n<126)buf[1]=128|n;else{buf[1]=254;buf[2]=n>>8;buf[3]=n;k=4;}
 if(random_os(NULL,buf+k,4))return 0;
 for(int i=0;i<n;i++)buf[k+4+i]=data[i]^buf[k+(i&3)];
 return tlswrite(ch->t,buf,k+4+n);
}
static int wsread(Stream*ch,unsigned char*out,int cap){
 while(!ch->remaining){
  unsigned char h[128];if(!tread(ch->t,h,2)||(h[0]&112)||(h[1]&128))return -1;
  int op=h[0]&15,fin=h[0]&128;uint64_t n=h[1]&127;
  if(n>=126){
   int k=n==126?2:8;if(!tread(ch->t,h,k))return -1;n=0;
   for(int i=0;i<k;i++)n=n*256+h[i];
   if(n>16777216)return -1;
  }
  if(op>=8){
   if(!fin||n>125||!tread(ch->t,h,n))return -1;
   if(op==8)return 0;
   if(op==9&&!wsput(ch,10,h,n))return -1;
   if(op!=9&&op!=10)return -1;continue;
  }
  if(op!=(ch->continuation?0:2))return -1;
  ch->continuation=!fin;ch->remaining=n;
 }
 int got=tlsread(ch->t,out,ch->remaining<(unsigned)cap?(int)ch->remaining:cap);
 if(got>0)ch->remaining-=got;
 return got;
}
static int transmit(Stream*ch,const unsigned char*b,int n){
 if(ch->p->proto==SS)return ssput(ch,b,n);
 return ch->p->ws?wsput(ch,2,b,n):tlswrite(ch->t,b,n);
}
static int receive(Stream*ch,unsigned char*b,int cap){
 if(ch->p->proto==SS)return ssread(ch,b,cap);
 return ch->p->ws?wsread(ch,b,cap):tlsread(ch->t,b,cap);
}
static int hello(Stream*ch,Profile*p,int at,const unsigned char*addr,int alen,const unsigned char*port){
 unsigned char h[340]={0};int k=0;
 ch->p=p;
 if(p->proto==SS){ch->t=openlink(p->host,p->port,NULL);if(!ch->t||!ssbegin(ch))return 0;}
 else{ch->t=dial(p->host,p->port,p->sni);if(!ch->t||(p->ws&&!wsbegin(ch)))return 0;}
 if(p->proto==VL){
  memcpy(h+1,p->id,16);h[18]=1;memcpy(h+19,port,2);h[21]=at==1?1:at==3?2:3;k=22;
 }else{
  if(p->proto==TR){
   unsigned char hash[32];static const char digits[]="0123456789abcdef";
   if(!digest(MBEDTLS_MD_SHA224,p->password,strlen(p->password),hash))return 0;
   for(int i=0;i<28;i++){h[k++]=digits[hash[i]>>4];h[k++]=digits[hash[i]&15];}
   SecureZeroMemory(hash,sizeof hash);h[k++]=13;h[k++]=10;h[k++]=1;
  }
  h[k++]=at;
 }
 memcpy(h+k,addr,alen);k+=alen;
 if(p->proto!=VL){memcpy(h+k,port,2);k+=2;}
 if(p->proto==TR){h[k++]=13;h[k++]=10;}
 return transmit(ch,h,k);
}
