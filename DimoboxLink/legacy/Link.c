#define WIN32_LEAN_AND_MEAN
#define UNICODE
#define _UNICODE
#include <winsock2.h>
#include <windows.h>
#include <shlobj.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
#define MAXPAIRS 48
#define GB 1000000000ULL
#define WM_LINK (WM_APP+3)
typedef unsigned long long U64;
typedef struct { SOCKET a,b; int busy; } Pair;
static Pair pairs[MAXPAIRS];
static CRITICAL_SECTION guard;
static SOCKET listener=INVALID_SOCKET;
static HWND window,editPort,editLimit,action,usage,status,route,hardBox;
static HFONT font,title;
static wchar_t file[MAX_PATH],temp[MAX_PATH];
static U64 used,committed,limit=45*GB;
static int month,hard=1,failed,up,local,active,errors,testing;
static volatile LONG running;
static int period(void){ SYSTEMTIME t;GetLocalTime(&t);return 100*t.wYear+t.wMonth; }
static int save(U64 amount){
 if(testing){committed=amount;return 1;}
 char data[100];DWORD wrote;
 int n=sprintf(data,"%d|%I64u|%I64u|%s",month,amount,limit,hard?"True":"False");
 HANDLE f=CreateFileW(temp,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
 if(f!=INVALID_HANDLE_VALUE){
  int ok=WriteFile(f,data,n,&wrote,NULL)&&wrote==(DWORD)n&&FlushFileBuffers(f);
  CloseHandle(f);
  if(ok&&MoveFileExW(temp,file,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){committed=amount;return 1;}
 }
 failed=1;return 0;
}
static int loadBudget(void){
 wchar_t dir[MAX_PATH];
 if(SHGetFolderPathW(NULL,CSIDL_LOCAL_APPDATA|CSIDL_FLAG_CREATE,NULL,0,dir)!=S_OK || lstrlenW(dir)>MAX_PATH-40)return 0;
 lstrcatW(dir,L"\\DimoboxLink");CreateDirectoryW(dir,NULL);
 wsprintfW(file,L"%s\\usage.txt",dir);wsprintfW(temp,L"%s\\native.new",dir);
 HANDLE f=CreateFileW(file,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,0);
 if(f==INVALID_HANDLE_VALUE){if(GetLastError()!=ERROR_FILE_NOT_FOUND)return 0;month=period();return save(0);}
 char data[128]={0},flag[8]={0};DWORD n;
 int ok=ReadFile(f,data,127,&n,NULL);CloseHandle(f);
 if(!ok||n==127||sscanf(data,"%d|%I64u|%I64u|%7s",&month,&used,&limit,flag)!=4||
    limit<GB||limit>99999*GB||month<200001||used>1000000000ULL*GB||
    (strcmp(flag,"True")&&strcmp(flag,"False")))return 0;
 hard=!strcmp(flag,"True");committed=used;return 1;
}
static void roll(void){int p=period();if(p>month){month=p;used=0;save(0);}}
static int reserve(int n){
 EnterCriticalSection(&guard);roll();
 if(failed||!running)n=0;
 else if(hard && (used>=limit || (U64)n>limit-used))n=used>=limit?0:(int)(limit-used);
 if(n&&used+n>committed){
  U64 max=used+4194304;
  if(!save(hard&&max>limit?limit:max))n=0;
 }
 used+=n;LeaveCriticalSection(&guard);return n;
}
static int exact(SOCKET s,char *b,int n,int write){
 while(n>0){int k=write?send(s,b,n,0):recv(s,b,n,0);if(k<=0)return 0;n-=k;b+=k;}return 1;
}
static int endpoint(SOCKET s,int port,int bindOnly){
 struct sockaddr_in a={0};a.sin_family=AF_INET;a.sin_addr.s_addr=htonl(INADDR_LOOPBACK);a.sin_port=htons((unsigned short)port);
 if(bindOnly)return !bind(s,(struct sockaddr*)&a,sizeof a);
 return !connect(s,(struct sockaddr*)&a,sizeof a);
}
static void timeout(SOCKET s,int ms){
 setsockopt(s,SOL_SOCKET,SO_RCVTIMEO,(char*)&ms,sizeof ms);
 setsockopt(s,SOL_SOCKET,SO_SNDTIMEO,(char*)&ms,sizeof ms);
}
static int hello(SOCKET s){
 char h[2];return exact(s,"\5\1\0",3,1)&&exact(s,h,2,0)&&h[0]==5&&!h[1];
}
static int packet(SOCKET s,unsigned char*b){
 if(!exact(s,(char*)b,4,0)||b[0]!=5||b[2]!=0)return 0;
 int n=b[3]==1?4:b[3]==4?16:0,at=4;
 if(b[3]==3){if(!exact(s,(char*)b+4,1,0))return 0;n=b[4];at++;}
 return n&&exact(s,(char*)b+at,n+2,0)?at+n+2:0;
}
static int handshake(Pair*p){
 unsigned char b[272];int n;
 timeout(p->a,12000);timeout(p->b,12000);
 if(!exact(p->a,(char*)b,2,0)||b[0]!=5||!b[1])return 0;
 n=b[1];if(!exact(p->a,(char*)b,n,0))return 0;
 if(!memchr(b,0,n)){exact(p->a,"\5\377",2,1);return 0;}
 if(!exact(p->a,"\5\0",2,1))return 0;
 n=packet(p->a,b);
 if(!n||b[1]!=1||!endpoint(p->b,up,0)||!hello(p->b)||!exact(p->b,(char*)b,n,1)||!(n=packet(p->b,b))){
  exact(p->a,"\5\1\0\1\0\0\0\0\0\0",10,1);return 0;
 }
 return exact(p->a,(char*)b,n,1)&&b[1]==0;
}
static int forward(SOCKET a,SOCKET b,char *buf){
 int n=recv(a,buf,32768,0);if(n<=0)return n;
 int m=reserve(n),off=0;
 while(off<m){int k=send(b,buf+off,m-off,0);if(k<=0)break;off+=k;}
 if(off<m){EnterCriticalSection(&guard);if(used>=(U64)(m-off))used-=m-off;LeaveCriticalSection(&guard);}
 return off==n?1:-1;
}
static void release(Pair*p,int error){
 EnterCriticalSection(&guard);
 closesocket(p->a);closesocket(p->b);p->busy=0;active--;errors+=error;
 LeaveCriticalSection(&guard);
}
static DWORD WINAPI worker(LPVOID arg){
 Pair*p=arg;char buf[32768];int a=1,b=1;
 if(!handshake(p)){release(p,1);return 0;}
 while(running&&(a||b)){
  fd_set set;FD_ZERO(&set);if(a)FD_SET(p->a,&set);if(b)FD_SET(p->b,&set);
  struct timeval tv={a&&b?300:30,0};
  if(select(0,&set,NULL,NULL,&tv)<=0)break;
  if(FD_ISSET(p->a,&set)){int k=forward(p->a,p->b,buf);if(k<0)break;if(!k){a=0;shutdown(p->b,SD_SEND);}}
  if(FD_ISSET(p->b,&set)){int k=forward(p->b,p->a,buf);if(k<0)break;if(!k){b=0;shutdown(p->a,SD_SEND);}}
 }
 release(p,0);return 0;
}
static int start(int port){
 if(running||active||port<1||port>65535||failed||(hard&&used>=limit))return 0;
 SOCKET s=socket(AF_INET,SOCK_STREAM,0);if(s==INVALID_SOCKET)return 0;
 BOOL yes=1;setsockopt(s,SOL_SOCKET,SO_EXCLUSIVEADDRUSE,(char*)&yes,sizeof yes);
 struct sockaddr_in a;int len=sizeof a;
 if(!endpoint(s,0,1)||listen(s,MAXPAIRS)||getsockname(s,(struct sockaddr*)&a,&len)||
    ntohs(a.sin_port)==port||WSAAsyncSelect(s,window,WM_LINK,FD_ACCEPT)){closesocket(s);return 0;}
 listener=s;local=ntohs(a.sin_port);up=port;errors=0;InterlockedExchange(&running,1);return 1;
}
static void acceptOne(void){
 SOCKET s=accept(listener,NULL,NULL);if(s==INVALID_SOCKET)return;
 u_long v=0;WSAAsyncSelect(s,window,0,0);ioctlsocket(s,FIONBIO,&v);
 EnterCriticalSection(&guard);int i;
 for(i=0;i<MAXPAIRS&&pairs[i].busy;i++){}
 if(!running||i==MAXPAIRS){closesocket(s);LeaveCriticalSection(&guard);return;}
 Pair*p=pairs+i;p->busy=1;p->a=s;p->b=socket(AF_INET,SOCK_STREAM,0);active++;
 DWORD tid;HANDLE t=p->b==INVALID_SOCKET?NULL:CreateThread(NULL,0,worker,p,0,&tid);
 if(t)CloseHandle(t);else release(p,1);
 LeaveCriticalSection(&guard);
}
static void stop(void){
 InterlockedExchange(&running,0);
 if(listener!=INVALID_SOCKET){closesocket(listener);listener=INVALID_SOCKET;}
 EnterCriticalSection(&guard);
 for(int i=0;i<MAXPAIRS;i++)if(pairs[i].busy){shutdown(pairs[i].a,SD_BOTH);shutdown(pairs[i].b,SD_BOTH);}
 if(!failed&&committed!=used)save(used);
 LeaveCriticalSection(&guard);
}
static HWND control(LPCWSTR kind,LPCWSTR text,DWORD style,int x,int y,int width,int h,int id){
 HWND c=CreateWindowExW(kind[0]=='E'?WS_EX_CLIENTEDGE:0,kind,text,WS_CHILD|WS_VISIBLE|style,x,y,width,h,window,(HMENU)(INT_PTR)id,GetModuleHandleW(NULL),NULL);
 SendMessageW(c,WM_SETFONT,(WPARAM)font,TRUE);return c;
}
static void refresh(void){
 wchar_t txt[192];EnterCriticalSection(&guard);roll();
 int full=hard&&used>=limit;
 if(running&&(failed||full))stop();
 wsprintfW(txt,L"За месяц   %lu,%03lu / %lu ГБ     •     Соединений   %d",(DWORD)(used/GB),(DWORD)((used%GB)/1000000),(DWORD)(limit/GB),active);
 SetWindowTextW(usage,txt);
 if(running)wsprintfW(txt,L"SOCKS5 Link     127.0.0.1:%d",local);
 else lstrcpyW(txt,L"Прокси Link выключен");
 SetWindowTextW(route,txt);
 SetWindowTextW(action,running?L"Остановить Link":L"Включить Link");
 EnableWindow(editLimit,!running);EnableWindow(editPort,!running);EnableWindow(hardBox,!running);
 EnableWindow(action,!failed&&(running||!active));
 if(failed)SetWindowTextW(status,L"Ошибка сохранения. Передача остановлена.");
 else if(full)SetWindowTextW(status,L"Порог достигнут. Остановлен только Link.");
 else if(running&&errors)SetWindowTextW(status,L"Ошибка соединения. Проверьте порт SOCKS5 и VPN.");
 else if(running)SetWindowTextW(status,used>=limit*8/10?L"Израсходовано более 80% порога.":L"Задайте этот адрес в браузере или другом приложении.");
 LeaveCriticalSection(&guard);
}
static void toggle(void){
 if(running){stop();SetWindowTextW(status,L"Остановлен только Link. Настройки VPN не менялись.");}
 else{
  UINT p=GetDlgItemInt(window,1,NULL,FALSE),g=GetDlgItemInt(window,2,NULL,FALSE);
  if(!p||p>65535||!g||g>99999){SetWindowTextW(status,L"Порт от 1 до 65535. Порог от 1 до 99999 ГБ.");return;}
  EnterCriticalSection(&guard);limit=GB*g;hard=IsDlgButtonChecked(window,3)==BST_CHECKED;save(used);LeaveCriticalSection(&guard);
  if(!start(p))SetWindowTextW(status,L"Не удалось запустить прокси. Проверьте порог.");
 }
 refresh();
}
static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
 if(m==WM_LINK){if((SOCKET)w==listener&&running)acceptOne();return 0;}
 if(m==WM_TIMER){refresh();return 0;}
 if(m==WM_COMMAND&&LOWORD(w)==4){toggle();return 0;}
 if(m==WM_DESTROY){stop();PostQuitMessage(0);return 0;}
 return DefWindowProcW(h,m,w,l);
}
int WINAPI WinMain(HINSTANCE instance,HINSTANCE old,LPSTR args,int show){
 testing=!strcmp(args,"--selftest");
 HANDLE lock=testing?NULL:CreateMutexW(NULL,FALSE,L"Local\\DimoboxLinkUser1");
 if(!testing&&(!lock||GetLastError()==ERROR_ALREADY_EXISTS)){
  MessageBoxW(NULL,L"Dimobox Link уже открыт или недоступен.",L"Dimobox Link",MB_OK);return 2;
 }
 InitializeCriticalSection(&guard);WSADATA ws;
 if(WSAStartup(MAKEWORD(2,2),&ws))return 3;
 if(testing)month=period();else if(!loadBudget()){MessageBoxW(NULL,L"Проверьте доступ к файлу счётчика DimoboxLink\\usage.txt.",L"Dimobox Link",MB_OK);return 4;}
 WNDCLASSW cls={0};cls.lpfnWndProc=proc;cls.hInstance=instance;cls.hCursor=LoadCursor(NULL,IDC_ARROW);
 cls.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(1));cls.hbrBackground=(HBRUSH)(COLOR_BTNFACE+1);cls.lpszClassName=L"DimoboxNativeLink";
 if(!RegisterClassW(&cls))return 5;
 DWORD style=WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX;RECT rc={0,0,478,333};AdjustWindowRect(&rc,style,FALSE);
 window=CreateWindowW(cls.lpszClassName,L"Dimobox Link   /   Win32",style,CW_USEDEFAULT,CW_USEDEFAULT,rc.right-rc.left,rc.bottom-rc.top,NULL,NULL,instance,NULL);
 if(!window)return 6;
 font=CreateFontW(-14,0,0,0,400,0,0,0,DEFAULT_CHARSET,0,0,0,0,L"Tahoma");
 title=CreateFontW(-20,0,0,0,700,0,0,0,DEFAULT_CHARSET,0,0,0,0,L"Tahoma");
 HWND label=control(L"STATIC",L"Dimobox Link",0,18,14,430,27,0);SendMessageW(label,WM_SETFONT,(WPARAM)title,TRUE);
 control(L"STATIC",L"Сначала включите локальный SOCKS5 в своём VPN.",0,18,49,447,21,0);
 control(L"STATIC",L"Порт VPN на 127.0.0.1",0,18,85,155,22,0);
 editPort=control(L"EDIT",L"10808",ES_NUMBER|WS_TABSTOP,175,81,73,26,1);
 control(L"STATIC",L"Порог, ГБ",0,277,85,89,22,0);
 editLimit=control(L"EDIT",L"",ES_NUMBER|WS_TABSTOP,371,81,86,26,2);
 SendMessageW(editPort,EM_LIMITTEXT,5,0);SendMessageW(editLimit,EM_LIMITTEXT,5,0);SetDlgItemInt(window,2,(UINT)(limit/GB),FALSE);
 hardBox=control(L"BUTTON",L"Останавливать Link при достижении порога",BS_AUTOCHECKBOX|WS_TABSTOP,18,119,442,22,3);
 CheckDlgButton(window,3,hard?BST_CHECKED:BST_UNCHECKED);
 usage=control(L"STATIC",L"",0,18,156,445,22,0);
 route=control(L"STATIC",L"",0,18,185,445,22,0);
 action=control(L"BUTTON",L"",BS_DEFPUSHBUTTON|WS_TABSTOP,18,212,190,34,4);
 status=control(L"STATIC",L"Укажите порт VPN и нажмите «Включить Link».",0,18,259,445,34,0);
 control(L"STATIC",L"Только трафик Link. Данные оператора могут отличаться.",0,18,300,450,24,0);
 refresh();
 if(testing){
  if(!start(10808))return 7;
  used=limit-1024;
  if(reserve(2048)!=1024||reserve(1))return 8;
  refresh();if(running)return 9;
  return 0;
 }
 SetTimer(window,1,1000,NULL);ShowWindow(window,show);UpdateWindow(window);
 MSG msg;while(GetMessageW(&msg,NULL,0,0)>0)if(!IsDialogMessageW(window,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}
 return 0;
}
