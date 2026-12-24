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
static void trayMenu(void){
 scan();HMENU m=CreatePopupMenu(),list=CreatePopupMenu();
 int choice=(int)SendMessageW(profiles,LB_GETCURSEL,0,0);
 AppendMenuW(m,MF_STRING,100,L"Открыть Dimobox");SetMenuDefaultItem(m,100,FALSE);
 AppendMenuW(m,MF_SEPARATOR,0,NULL);
 AppendMenuW(m,MF_STRING|(!activeUI&&(!idle()||!count||leader)?MF_GRAYED:0),101,activeUI?L"Выключить SOCKS5":L"Включить SOCKS5");
 for(int i=0;i<count;i++){
  wchar_t name[350];swprintf(name,350,L"%hs:%d  /  %ls",arr[i].host,arr[i].port,labeltype(&arr[i]));
  AppendMenuW(list,MF_STRING|(choice==i?MF_CHECKED:0),1000+i,name);
 }
 AppendMenuW(m,MF_POPUP|(!count||testing||fetching||leader?MF_GRAYED:0),(UINT_PTR)list,L"Переключить профиль");
 int warp=!tailActive&&activeUI&&choice>=0&&arr[choice].proto==WG;
 AppendMenuW(m,MF_STRING|(testing||fetching||leader?MF_GRAYED:0),102,warp?L"Отключить WireGuard":L"Подключить WARP");
 AppendMenuW(m,MF_STRING|(idle()&&count&&!leader?0:MF_GRAYED),103,L"Проверить все профили");
 AppendMenuW(m,MF_SEPARATOR,0,NULL);

 AppendMenuW(m,MF_STRING|(testing?MF_GRAYED:0),104,tg?L"Остановить TG WS":L"Запустить TG WS");
 peerPoll();
 HMENU ts=CreatePopupMenu();
 wchar_t ipTitle[125];swprintf(ipTitle,125,L"Скопировать мой IP    %ls",localIP);
 AppendMenuW(ts,MF_STRING|(localIP[0]?0:MF_GRAYED),110,ipTitle);
 AppendMenuW(ts,MF_STRING,111,L"Устройства сети…");
 AppendMenuW(ts,MF_STRING,112,L"Открыть консоль Tailscale в браузере");
 AppendMenuW(ts,MF_SEPARATOR,0,NULL);
 AppendMenuW(ts,MF_STRING|(tailActive||idle()?0:MF_GRAYED),105,tailActive?L"Остановить Tailscale":L"Подключить Tailscale");
 AppendMenuW(m,MF_POPUP,(UINT_PTR)ts,tsOnline?L"Tailscale   •   в сети":tailActive?L"Tailscale   •   вход…":L"Tailscale");
 AppendMenuW(m,MF_STRING,109,L"Открыть OpenRad");
 AppendMenuW(m,MF_STRING,106,zRunning?L"Zapret XP   •   вкл…":L"Zapret XP…");
 AppendMenuW(m,MF_STRING,107,L"Остановить подключения в этом окне");
 AppendMenuW(m,MF_SEPARATOR,0,NULL);AppendMenuW(m,MF_STRING,108,L"Выйти из Dimobox");
 POINT p;GetCursorPos(&p);SetForegroundWindow(win);
 int id=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,win,NULL);DestroyMenu(m);PostMessageW(win,WM_NULL,0,0);
 if(!id)return;
 if(id==100)reveal();
 else if(id==101)action(activeUI?5:4);
 else if(id==102){if(activeUI)action(5);if(!warp){stopAfter=0;action(9);}}
 else if(id==103)action(6);
 else if(id==104)action(7);
 else if(id==105)action(8);
 else if(id==110)peerCopy(win,localIP);
 else if(id==111)peerShow();
 else if(id==112)ShellExecuteW(win,L"open",L"https://login.tailscale.com/admin/machines",NULL,NULL,SW_SHOWNORMAL);
 
 else if(id==109)action(13);
 else if(id==106)zMenu();
 else if(id==107){zStop();stopBridge();if(registering)stopAfter=1;if(activeUI)action(5);if(testing)cancel=1;}
 else if(id==108)SendMessageW(win,WM_CLOSE,0,0);

 else if(id>=1000&&id<1000+count&&!testing&&!fetching){if(activeUI)action(5);SendMessageW(profiles,LB_SETCURSEL,id-1000,0);action(4);}
 if(IsWindow(win))notifyTray(0);
}






