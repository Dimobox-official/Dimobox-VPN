// Win32 SOCKS5 transport and TLS record handling adapted from zapret/tpws.
// Copyright (c) 2016-2024 bol-van, MIT, LICENSE-Zapret.txt
#include "zap_tls.h"
static volatile LONG zClients,zRecords;
static int zMode;
static int target46(const char*name){
 const char*domains[]={"youtube.com","youtu.be","googlevideo.com","ytimg.com","youtubei.googleapis.com","youtube-nocookie.com","ggpht.com","discord.com","discord.gg","discordapp.com","discordapp.net","discord.media","discordcdn.com","discordstatus.com","discord.co","discord.new","discord.gift",NULL};
 for(int i=0;domains[i];i++){
  size_t n=strlen(name),m=strlen(domains[i]);
  if(n>=m&&(n==m||name[n-m-1]=='.')&&EQ(name+n-m,domains[i]))return 1;
 }
 return 0;
}
static int tlsrec46(unsigned char*b,int n,int mode){
 if(!IsTLSClientHello(b,n,false)||TLSRecordLen(b)!=(size_t)n)return n;
 const uint8_t*ext;size_t len,slen;
 if(!TLSFindExt(b,n,0,&ext,&len,false)||!TLSAdvanceToHostInSNI(&ext,&len,&slen)||slen<2||slen>253||memchr(ext,0,slen))return n;
 char host[256];memcpy(host,ext,slen);host[slen]=0;
 if(!target46(host)
#ifdef ZAP_LOOP_TEST
 &&!EQ(host,"test.invalid")
#endif
 )return n;
 size_t pos=mode==1?6:ext-b+(mode==2?slen/2:1);
 if(pos<=5||pos>=(size_t)n||n>16389)return n;
 memmove(b+pos+5,b+pos,n-pos);memcpy(b+pos,b,3);
 b[3]=(pos-5)>>8;b[4]=(pos-5)&255;
 b[pos+3]=(n-pos)>>8;b[pos+4]=(n-pos)&255;
 InterlockedIncrement(&zRecords);return n+5;
}
static unsigned __stdcall zWorker(void*arg){
 SOCKET c=(SOCKET)(uintptr_t)arg;TLS*up=NULL;unsigned char b[16400];char host[256]={0};
 DWORD ms=15000;setsockopt(c,SOL_SOCKET,SO_RCVTIMEO,(char*)&ms,sizeof ms);setsockopt(c,SOL_SOCKET,SO_SNDTIMEO,(char*)&ms,sizeof ms);
 if(!exact(c,b,2)||b[0]!=5||!b[1])goto done;
 int n=b[1];if(!exact(c,b,n)||!memchr(b,0,n)){put(c,(unsigned char*)"\5\xff",2);goto done;}
 if(!put(c,(unsigned char*)"\5\0",2)||!exact(c,b,4)||b[0]!=5||b[1]!=1||b[2])goto fail;
 if(b[3]==3){
  if(!exact(c,b,1)||!b[0]||b[0]>253)goto fail;
  n=b[0];if(!exact(c,(unsigned char*)host,n)||memchr(host,0,n)||!validhost(host))goto fail;
 }else if(b[3]==1){
  if(!exact(c,b,4))goto fail;
  snprintf(host,sizeof host,"%u.%u.%u.%u",b[0],b[1],b[2],b[3]);
 }else goto fail;
 if(!exact(c,b,2))goto fail;
 int port=b[0]*256+b[1];
#ifdef ZAP_LOOP_TEST
 if(port!=443||!EQ(host,"test.invalid"))goto fail;
 up=openlink("127.0.0.1",18824,NULL);
#else
 if(port!=443&&port!=80)goto fail;
 up=openlink(host,port,NULL);
#endif
 if(!up)goto fail;
 if(!put(c,(unsigned char*)"\5\0\0\1\0\0\0\0\0\0",10))goto done;
 if(port==443){
  if(!exact(c,b,5))goto done;
  n=5;
  if(b[0]==22&&b[1]==3&&TLSRecordDataLen(b)<=16384){
   n=TLSRecordLen(b);if(!exact(c,b+5,n-5))goto done;
   n=tlsrec46(b,n,zMode);
  }
  if(!put(up->s,b,n))goto done;
 }
 for(;;){
  fd_set f;FD_ZERO(&f);FD_SET(c,&f);FD_SET(up->s,&f);struct timeval timeout={300,0};
  if(select(0,&f,NULL,NULL,&timeout)<=0)break;
  if(FD_ISSET(c,&f)){n=recv(c,(char*)b,sizeof b,0);if(n<=0||!put(up->s,b,n))break;}
  if(FD_ISSET(up->s,&f)){n=recv(up->s,(char*)b,sizeof b,0);if(n<=0||!put(c,b,n))break;}
 }
 goto done;
fail:put(c,(unsigned char*)"\5\1\0\1\0\0\0\0\0\0",10);
done:if(up)drop(up);closesocket(c);InterlockedDecrement(&zClients);return 0;
}
// The parent can read the failing operation and Winsock code without a log file.
enum { ZSOCKET511=1, ZOPTION511, ZBIND511, ZLISTEN511, ZACCEPT511 };
static int zSocketFailure511(SOCKET fd,int stage){
 int err=WSAGetLastError();
 if(fd!=INVALID_SOCKET)closesocket(fd);
 return 0x5a000000|(stage<<16)|(err&0xffff);
}
static int zServe(int mode){
 zMode=mode;
 SOCKET fd=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);int opt=1;
 if(fd==INVALID_SOCKET)return zSocketFailure511(fd,ZSOCKET511);
 struct sockaddr_in a={0};a.sin_family=AF_INET;a.sin_addr.s_addr=htonl(INADDR_LOOPBACK);a.sin_port=htons(10809);
 if(setsockopt(fd,SOL_SOCKET,SO_EXCLUSIVEADDRUSE,(char*)&opt,sizeof opt))return zSocketFailure511(fd,ZOPTION511);
 if(bind(fd,(void*)&a,sizeof a))return zSocketFailure511(fd,ZBIND511);
 if(listen(fd,32))return zSocketFailure511(fd,ZLISTEN511);
 for(;;){
  SOCKET s=accept(fd,NULL,NULL);if(s==INVALID_SOCKET)return zSocketFailure511(fd,ZACCEPT511);
  if(InterlockedIncrement(&zClients)>96){InterlockedDecrement(&zClients);closesocket(s);continue;}
  HANDLE h=(HANDLE)_beginthreadex(NULL,0,zWorker,(void*)(uintptr_t)s,0,NULL);
  if(h)CloseHandle(h);else{closesocket(s);InterlockedDecrement(&zClients);}
 }
}
static TLS*zLocalPair(void){
 SOCKET fd=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);int opt=1;
 struct sockaddr_in a={0},peer={0},own={0};int size=sizeof a;
 a.sin_family=AF_INET;a.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
 if(fd==INVALID_SOCKET)return NULL;
 TLS*t=NULL;
 if(!setsockopt(fd,SOL_SOCKET,SO_EXCLUSIVEADDRUSE,(char*)&opt,sizeof opt)&&!bind(fd,(void*)&a,size)&&!getsockname(fd,(void*)&a,&size)&&!listen(fd,1)){
  t=openlink("127.0.0.1",ntohs(a.sin_port),NULL);
  if(t){
   SOCKET c=accept(fd,(void*)&peer,&size);HANDLE h=NULL;
   if(c!=INVALID_SOCKET&&!getsockname(t->s,(void*)&own,&size)&&peer.sin_port==own.sin_port){
    InterlockedIncrement(&zClients);h=(HANDLE)_beginthreadex(NULL,0,zWorker,(void*)(uintptr_t)c,0,NULL);if(!h)InterlockedDecrement(&zClients);
   }
   if(h)CloseHandle(h);else{if(c!=INVALID_SOCKET)closesocket(c);drop(t);t=NULL;}
  }
 }
 closesocket(fd);return t;
}
static int zProbe(const char*host,int http,int pair){
 if(pair==2){
  TLS*t=openlink(host,443,host);if(!t)return 0;
  unsigned char request[320],response[12];
  int n=snprintf((char*)request,sizeof request,"HEAD / HTTP/1.1\r\nHost: %s\r\nConnection: close\r\n\r\n",host);
  int code=tlswrite(t,request,n)&&tread(t,response,12)&&!memcmp(response,"HTTP/",5)?(response[9]-48)*100+(response[10]-48)*10+response[11]-48:0;
  drop(t);return code;
 }
 TLS*t=pair?zLocalPair():openlink("127.0.0.1",10809,NULL);if(!t)return 0;
 unsigned char buf[300]={5,1,0,3},resp[12];int n=strlen(host);
 buf[4]=n;memcpy(buf+5,host,n);buf[n+5]=1;buf[n+6]=187;
 if(!put(t->s,(unsigned char*)"\5\1\0",3)||!exact(t->s,resp,2)||resp[0]!=5||resp[1]||!put(t->s,buf,n+7)||!exact(t->s,resp,10)||resp[0]!=5||resp[1]){drop(t);return 0;}
 t=verified(t,host);if(!t)return 0;
 int code=1;
#ifdef ZAP_LOOP_TEST
 unsigned char packet[]={0,17,17,17,17,34,34,67,51,132,68,85,85,85,85,85,85,0,1,0x47,0xac,1,127,0,0,1,104,101,108,108,111,52,52};
 code=tlswrite(t,packet,sizeof packet)&&tread(t,resp,9)&&!resp[0]&&!resp[1]&&!memcmp(resp+2,"reply44",7);
#endif
 if(http){n=snprintf((char*)buf,sizeof buf,"HEAD / HTTP/1.1\r\nHost: %s\r\nConnection: close\r\n\r\n",host);
  code=tlswrite(t,buf,n)&&tread(t,resp,12)&&!memcmp(resp,"HTTP/",5)?(resp[9]-48)*100+(resp[10]-48)*10+resp[11]-48:0;}
 drop(t);return code;
}


