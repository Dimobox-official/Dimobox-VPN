static volatile LONG generation=0,workers=0;
static SOCKET listener=INVALID_SOCKET;
static HANDLE acceptor;
static Profile active;
typedef struct {Profile p; SOCKET s; LONG gen;} Job;
static int exact(SOCKET s,unsigned char*b,int n){
 while(n){int r=recv(s,(char*)b,n,0);if(r<=0)return 0;n-=r;b+=r;}return 1;
}
static int put(SOCKET s,const unsigned char*b,int n){
 while(n){int r=send(s,(const char*)b,n,0);if(r<=0)return 0;n-=r;b+=r;}return 1;
}
static int tread(TLS*t,unsigned char*b,int n){
 while(n){int r=tlsread(t,b,n);if(r<=0)return 0;n-=r;b+=r;}return 1;
}
#include "stream.h"
static unsigned __stdcall worker(void*arg){
 Job*j=arg;SOCKET s=j->s;Stream ch={0};unsigned char b[16384],addr[260],port[2];
 DWORD ms=15000;setsockopt(s,SOL_SOCKET,SO_RCVTIMEO,(char*)&ms,sizeof ms);setsockopt(s,SOL_SOCKET,SO_SNDTIMEO,(char*)&ms,sizeof ms);
 if(!exact(s,b,2)||b[0]!=5||!b[1])goto done;
 int n=b[1];if(!exact(s,b,n)||!memchr(b,0,n)||!put(s,(const unsigned char*)"\5\0",2))goto done;
 if(!exact(s,b,4)||b[0]!=5||b[1]!=1||b[2]!=0)goto done;
 int at=b[3],pos=0;
 if(at==1)n=4;else if(at==4)n=16;
 else if(at==3){if(!exact(s,addr,1)||!addr[0])goto done;n=addr[0];pos=1;}
 else goto done;
 if(!exact(s,addr+pos,n)||!exact(s,port,2)||generation!=j->gen)goto done;
 if(!hello(&ch,&j->p,at,addr,n+pos,port)||generation!=j->gen){put(s,(const unsigned char*)"\5\1\0\1\0\0\0\0\0\0",10);goto done;}
 if(!put(s,(const unsigned char*)"\5\0\0\1\0\0\0\0\0\0",10))goto done;
 int skip=j->p.proto==VL?2:0,extra=0;
 while(generation==j->gen){
  fd_set f;FD_ZERO(&f);FD_SET(s,&f);FD_SET(ch.t->s,&f);
  struct timeval tv={0,250000};
  int pending=j->p.proto!=SS&&mbedtls_ssl_check_pending(&ch.t->ssl);
  if(pending)tv.tv_usec=0;
  if(select(0,&f,NULL,NULL,&tv)<0||generation!=j->gen)break;
  if(FD_ISSET(s,&f)){
   int r=recv(s,(char*)b,16383,0);if(r<=0||!transmit(&ch,b,r))break;
  }
  if(FD_ISSET(ch.t->s,&f)||pending){
   int r=receive(&ch,b,sizeof b),off=0;if(r<=0||generation!=j->gen)break;
   while(skip&&off<r){
    if(skip==2&&b[off]!=0)goto done;
    if(skip==1)extra=b[off];
    --skip;++off;
   }
   if(extra){int cut=extra<r-off?extra:r-off;off+=cut;extra-=cut;}
   if(off<r&&!put(s,b+off,r-off))break;
  }
 }
done: freechannel(&ch);closesocket(s);SecureZeroMemory(j,sizeof *j);free(j);InterlockedDecrement(&workers);return 0;
}
static unsigned __stdcall serve(void*arg){
 LONG gen=(LONG)(intptr_t)arg;
 while(gen==generation){
  SOCKET s=accept(listener,NULL,NULL);if(s==INVALID_SOCKET)break;
  Job*j=calloc(1,sizeof *j);if(!j||workers>=24||generation!=gen){free(j);closesocket(s);continue;}
  j->s=s;j->p=active;j->gen=gen;InterlockedIncrement(&workers);
  HANDLE h=(HANDLE)_beginthreadex(NULL,0,worker,j,0,NULL);
  if(h)CloseHandle(h);else{InterlockedDecrement(&workers);free(j);closesocket(s);}
 }return 0;
}
static void halt(void){
 InterlockedIncrement(&generation);
 if(listener!=INVALID_SOCKET)closesocket(listener);
 if(acceptor){WaitForSingleObject(acceptor,INFINITE);CloseHandle(acceptor);acceptor=NULL;}
 listener=INVALID_SOCKET;SecureZeroMemory(&active,sizeof active);
}
static int launch(Profile*p,int port){
 struct sockaddr_in a={0};a.sin_family=AF_INET;a.sin_addr.s_addr=htonl(INADDR_LOOPBACK);a.sin_port=htons(port);
 listener=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);int opt=1;
 if(listener==INVALID_SOCKET)return 0;
 if(setsockopt(listener,SOL_SOCKET,SO_EXCLUSIVEADDRUSE,(char*)&opt,sizeof opt)||bind(listener,(struct sockaddr*)&a,sizeof a)||listen(listener,24)){halt();return 0;}
 active=*p;acceptor=(HANDLE)_beginthreadex(NULL,0,serve,(void*)(intptr_t)generation,0,NULL);
 if(!acceptor){halt();return 0;}return 1;
}


