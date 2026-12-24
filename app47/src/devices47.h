// Read snapshots from the embedded endpoint. No HTTP listener or files.
typedef struct {wchar_t ip[52],v6[52],name[256],dns[256],os[48];int online,self;} Device47;
static Device47 *devices,*incoming;
static int deviceCount,inCount,collecting,peerLen;
static char peerLine[4096];
static wchar_t localIP[52];
static HWND peerWnd,peerSearch,peerList,peerInfo;
static int peerCopy(HWND owner,const wchar_t*s){
 if(!s||!*s||!OpenClipboard(owner))return 0;
 size_t n=(wcslen(s)+1)*sizeof(wchar_t);HGLOBAL h=GlobalAlloc(GMEM_MOVEABLE,n);
 void *p=h?GlobalLock(h):NULL;int ok=0;
 if(p){memcpy(p,s,n);GlobalUnlock(h);if(EmptyClipboard()&&SetClipboardData(CF_UNICODETEXT,h))ok=1;}
 if(h&&!ok)GlobalFree(h);CloseClipboard();return ok;
}
static Device47* chosen47(void){
 LRESULT k=SendMessageW(peerList,LB_GETCURSEL,0,0);if(k==LB_ERR)return NULL;
 LRESULT idx=SendMessageW(peerList,LB_GETITEMDATA,k,0);
 return idx>=0&&idx<deviceCount?devices+idx:NULL;
}
static void details47(void){
 Device47*d=chosen47();wchar_t line[700];
 if(d)swprintf(line,700,L"%ls   •   %ls\r\n%ls   %ls",d->dns,d->os,d->ip,d->v6);
 else lstrcpyW(line,deviceCount?L"Совпадений нет":tailActive?L"Ожидание данных сети…":L"Подключите Tailscale через меню в трее.");
 SetWindowTextW(peerInfo,line);
 for(int i=3;i<=5;i++)EnableWindow(GetDlgItem(peerWnd,i),d&&(i==3?*d->ip:i==4?*d->v6:*d->dns));
}
static int contains47(wchar_t*s,wchar_t*q){
 int n=lstrlenW(q);if(!n)return 1;
 for(;*s;s++)if(!_wcsnicmp(s,q,n))return 1;return 0;
}
static void refresh47(const wchar_t*keep){
 if(!peerWnd)return;
 wchar_t q[256],label[440];GetWindowTextW(peerSearch,q,256);
 SendMessageW(peerList,WM_SETREDRAW,FALSE,0);SendMessageW(peerList,LB_RESETCONTENT,0,0);
 int sel=0;
 for(int i=0;i<deviceCount;i++){
  Device47*d=devices+i;
  if(!contains47(d->name,q)&&!contains47(d->dns,q)&&!contains47(d->ip,q)&&!contains47(d->v6,q)&&!contains47(d->os,q))continue;
  swprintf(label,440,L"%ls   •   %ls   •   %ls",d->self?L"Этот ПК":d->online?L"В сети":L"Не в сети",*d->ip?d->ip:d->v6,d->name);
  LRESULT row=SendMessageW(peerList,LB_ADDSTRING,0,(LPARAM)label);
  if(row>=0){SendMessageW(peerList,LB_SETITEMDATA,row,i);if(keep&&!wcscmp(keep,*d->ip?d->ip:d->v6))sel=row;}
 }
 SendMessageW(peerList,LB_SETCURSEL,sel,0);SendMessageW(peerList,WM_SETREDRAW,TRUE,0);InvalidateRect(peerList,NULL,TRUE);details47();
}
static void peerReset(void){
 free(devices);free(incoming);devices=incoming=NULL;deviceCount=inCount=collecting=peerLen=0;localIP[0]=0;refresh47(NULL);
}
static int order47(const void*a,const void*b){
 const Device47*x=a,*y=b;
 if(x->self!=y->self)return y->self-x->self;
 if(x->online!=y->online)return y->online-x->online;
 int k=_wcsicmp(x->name,y->name);return k?k:wcscmp(x->ip,y->ip);
}
static void peerParse(char*s){
 if(!strcmp(s,"TS-BEGIN")){free(incoming);incoming=NULL;inCount=0;collecting=1;return;}
 if(!collecting)return;
 if(!strcmp(s,"TS-END")){
  collecting=0;
  if(inCount>1)qsort(incoming,inCount,sizeof(Device47),order47);
  if(inCount==deviceCount&&(!inCount||!memcmp(incoming,devices,sizeof(Device47)*inCount))){free(incoming);incoming=NULL;return;}
  wchar_t keep[52]={0};Device47*old=peerWnd?chosen47():NULL;if(old)lstrcpyW(keep,*old->ip?old->ip:old->v6);
  free(devices);devices=incoming;incoming=NULL;deviceCount=inCount;localIP[0]=0;
  if(deviceCount&&devices->self)lstrcpyW(localIP,*devices->ip?devices->ip:devices->v6);
  refresh47(keep);return;
 }
 char*fields[7]={s};
 for(int j=1;j<7;j++){char*t=strchr(fields[j-1],'\t');if(!t)return;*t=0;fields[j]=t+1;}
 if((strcmp(s,"S")&&strcmp(s,"P"))||inCount>=16384)return;
 if(inCount%32==0){Device47*t=realloc(incoming,(inCount+32)*sizeof(Device47));if(!t){collecting=0;return;}incoming=t;}
 Device47*d=incoming+inCount;memset(d,0,sizeof *d);d->self=*s=='S';d->online=!strcmp(fields[1],"true");
 wchar_t*dest[]={d->ip,d->v6,d->name,d->dns,d->os};int caps[]={52,52,256,256,48};
 for(int i=0;i<5;i++)if(!MultiByteToWideChar(CP_UTF8,0,fields[i+2],-1,dest[i],caps[i]))return;
 if(*d->ip||*d->v6)inCount++;
}
static void peerPoll(void){
 DWORD n,got;char data[8192];
 for(int i=0;peerRead&&i<64&&PeekNamedPipe(peerRead,NULL,0,NULL,&n,NULL)&&n;i++){
  if(!ReadFile(peerRead,data,n>sizeof data?sizeof data:n,&got,NULL)||!got)break;
  for(DWORD j=0;j<got;j++)if(data[j]=='\n'){peerLine[peerLen]=0;peerParse(peerLine);peerLen=0;}
  else if(data[j]!='\r'&&peerLen<4095)peerLine[peerLen++]=data[j];
 }
}
static HWND deviceCtl47(LPCWSTR cls,LPCWSTR title,int id,int x,int y,int w,int h,DWORD flags){
 HWND c=CreateWindowExW(id==10||id==11?WS_EX_CLIENTEDGE:0,cls,title,WS_VISIBLE|WS_CHILD|flags,x,y,w,h,peerWnd,(HMENU)(INT_PTR)id,GetModuleHandleW(NULL),NULL);
 SendMessageW(c,WM_SETFONT,(WPARAM)GetStockObject(DEFAULT_GUI_FONT),TRUE);return c;
}
static LRESULT CALLBACK deviceProc47(HWND h,UINT m,WPARAM w,LPARAM l){
 if(m==WM_CREATE){
  peerWnd=h;deviceCtl47(L"STATIC",L"Поиск по имени, адресу или ОС",9,14,12,510,18,0);
  peerSearch=deviceCtl47(L"EDIT",L"",10,14,32,524,25,WS_TABSTOP|ES_AUTOHSCROLL);
  peerList=deviceCtl47(L"LISTBOX",L"",11,14,66,524,174,WS_TABSTOP|LBS_NOTIFY|WS_VSCROLL|LBS_NOINTEGRALHEIGHT);
  peerInfo=deviceCtl47(L"STATIC",L"",12,14,249,524,43,SS_NOPREFIX);
  deviceCtl47(L"BUTTON",L"Копировать IPv4",3,14,299,163,30,WS_TABSTOP);
  deviceCtl47(L"BUTTON",L"Копировать IPv6",4,187,299,163,30,WS_TABSTOP);
  deviceCtl47(L"BUTTON",L"Копировать DNS-имя",5,360,299,178,30,WS_TABSTOP);
  refresh47(NULL);return 0;
 }
 if(m==WM_COMMAND){
  int id=LOWORD(w),event=HIWORD(w);
  if(id==IDCANCEL){DestroyWindow(h);return 0;}
  if(id==10&&event==EN_CHANGE){refresh47(NULL);return 0;}
  if(id==11&&event==LBN_SELCHANGE){details47();return 0;}
  Device47*d=chosen47();
  if(d&&((id>=3&&id<=5)||(id==11&&event==LBN_DBLCLK)||id==IDOK)){
   wchar_t*s=id==5?d->dns:id==4||!*d->ip?d->v6:d->ip;
   SetWindowTextW(peerInfo,peerCopy(h,s)?L"Скопировано в буфер обмена":L"Буфер занят. Попробуйте ещё раз.");return 0;
  }
 }
 if(m==WM_DESTROY)peerWnd=NULL;
 return DefWindowProcW(h,m,w,l);
}
static void peerShow(void){
 if(!peerWnd){
  WNDCLASSW c={0};c.hInstance=GetModuleHandleW(NULL);c.hCursor=LoadCursor(NULL,IDC_ARROW);c.hIcon=LoadIconW(c.hInstance,MAKEINTRESOURCEW(1));c.hbrBackground=(HBRUSH)(COLOR_BTNFACE+1);
  c.lpszClassName=L"DimoboxPeers47";c.lpfnWndProc=deviceProc47;RegisterClassW(&c);
  CreateWindowExW(WS_EX_APPWINDOW,c.lpszClassName,L"Tailscale   /   Устройства сети",WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,CW_USEDEFAULT,CW_USEDEFAULT,565,380,NULL,NULL,c.hInstance,NULL);
 }
 if(peerWnd){ShowWindow(peerWnd,SW_RESTORE);SetForegroundWindow(peerWnd);SetFocus(peerSearch);}
}
