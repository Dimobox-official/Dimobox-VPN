#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>
#include <iphlpapi.h>
#include <process.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define TITLE L"Dimobox Host"
typedef struct sockaddr_in Addr;
typedef struct {SOCKET a,b;LONG gen;} Pair;
static HWND w,cb,ip,sp,dp,mode,proto,go,stop,info;
static HFONT font;
static SOCKET listener=INVALID_SOCKET;
static HANDLE thread;
static Addr allowed,dst,bindaddr;
static volatile LONG epoch,streams;
static int udp;
static Addr address(DWORD ip,int port){Addr a={0};a.sin_family=AF_INET;a.sin_addr.s_addr=ip;a.sin_port=htons(port);return a;}
static DWORD localip(void){return htonl(INADDR_LOOPBACK);}
static int privateip(DWORD ip){
 DWORD x=ntohl(ip);return (x>>24)==10||(x>>20)==0xac1||(x>>16)==0xc0a8||(x>>22)==0x191||(x>>24)==26;
}
static DWORD readip(const char*s){
 int a,b,c,d;char tail;if(sscanf(s,"%3d.%3d.%3d.%3d%c",&a,&b,&c,&d,&tail)!=4||a<0||b<0||c<0||d<0||a>255||b>255||c>255||d>255)return 0;
 return htonl(((DWORD)a<<24)|((DWORD)b<<16)|(c<<8)|d);
}
static HWND networkStatus;
static int providerIndex[3];
static void adapters(void){
 memset(providerIndex,0,sizeof providerIndex);
 char ts[16]="-",rd[16]="-",zt[16]="-";
 SetWindowTextW(networkStatus,L"Нет активных виртуальных IPv4");
 SendMessageW(cb,CB_RESETCONTENT,0,0);
 SendMessageW(cb,CB_ADDSTRING,0,(LPARAM)L"127.0.0.1    /    Только этот компьютер");
 SendMessageW(cb,CB_SETITEMDATA,0,localip());SendMessageW(cb,CB_SETCURSEL,0,0);
 ULONG n=0;if(GetAdaptersInfo(NULL,&n)!=ERROR_BUFFER_OVERFLOW)return;
 IP_ADAPTER_INFO *list=malloc(n);if(!list)return;
 if(GetAdaptersInfo(list,&n)==NO_ERROR)for(IP_ADAPTER_INFO*a=list;a;a=a->Next)for(IP_ADDR_STRING *s=&a->IpAddressList;s;s=s->Next){
  DWORD x=readip(s->IpAddress.String);if(!privateip(x))continue;
  char desc[sizeof a->Description];lstrcpynA(desc,a->Description,sizeof desc);CharLowerBuffA(desc,lstrlenA(desc));
  if(strstr(desc,"tailscale"))lstrcpynA(ts,s->IpAddress.String,16);
  if(strstr(desc,"radmin"))lstrcpynA(rd,s->IpAddress.String,16);
  if(strstr(desc,"zerotier"))lstrcpynA(zt,s->IpAddress.String,16);
  wchar_t text[460];swprintf(text,460,L"%hs    /    %hs",s->IpAddress.String,a->Description);
  LRESULT i=SendMessageW(cb,CB_ADDSTRING,0,(LPARAM)text);if(i>=0){SendMessageW(cb,CB_SETITEMDATA,i,x);
   if(strstr(desc,"tailscale"))providerIndex[0]=i;
   if(strstr(desc,"radmin"))providerIndex[1]=i;
   if(strstr(desc,"zerotier"))providerIndex[2]=i;
  }
 }
 free(list);
 wchar_t summary[200];swprintf(summary,200,L"Tailscale   %hs      Radmin   %hs      ZeroTier   %hs",ts,rd,zt);
 SetWindowTextW(networkStatus,summary);
}
static int copydata(SOCKET a,SOCKET b){
 char buf[16384];int n=recv(a,buf,sizeof buf,0);if(n<=0)return 0;
 for(int k=0;k<n;){int r=send(b,buf+k,n-k,0);if(r<=0)return 0;k+=r;}return 1;
}
static unsigned __stdcall pipepair(void*ctx){
 Pair*p=ctx;SOCKET a=p->a,b=p->b;LONG gen=p->gen;free(p);
 DWORD ms=4000;setsockopt(a,SOL_SOCKET,SO_SNDTIMEO,(char*)&ms,sizeof ms);setsockopt(b,SOL_SOCKET,SO_SNDTIMEO,(char*)&ms,sizeof ms);
 int left=1,right=1;
 while(gen==epoch&&(left||right)){
  fd_set f;FD_ZERO(&f);if(left)FD_SET(a,&f);if(right)FD_SET(b,&f);struct timeval tv={0,200000};
  if(select(0,&f,NULL,NULL,&tv)<0||gen!=epoch)break;
  if(FD_ISSET(a,&f)&&!copydata(a,b)){left=0;shutdown(b,SD_SEND);}
  if(FD_ISSET(b,&f)&&!copydata(b,a)){right=0;shutdown(a,SD_SEND);}
 }
 closesocket(a);closesocket(b);InterlockedDecrement(&streams);return 0;
}
static SOCKET connectlocal(void){
 SOCKET s=socket(AF_INET,udp?SOCK_DGRAM:SOCK_STREAM,0);
 if(s==INVALID_SOCKET)return s;
 if(connect(s,(struct sockaddr*)&dst,sizeof dst)){closesocket(s);return INVALID_SOCKET;}return s;
}
static unsigned __stdcall serve(void*ctx){
 LONG gen=(LONG)(intptr_t)ctx;SOCKET b=INVALID_SOCKET;Addr peer={0};char pkt[65536];
 while(gen==epoch){
  fd_set f;FD_ZERO(&f);FD_SET(listener,&f);if(b!=INVALID_SOCKET)FD_SET(b,&f);
  struct timeval tv={0,200000};if(select(0,&f,NULL,NULL,&tv)<0||gen!=epoch)break;
  if(udp&&b!=INVALID_SOCKET&&FD_ISSET(b,&f)){
   int n=recv(b,pkt,sizeof pkt,0);if(n>=0)sendto(listener,pkt,n,0,(struct sockaddr*)&peer,sizeof peer);
   else{closesocket(b);b=INVALID_SOCKET;}
  }
  if(!FD_ISSET(listener,&f))continue;
  Addr from;int size=sizeof from;
  if(udp){
   int n=recvfrom(listener,pkt,sizeof pkt,0,(struct sockaddr*)&from,&size);
   if(n<0||from.sin_addr.s_addr!=allowed.sin_addr.s_addr)continue;
   if(b==INVALID_SOCKET||peer.sin_port!=from.sin_port){
    if(b!=INVALID_SOCKET)closesocket(b);b=connectlocal();peer=from;
   }
   if(b!=INVALID_SOCKET)send(b,pkt,n,0);
  }else{
   SOCKET a=accept(listener,(struct sockaddr*)&from,&size);if(a==INVALID_SOCKET)continue;
   if(from.sin_addr.s_addr!=allowed.sin_addr.s_addr||streams>=20){closesocket(a);continue;}
   SOCKET s=connectlocal();if(s==INVALID_SOCKET){closesocket(a);continue;}
   Pair*p=calloc(1,sizeof *p);if(!p){closesocket(a);closesocket(s);continue;}
   p->a=a;p->b=s;p->gen=gen;InterlockedIncrement(&streams);
   HANDLE h=(HANDLE)_beginthreadex(NULL,0,pipepair,p,0,NULL);
   if(h)CloseHandle(h);else{InterlockedDecrement(&streams);free(p);closesocket(a);closesocket(s);}
  }
 }
 if(b!=INVALID_SOCKET)closesocket(b);return 0;
}
static void endhost(void){
 InterlockedIncrement(&epoch);
 if(thread){WaitForSingleObject(thread,INFINITE);CloseHandle(thread);thread=NULL;}
 if(listener!=INVALID_SOCKET){closesocket(listener);listener=INVALID_SOCKET;}
}
static int begin(void){
 listener=socket(AF_INET,udp?SOCK_DGRAM:SOCK_STREAM,0);int on=1;
 if(listener==INVALID_SOCKET)return 0;
 if(setsockopt(listener,SOL_SOCKET,SO_EXCLUSIVEADDRUSE,(char*)&on,sizeof on)||bind(listener,(struct sockaddr*)&bindaddr,sizeof bindaddr)||(!udp&&listen(listener,12))){endhost();return 0;}
 thread=(HANDLE)_beginthreadex(NULL,0,serve,(void*)(intptr_t)epoch,0,NULL);
 if(!thread){endhost();return 0;}return 1;
}
static void toggle(int running){
 HWND fields[]={cb,ip,sp,dp,mode,proto,go,GetDlgItem(w,10)};
 for(int i=0;i<8;i++)EnableWindow(fields[i],!running);
 EnableWindow(stop,running);
 for(int j=20;j<=22;j++)EnableWindow(GetDlgItem(w,j),!running);
 if(!running){
  int remote=SendMessageW(cb,CB_GETCURSEL,0,0)>0;
  EnableWindow(ip,remote);if(!remote)SetWindowTextW(ip,L"127.0.0.1");
  else {char a[64];GetWindowTextA(ip,a,64);if(!strcmp(a,"127.0.0.1"))SetWindowTextW(ip,L"");}
  if(SendMessageW(mode,CB_GETCURSEL,0,0)==1){SendMessageW(proto,CB_SETCURSEL,0,0);EnableWindow(proto,FALSE);}
 }
}
static void start(void){
 int i=SendMessageW(cb,CB_GETCURSEL,0,0);DWORD local=SendMessageW(cb,CB_GETITEMDATA,i,0);
 char txt[48];GetWindowTextA(ip,txt,48);DWORD peer=readip(txt);
 unsigned src=GetDlgItemInt(w,4,NULL,FALSE),dest=GetDlgItemInt(w,5,NULL,FALSE);
 if(!src||!dest||src>65535||dest>65535||(!i&&src==dest)){SetWindowTextW(info,L"Выберите порты 1–65535. На одном адресе нужны разные порты.");return;}
 if(i<0||(i&&(!privateip(local)||!privateip(peer)||peer==local))){SetWindowTextW(info,L"Укажите конкретный IPv4 второго устройства в своей сети.");return;}
 udp=SendMessageW(proto,CB_GETCURSEL,0,0)==1;
 wchar_t msg[510];struct in_addr addr;addr.s_addr=local;
 swprintf(msg,510,L"%ls %hs:%u → 127.0.0.1:%u     /     доступ для %hs",udp?L"UDP":L"TCP",inet_ntoa(addr),src,dest,i?txt:"127.0.0.1");
 if(i){wchar_t ask[670];swprintf(ask,670,L"%ls\r\nОткрыть доступ к вашей службе? Фильтр IP не заменяет пароль. Используйте только доверенную сеть.",msg);
 if(MessageBoxW(w,ask,TITLE,MB_YESNO|MB_DEFBUTTON2|MB_ICONWARNING)!=IDYES)return;}
 bindaddr=address(local,src);allowed=address(i?peer:localip(),0);dst=address(localip(),dest);
 if(!begin()){SetWindowTextW(info,L"Проверьте выбранный адаптер и свободен ли входной порт.");return;}
 SetWindowTextW(info,msg);toggle(1);
}
static HWND ui(const wchar_t*cls,const wchar_t*s,int id,int x,int y,int width,int h,DWORD style){
 HWND c=CreateWindowW(cls,s,WS_CHILD|WS_VISIBLE|style,x,y,width,h,w,(HMENU)(intptr_t)id,GetModuleHandleW(NULL),NULL);
 SendMessageW(c,WM_SETFONT,(WPARAM)font,TRUE);return c;
}
static void label(const wchar_t*s,int x,int y,int width){ui(L"STATIC",s,0,x,y,width,23,0);}
static HWND combo(int id,int x,int y,int width,const wchar_t*a,const wchar_t*b){
 HWND c=ui(L"COMBOBOX",L"",id,x,y,width,180,CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP);
 if(a){SendMessageW(c,CB_ADDSTRING,0,(LPARAM)a);SendMessageW(c,CB_ADDSTRING,0,(LPARAM)b);SendMessageW(c,CB_SETCURSEL,0,0);}return c;
}
static LRESULT CALLBACK window(HWND wnd,UINT m,WPARAM wp,LPARAM lp){
 if(m==WM_CREATE){
  w=wnd;font=CreateFontW(-15,0,0,0,400,0,0,0,DEFAULT_CHARSET,0,0,0,0,L"Tahoma");
  label(L"Подключённая сеть   /   LAN, Radmin VPN, Tailscale или ZeroTier",18,16,560);
  ui(L"BUTTON",L"Tailscale",20,18,376,172,32,WS_TABSTOP);
  ui(L"BUTTON",L"Radmin VPN",21,204,376,172,32,WS_TABSTOP);
  ui(L"BUTTON",L"ZeroTier",22,390,376,172,32,WS_TABSTOP);
  networkStatus=ui(L"STATIC",L"",0,18,350,559,30,0);
  cb=combo(1,18,44,423,NULL,NULL);adapters();
  ui(L"BUTTON",L"Обновить",10,447,40,114,32,WS_TABSTOP);
  mode=combo(2,18,88,325,L"Игра или приложение",L"Доступ к локальному SOCKS5");
  proto=combo(3,355,88,206,L"TCP",L"UDP");
  label(L"Входной порт",18,136,157);label(L"Порт приложения",189,136,169);label(L"Разрешённый IPv4",365,136,195);
  sp=ui(L"EDIT",L"25566",4,18,163,156,25,WS_BORDER|ES_NUMBER|WS_TABSTOP);
  dp=ui(L"EDIT",L"25565",5,189,163,162,25,WS_BORDER|ES_NUMBER|WS_TABSTOP);
  ip=ui(L"EDIT",L"127.0.0.1",6,365,163,196,25,WS_BORDER|WS_TABSTOP);
  SendMessageW(ip,EM_LIMITTEXT,15,0);SendMessageW(sp,EM_LIMITTEXT,5,0);SendMessageW(dp,EM_LIMITTEXT,5,0);
  go=ui(L"BUTTON",L"Открыть порт",7,18,211,172,38,WS_TABSTOP);stop=ui(L"BUTTON",L"Остановить",8,204,211,172,38,WS_TABSTOP);
  info=ui(L"STATIC",L"Сначала запустите приложение или SOCKS5 на локальном порту.\r\nБрандмауэр и роутер не меняются.",0,18,270,555,78,0);
  toggle(0);return 0;
 }
 if(m==WM_COMMAND){
  int id=LOWORD(wp);
  if(HIWORD(wp)==CBN_SELCHANGE&&(id==1||id==2)){
   if(id==2){int proxy=SendMessageW(mode,CB_GETCURSEL,0,0)==1;SetWindowTextW(dp,proxy?L"10808":L"25565");SetWindowTextW(sp,proxy?L"10809":L"25566");}
   toggle(0);
  }
  if(id>=20&&id<=22&&HIWORD(wp)==BN_CLICKED&&!thread){
   adapters();int index=providerIndex[id-20];SendMessageW(cb,CB_SETCURSEL,index,0);toggle(0);
   SetWindowTextW(info,index?L"Сеть выбрана. Введите IPv4 второго устройства и проверьте порты.":L"IPv4 этой сети не найден. Подключитесь в клиенте сети или выберите адаптер вручную.");return 0;
  }
  if(id==7&&HIWORD(wp)==BN_CLICKED&&!thread)start();
  if(id==8&&HIWORD(wp)==BN_CLICKED){endhost();toggle(0);SetWindowTextW(info,L"Входной порт закрыт.");}
  if(id==10&&HIWORD(wp)==BN_CLICKED&&!thread){adapters();toggle(0);}return 0;
 }
 if(m==WM_DESTROY){endhost();PostQuitMessage(0);return 0;}
 return DefWindowProcW(wnd,m,wp,lp);
}
int WINAPI WinMain(HINSTANCE h,HINSTANCE prev,LPSTR args,int show){
 WSADATA data;if(WSAStartup(MAKEWORD(2,2),&data))return 1;
 WNDCLASSW c={0};c.lpfnWndProc=window;c.hInstance=h;c.hCursor=LoadCursor(NULL,IDC_ARROW);c.hbrBackground=(HBRUSH)(COLOR_BTNFACE+1);c.lpszClassName=L"DimoboxHost";RegisterClassW(&c);
 HWND wnd=CreateWindowW(c.lpszClassName,TITLE,WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,CW_USEDEFAULT,CW_USEDEFAULT,595,466,NULL,NULL,h,NULL);
 if(!wnd)return 1;ShowWindow(wnd,SW_SHOW);MSG m;
 while(GetMessageW(&m,NULL,0,0)>0)if(!IsDialogMessageW(wnd,&m)){TranslateMessage(&m);DispatchMessageW(&m);}return 0;
}
