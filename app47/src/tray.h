#define DIMOGRAM_RELEASE_URL L"https://github.com/Dimobox-official/Dimobox-VPN/releases/download/dimogram-v0.4.2/DimoGram-0.4.2-Windows.zip"
#define ICONMSG (WM_APP+9)
static UINT taskbar;
static int inTray;
static void notifyTray(int add){
 NOTIFYICONDATAW t={0};t.cbSize=NOTIFYICONDATAW_V2_SIZE;t.hWnd=win;t.uID=1;t.uFlags=NIF_ICON|NIF_TIP|NIF_MESSAGE;t.uCallbackMessage=ICONMSG;
 t.hIcon=LoadIconW(GetModuleHandleW(NULL),MAKEINTRESOURCEW(activeUI?3:1));
 swprintf(t.szTip,120,L"Dimobox VPN • %ls\nTG %ls  /  Tailscale %ls",testing?L"тест":fetching?L"настройка":activeUI?L"SOCKS5 вкл":L"выкл",tg==2?L"вкл":tg?L"запуск":L"—",tsOnline?L"в сети":tailActive?L"вход":L"—");
 if(tsOnline&&localIP[0])swprintf(t.szTip,120,L"Dimobox VPN  •  Tailscale\n%ls   /   устройств %d",localIP,deviceCount);
 inTray=Shell_NotifyIconW(add?NIM_ADD:NIM_MODIFY,&t);
}
static void trayRemove(void){NOTIFYICONDATAW t={0};t.cbSize=NOTIFYICONDATAW_V2_SIZE;t.hWnd=win;t.uID=1;Shell_NotifyIconW(NIM_DELETE,&t);}
static void reveal(void){ShowWindow(win,SW_RESTORE);SetForegroundWindow(win);}
static void action(int);
static INT_PTR CALLBACK portDlg50(HWND h,UINT msg,WPARAM wp,LPARAM lp){
 if(msg==WM_INITDIALOG){
  SendDlgItemMessageW(h,701,EM_LIMITTEXT,5,0);
  SetDlgItemInt(h,701,GetDlgItemInt(win,11,NULL,FALSE),FALSE);return TRUE;
 }
 if(msg!=WM_COMMAND)return FALSE;
 if(LOWORD(wp)==IDCANCEL){EndDialog(h,0);return TRUE;}
 if(LOWORD(wp)==IDOK){
  BOOL numeric=FALSE;UINT port=GetDlgItemInt(h,701,&numeric,FALSE);
  if(!numeric||!port||port>65535){MessageBoxW(h,L"Введите порт от 1 до 65535.",APP,MB_ICONWARNING);return TRUE;}
  if(idle())SetDlgItemInt(win,11,port,FALSE);
  EndDialog(h,1);return TRUE;
 }
 return FALSE;
}
static void item50(HMENU m,UINT id,const wchar_t*text,int enabled){
 AppendMenuW(m,MF_STRING|(enabled?0:MF_GRAYED),id,text);
}
static void sub50(HMENU m,HMENU sub,const wchar_t*name,int enabled){
 AppendMenuW(m,MF_POPUP|(enabled?0:MF_GRAYED),(UINT_PTR)sub,name);
}
#include "parallel507.h"
static HMENU trayBuild50(int*warp){
 HMENU m=CreatePopupMenu(),list=CreatePopupMenu(),links=CreatePopupMenu(),ts=CreatePopupMenu();
 HMENU screen=CreatePopupMenu(),drivers=CreatePopupMenu(),prefs=CreatePopupMenu();
 int choice=(int)SendMessageW(profiles,LB_GETCURSEL,0,0);
 *warp=!tailActive&&activeUI&&choice>=0&&choice<count&&arr[choice].proto==WG;
 wchar_t title[192];UINT port=GetDlgItemInt(win,11,NULL,FALSE);
 item50(m,100,L"Открыть Dimobox",1);SetMenuDefaultItem(m,100,FALSE);
 AppendMenuW(m,MF_SEPARATOR,0,NULL);
 swprintf(title,192,L"%ls   ·   %ls   ·   %u",activeUI?L"Отключить":L"Подключить",tailActive?L"Tailscale":tapMode==2?L"Весь IPv4":tapMode?L"TAP":L"Прокси",port);
 item50(m,101,title,activeUI||(usable(4)&&!leader));
 HMENU services=CreatePopupMenu(),telegram=CreatePopupMenu(),tools=CreatePopupMenu();
 HMENU page=list;
 for(int i=0;i<count;i++){
  if(count>16&&i%16==0){
   page=CreatePopupMenu();swprintf(title,192,L"Профили %d – %d",i+1,min(i+16,count));
   sub50(list,page,title,1);
  }
  wchar_t name[350];swprintf(name,350,L"%d.  %hs:%d  /  %ls",i+1,arr[i].host,arr[i].port,labeltype(&arr[i]));
  AppendMenuW(page,MF_STRING|(choice==i?MF_CHECKED:0),1000+i,name);
 }
 sub50(links,list,L"Выбрать и подключить",count&&!testing&&!fetching&&!leader);
 item50(links,121,L"Вставить ссылку или подписку",usable(1));
 item50(links,122,L"Импортировать файл…",usable(2));
 item50(links,123,L"Обновить подписку…",usable(3));
 AppendMenuW(links,MF_SEPARATOR,0,NULL);
 item50(links,103,testing?L"Остановить тест":L"Проверить все профили…",usable(6)&&(!leader||testing));
 swprintf(title,192,L"Подписки и профили   ·   %d",count);sub50(m,links,title,1);
 item50(services,102,*warp?L"Отключить WireGuard":L"Подключить Cloudflare WARP…",!testing&&!fetching&&!leader);
 item50(telegram,104,tg?L"Остановить TG WS Proxy":L"Запустить TG WS Proxy",usable(7));
 item50(telegram,128,L"Предложить прокси в Telegram…",tg==2);
 item50(telegram,129,L"Открыть DimoGram",1);
#ifdef DIMOGRAM_RELEASE_URL
 item50(telegram,130,L"Скачать DimoGram • ТГ для старых ОС начиная с Windows 2000 x86 SP4",1);
#endif
 sub50(services,telegram,tg?L"Telegram   •   вкл":L"Telegram",1);
 swprintf(title,192,L"Скопировать мой IP    %ls",localIP);
 item50(ts,110,title,localIP[0]!=0);
 item50(ts,111,L"Устройства сети…",1);
 item50(ts,112,L"Открыть консоль в браузере",1);
 AppendMenuW(ts,MF_SEPARATOR,0,NULL);
 item50(ts,105,tailActive?L"Остановить Tailscale":L"Подключить Tailscale…",usable(8));
 sub50(services,ts,tsOnline?L"Tailscale   •   в сети":tailActive?L"Tailscale   •   вход…":L"Tailscale",1);
 item50(services,109,L"Radmin VPN   /   OpenRad…",usable(13));
 sub50(services,zBuild50(),zRunning?L"Zapret   •   вкл":L"Zapret",1);
 sub50(services,parallelMenu507(),L"Happ, Incy и локальные порты",1);
 item50(services,158,L"Dimobox Link  ·  VPN и лимит трафика…",1);
 item50(services,159,L"Dimobox Link  ·  режим Win32…",1);
 sub50(m,services,L"Сервисы",1);
 item50(tools,124,L"Хостинг…",usable(10));
 AppendMenuW(m,MF_SEPARATOR,0,NULL);
 driverOptions50(drivers);sub50(tools,drivers,L"Драйверы",1);
 options50(screen);sub50(tools,screen,movie50?L"Запись и скриншоты   •   REC":L"Запись и скриншоты",1);
 sub50(m,tools,L"Инструменты",1);
 if(movie50)item50(m,114,L"Остановить запись",1);
 item50(prefs,125,L"Режим подключения и маршруты…",usable(11));
 swprintf(title,192,L"Локальный порт   ·   %u…",port);item50(prefs,126,title,idle());
 item50(prefs,117,L"Автозапуск компонентов…",1);
 item50(prefs,127,L"Открыть инструкцию",1);
 sub50(m,prefs,L"Настройки",1);
 AppendMenuW(m,MF_SEPARATOR,0,NULL);
 item50(m,107,L"Остановить подключения клиента",activeUI||tg||zRunning||testing||registering||sideWarp.process||sideTail.process);
 item50(m,108,L"Выйти из Dimobox",1);
 return m;
}
static void trayCommand505(int id,int warp);
static void trayMenu(void){
 scan();peerPoll();int warp=0;HMENU m=trayBuild50(&warp);
 POINT p;GetCursorPos(&p);SetForegroundWindow(win);
 int id=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,win,NULL);DestroyMenu(m);PostMessageW(win,WM_NULL,0,0);
 trayCommand505(id,warp);
}
static void trayCommand505(int id,int warp){
 if(!id)return;
 if(id==158||id==159){
  wchar_t dir[MAX_PATH+16],path[MAX_PATH+48];
  swprintf(dir,MAX_PATH+16,L"%ls\\Link",base);
  swprintf(path,MAX_PATH+48,L"%ls\\DimoboxLink.exe",dir);
  if(id==159){
   wchar_t native[MAX_PATH+48];swprintf(native,MAX_PATH+48,L"%ls\\LinkNative.exe",dir);
   if(GetFileAttributesW(native)!=INVALID_FILE_ATTRIBUTES)lstrcpyW(path,native);
  }
  if((INT_PTR)ShellExecuteW(win,L"open",path,NULL,dir,SW_SHOWNORMAL)<=32)
   MessageBoxW(win,L"Проверьте установку модуля Link. Для запуска без .NET выберите режим Win32 в меню «Сервисы» через F8.",APP,MB_ICONWARNING);
  return;
 }
 if(id>=151&&id<=157)parallelCommand507(id);
 else if(id==100)reveal();
 else if(id==101)action(activeUI?5:4);
 else if(id==102){if(activeUI)action(5);if(!warp){stopAfter=0;action(9);}}
 else if(id==103)action(6);
 else if(id==104)action(7);
 else if(id==128&&tg==2)tgPrompt50(tgPort);
#ifdef DIMOGRAM_RELEASE_URL
 else if(id==130){if((INT_PTR)ShellExecuteW(win,L"open",DIMOGRAM_RELEASE_URL,NULL,NULL,SW_SHOWNORMAL)<=32)MessageBoxW(win,DIMOGRAM_RELEASE_URL,APP,MB_ICONINFORMATION);}
#endif
 else if(id==129){wchar_t path[MAX_PATH+32];swprintf(path,MAX_PATH+32,L"%ls\\DimoGram.exe",base);
 if((INT_PTR)ShellExecuteW(win,L"open",path,NULL,base,SW_SHOWNORMAL)<=32)MessageBoxW(win,L"Не удалось открыть DimoGram.",APP,MB_ICONWARNING);}
 else if(id==105)action(8);
 else if(id==110)peerCopy(win,localIP);
 else if(id==111)peerShow();
 else if(id==112)ShellExecuteW(win,L"open",L"https://login.tailscale.com/admin/machines",NULL,NULL,SW_SHOWNORMAL);
 
 else if(id==113||id==118||id==119||id==120)driver50(id);
 else if(id>=121&&id<=123)action(id-120);
 else if(id==124)action(10);
 else if(id==125)action(11);
 else if(id==126&&idle())DialogBoxW(GetModuleHandleW(NULL),MAKEINTRESOURCEW(700),win,portDlg50);
 else if(id==127){
  wchar_t path[MAX_PATH+80];swprintf(path,MAX_PATH+80,L"%ls\\README.txt",base);
  if((INT_PTR)ShellExecuteW(win,L"open",path,NULL,base,SW_SHOWNORMAL)<=32)MessageBoxW(win,L"Не удалось открыть README.txt.",APP,MB_ICONWARNING);
 }
 else if(id==117)action(16);
 else if(id>=114&&id<=116)capture50(id);
 else if(id==109)action(13);
 else if((id>=1&&id<=12)||(id>=500&&id<=530))zCommand50(id);
 else if(id==107){close507(&sideWarp);close507(&sideTail);zStop();stopBridge();if(registering)stopAfter=1;if(activeUI)action(5);if(testing)cancel=1;}
 else if(id==108)SendMessageW(win,WM_CLOSE,0,0);

 else if(id>=1000&&id<1000+count&&!testing&&!fetching){if(activeUI)action(5);SendMessageW(profiles,LB_SETCURSEL,id-1000,0);action(4);}
 if(IsWindow(win))notifyTray(0);
}
static HMENU parent505(HMENU menu,UINT cmd){
 for(int i=0;i<GetMenuItemCount(menu);i++){
  if(GetMenuItemID(menu,i)==cmd)return menu;
  HMENU child=GetSubMenu(menu,i);
  if(child){HMENU match=parent505(child,cmd);if(match)return match;}
 }
 return NULL;
}
static void click505(int id){
 if(id==26){trayCommand505(158,0);return;}
 if(id<1)return;
 if(id==23||id==24){parallelCommand507(id+128);return;}
 if(id==25){
  HMENU m=parallelMenu507();POINT pt={rects[id].left,rects[id].bottom};ClientToScreen(win,&pt);
  int n=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,pt.x,pt.y,0,win,NULL);DestroyMenu(m);trayCommand505(n,0);return;
 }
 if(id>=18&&id<=20){switch505(id-18);return;}
 if(id==21||id==22){trayCommand505(id==21?126:127,0);enable();return;}
 if(id!=7&&id!=8&&id!=16&&id!=17){action(id);return;}
 int warp=0;HMENU root=trayBuild50(&warp),m=NULL;
 if(id==17){
  m=CreatePopupMenu();
  item50(m,121,L"Вставить ссылку или подписку",usable(1));
  item50(m,122,L"Выбрать файл…",usable(2));
 }else m=parent505(root,id==7?129:id==8?105:117);
 POINT p={rects[id].left,rects[id].bottom};ClientToScreen(win,&p);
 int n=m?TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,win,NULL):0;
 if(id==17)DestroyMenu(m);
 DestroyMenu(root);trayCommand505(n,warp);enable();
}







