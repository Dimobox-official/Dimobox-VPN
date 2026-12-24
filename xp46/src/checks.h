static volatile LONG cancel;
static int testing,ms[512],tested;
static int tcpLocal(int port,int wait){
 SOCKET s=socket(AF_INET,SOCK_STREAM,6);if(s==INVALID_SOCKET)return 0;
 struct sockaddr_in a={0};a.sin_family=AF_INET;a.sin_addr.s_addr=htonl(INADDR_LOOPBACK);a.sin_port=htons(port);
 u_long on=1;ioctlsocket(s,FIONBIO,&on);int rc=connect(s,(struct sockaddr*)&a,sizeof a);
 fd_set fd;FD_ZERO(&fd);FD_SET(s,&fd);struct timeval tv={0,wait*1000};
 int ok=rc==0||(WSAGetLastError()==WSAEWOULDBLOCK&&select(0,NULL,&fd,NULL,&tv)>0);
 closesocket(s);return ok;
}
static int measure(Profile*p){
 SOCKET sk=socket(AF_INET,SOCK_STREAM,6);if(sk==INVALID_SOCKET)return -1;
 struct sockaddr_in a={0};int size=sizeof a;a.sin_family=AF_INET;a.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
 if(bind(sk,(void*)&a,size)||getsockname(sk,(void*)&a,&size)){closesocket(sk);return -1;}
 int port=ntohs(a.sin_port);closesocket(sk);
 if(!(external(p)?boxstart(p,port,0):launch(p,port)))return -1;
 int result=-4;TLS*t=NULL;
 for(int k=0;k<35&&!cancel;k++){
  if(box&&WaitForSingleObject(box,0)==WAIT_OBJECT_0)break;
  if(!box||tcpLocal(port,70)){t=openlink("127.0.0.1",port,NULL);break;}Sleep(80);}
 if(t&&!cancel){
  result=-5;DWORD tm=p->proto==WG?16000:6000;setsockopt(t->s,SOL_SOCKET,SO_RCVTIMEO,(char*)&tm,sizeof tm);
  unsigned char b[260],req[80]={5,1,0,3};const char*host="cp.cloudflare.com";int n=strlen(host);
  req[4]=n;memcpy(req+5,host,n);req[5+n]=1;req[6+n]=187;
  DWORD before=GetTickCount();
  if(put(t->s,(unsigned char*)"\5\1\0",3)&&exact(t->s,b,2)&&b[0]==5&&!b[1]&&(result=-6,put(t->s,req,n+7))&&exact(t->s,b,4)&&b[0]==5&&!b[1]){
   int m=b[3]==1?6:b[3]==4?18:b[3]==3&&exact(t->s,b,1)?b[0]+2:0;
   if(m&&exact(t->s,b,m)&&!cancel){
    result=-7;t=verified(t,host);if(t)result=-8;const char*get="GET /generate_204 HTTP/1.1\r\nHost: cp.cloudflare.com\r\nConnection: close\r\n\r\n";
    if(t&&tlswrite(t,get,strlen(get))&&tread(t,b,12)&&!memcmp(b,"HTTP/1.",7)&&!memcmp(b+8," 204",4))result=GetTickCount()-before;
   }
  }
 }
 if(t)drop(t);if(box&&WaitForSingleObject(box,0)==WAIT_OBJECT_0)result=-1;if(box)boxstop();else halt();return result;
}
static unsigned __stdcall sweep(void*unused){
 for(int i=0;i<count&&!cancel;i++){PostMessageW(win,WM_APP+2,i,-2);int r=measure(arr+i);PostMessageW(win,WM_APP+2,i,cancel?-3:r);}
 PostMessageW(win,WM_APP+3,0,0);return 0;
}

static const wchar_t* checkReason(int code){
 switch(code){
 case -1:return L"Ядро не запустилось или завершилось. Проверьте box.exe и порт.";
 case -4:return L"Локальный порт не открылся.";
 case -5:return L"Прокси не ответил на приветствие SOCKS5.";
 case -6:return L"Нет соединения через прокси. Для WARP проверьте DNS и доступность UDP.";
 case -7:return L"Сбой TLS. Проверьте дату, сертификаты и соединение.";
 case -8:return L"Не получен HTTP 204 от cp.cloudflare.com.";
 default:return L"Проверка не завершена.";
 }
}
static int warpProbe(Profile*p){
 SOCKET sk=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);if(sk==INVALID_SOCKET)return 0;
 struct sockaddr_in a={0};int size=sizeof a; a.sin_family=AF_INET;a.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
 if(bind(sk,(void*)&a,size)||getsockname(sk,(void*)&a,&size)){closesocket(sk);return 0;}
 DWORD tm=12000;setsockopt(sk,SOL_SOCKET,SO_RCVTIMEO,(char*)&tm,sizeof tm);
 strcpy(p->host,"localhost");p->port=ntohs(a.sin_port);
 unsigned char buf[256];int ok=boxstart(p,18089,0)&&recv(sk,(char*)buf,sizeof buf,0)==148&&buf[0]==1&&buf[1]==1&&buf[2]==2&&buf[3]==3;
 closesocket(sk);boxstop();return ok;
}
