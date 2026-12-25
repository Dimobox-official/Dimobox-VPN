static INT_PTR CALLBACK routeDlg(HWND h,UINT msg,WPARAM wp,LPARAM lp){
 if(msg==WM_INITDIALOG){
  SendDlgItemMessageA(h,201,EM_LIMITTEXT,18,0);SetDlgItemTextA(h,201,tapText);
  CheckRadioButton(h,202,204,202+tapMode);return TRUE;
 }
 if(msg==WM_CLOSE){EndDialog(h,0);return TRUE;}
 if(msg!=WM_COMMAND)return FALSE;
 if(LOWORD(wp)==IDCANCEL){EndDialog(h,0);return TRUE;}
 if(LOWORD(wp)!=IDOK)return FALSE;
 if(IsDlgButtonChecked(h,204)==BST_CHECKED)tapMode=2;
 else if(IsDlgButtonChecked(h,203)==BST_CHECKED){
  char dest[32];DWORD ip,m;GetDlgItemTextA(h,201,dest,sizeof dest);
  if(!subnet45(dest,&ip,&m)){MessageBoxW(h,L"Введите адрес сети IPv4 с длиной префикса от 8 до 32. Для одного адреса используйте /32.",L"Dimobox",MB_ICONWARNING);return TRUE;}
  strcpy(tapText,dest);tapMode=1;
 }else tapMode=0;
 EndDialog(h,1);return TRUE;
}
static int start45(Profile*p,int port){
 if(!tapMode)return external(p)?boxstart(p,port,0):launch(p,port);
 if(p->proto==TS){say(L"Для Tailscale выберите локальный прокси.");return 0;}
 memset(&tapRoute,0,sizeof tapRoute);
 if(tapMode==1&&!subnet45(tapText,&tapRoute.dwForwardDest,&tapRoute.dwForwardMask))return 0;
 struct addrinfo hints={0},*res=NULL;hints.ai_family=AF_INET;
 if(getaddrinfo(p->host,NULL,&hints,&res)||!res){say(L"Для TAP нужен доступный IPv4 сервера.");return 0;}
 struct in_addr ip=((struct sockaddr_in*)res->ai_addr)->sin_addr;freeaddrinfo(res);
 vpnHost=ip.s_addr;if(tapMode==1&&(ip.s_addr&tapRoute.dwForwardMask)==tapRoute.dwForwardDest){
  say(L"Адрес сервера входит в выбранную сеть. Измените маршрут.");return 0;}
 Profile pinned=*p;strcpy(pinned.host,inet_ntoa(ip));
 if(p->ws&&!*p->wsHost)strcpy(pinned.wsHost,p->sni);
 int ok=boxstart(&pinned,port,2);SecureZeroMemory(&pinned,sizeof pinned);
 if(ok){tapPending=1;tapStart=GetTickCount();say(L"Ожидание адреса TAP от DHCP…");}
 else say(L"Ошибка TAP. Проверьте адаптер Dimobox и права доступа.");
 return ok;
}
static void pollTap(void){
 if(!tapPending||!activeUI||!box)return;
 DWORD rc=routeInstall();
 if(rc==ERROR_RETRY&&GetTickCount()-tapStart<45000)return;
 tapPending=0;wchar_t note45[160];
 if(rc){boxstop();tailActive=activeUI=0;swprintf(note45,160,L"Ошибка маршрута %lu. Проверьте TAP, DHCP и права администратора.",rc);}
 else if(tsRoute)wcscpy(note45,tsOnline?L"Tailscale в сети. TAP и SOCKS5 включены.":L"Маршрут установлен. Ожидание входа в Tailscale…");
 else if(tapMode==2)wcscpy(note45,L"Включён системный IPv4. IPv6 и локальная сеть остаются вне туннеля.");
 else swprintf(note45,160,L"Маршрут TAP для %hs установлен. Проверьте целевой адрес.",tapText);
 say(note45);
}



