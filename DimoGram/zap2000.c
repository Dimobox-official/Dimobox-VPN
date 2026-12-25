//go:build ignore

#include "net.h"
#include "profile.h"
#include "relay.h"
static wchar_t base[MAX_PATH];
static int tcpLocal(int port,int wait){
 SOCKET s=socket(AF_INET,SOCK_STREAM,6);if(s==INVALID_SOCKET)return 0;
 struct sockaddr_in a={0};a.sin_family=AF_INET;a.sin_addr.s_addr=htonl(INADDR_LOOPBACK);a.sin_port=htons(port);
 u_long on=1;ioctlsocket(s,FIONBIO,&on);int rc=connect(s,(struct sockaddr*)&a,sizeof a);
 fd_set fd;FD_ZERO(&fd);FD_SET(s,&fd);struct timeval tv={0,wait*1000};
 int ok=rc==0||(WSAGetLastError()==WSAEWOULDBLOCK&&select(0,NULL,&fd,NULL,&tv)>0);
 closesocket(s);return ok;
}
#include <shellapi.h>
#define APP L"Dimobox Zapret 2000"
static HWND win;
static int zRunning;
static void say(const wchar_t*t){ SetDlgItemTextW(win,201,t); }
#include "zap46.h"
#include "standalone.h"
static NOTIFYICONDATAW ni;
static INT_PTR CALLBACK dlg(HWND h,UINT msg,WPARAM w,LPARAM l){
 switch(msg){
 case WM_INITDIALOG:
  win=h;zChoice=prefRead46();
  ni.cbSize=NOTIFYICONDATAW_V1_SIZE;ni.hWnd=h;ni.uID=1;ni.uFlags=NIF_ICON|NIF_TIP|NIF_MESSAGE;
  ni.uCallbackMessage=WM_APP+9;ni.hIcon=LoadIconA(NULL,IDI_APPLICATION);
  lstrcpyW(ni.szTip,APP);Shell_NotifyIconW(NIM_ADD,&ni);
  SetTimer(h,1,400,NULL);if(l)zCommand50(1);return TRUE;
 case WM_TIMER:
  zPoll();SetDlgItemTextW(h,202,zRunning?L"Остановить":L"Запустить");
  EnableWindow(GetDlgItem(h,202),!zTesting);return TRUE;
 case WM_APP+46:zReport((int)w);return TRUE;
 case WM_APP+9:
  if(l==WM_LBUTTONUP){ShowWindow(h,SW_RESTORE);SetForegroundWindow(h);}
  if(l==WM_RBUTTONUP){
   HMENU m=zBuild50();AppendMenuW(m,MF_SEPARATOR,0,NULL);AppendMenuW(m,MF_STRING,200,L"Выход");
   POINT p;GetCursorPos(&p);SetForegroundWindow(h);
   int n=TrackPopupMenu(m,TPM_RIGHTBUTTON|TPM_RETURNCMD,p.x,p.y,0,h,NULL);DestroyMenu(m);
   if(n==200)SendMessageW(h,WM_CLOSE,0,0);else zCommand50(n);
  }return TRUE;
 case WM_COMMAND:
  switch(LOWORD(w)){
  case 202:zCommand50(1);return TRUE;
  case 203:zMenu();return TRUE;
  case 204:if(Shell_NotifyIconW(NIM_MODIFY,&ni)||Shell_NotifyIconW(NIM_ADD,&ni))ShowWindow(h,SW_HIDE);return TRUE;
  case IDCANCEL:SendMessageW(h,WM_CLOSE,0,0);return TRUE;
  }break;
 case WM_CLOSE:zCancel=1;zStop();Shell_NotifyIconW(NIM_DELETE,&ni);EndDialog(h,0);return TRUE;
 }
 return FALSE;
}
int WINAPI WinMain(HINSTANCE h,HINSTANCE prev,LPSTR args,int show){
 if(!initnet()){MessageBoxW(NULL,L"Проверьте файл cacert.pem рядом с программой.",APP,MB_ICONERROR);return 1;}
 DWORD n=GetModuleFileNameW(NULL,base,MAX_PATH);if(!n||n>=MAX_PATH)return 1;*wcsrchr(base,92)=0;
 if(!strncmp(args,"--tpws",6)&&strlen(args)==7&&args[6]>='0'&&args[6]<='2')return zServe(args[6]-'0');
 if(EQ(args,"--test")){
  if(!zLaunch())return 2;
  int ok=0;
  for(int i=0;i<60&&!ok;i++){
   Sleep(50);TLS*t=openlink("127.0.0.1",10809,NULL);if(!t)continue;
   unsigned char b[2];ok=put(t->s,(unsigned char*)"\5\1\0",3)&&exact(t->s,b,2)&&b[0]==5&&!b[1];drop(t);
  }
  zStop();return ok?0:3;
 }
 return DialogBoxParamW(h,MAKEINTRESOURCEW(200),NULL,dlg,!strncmp(args,"--startup ",10));
}



