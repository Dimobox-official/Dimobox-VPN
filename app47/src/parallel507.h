static int parallelWarp;
static const wchar_t*app507(int n){return n?L"Incy":L"Happ";}
static int valid507(const wchar_t*file){
 int n=lstrlenW(file);
 if(n<7||n>=MAX_PATH||file[1]!=L':'||file[2]!=L'\\'||wcschr(file,L'"')||wcschr(file+2,L':')||lstrcmpiW(file+n-4,L".exe"))return 0;
 DWORD a=GetFileAttributesW(file);return a!=INVALID_FILE_ATTRIBUTES&&!(a&FILE_ATTRIBUTE_DIRECTORY);
}
static const wchar_t*extKey507=L"Software\\Dimobox\\Clients";
static int find507(int n,wchar_t*file){
 HKEY key;DWORD size=MAX_PATH*sizeof(wchar_t),type=0;
 file[0]=0;
 if(!RegOpenKeyExW(HKEY_CURRENT_USER,extKey507,0,KEY_QUERY_VALUE,&key)){
  LONG err=RegQueryValueExW(key,app507(n),0,&type,(BYTE*)file,&size);RegCloseKey(key);file[MAX_PATH-1]=0;
  if(!err&&type==REG_SZ&&valid507(file))return 1;
 }
 const wchar_t*root[]={L"%ProgramW6432%",L"%ProgramFiles%",L"%ProgramFiles(x86)%",L"%LOCALAPPDATA%\\Programs",L"%LOCALAPPDATA%"};
 for(int j=0;j<5;j++)for(int k=0;k<2;k++){
  wchar_t mask[180];swprintf(mask,180,L"%ls\\%ls%ls\\%ls.exe",root[j],k?(n?L"ITDEV\\":L"FlyFrogLLC\\"):L"",app507(n),app507(n));
  DWORD len=ExpandEnvironmentStringsW(mask,file,MAX_PATH);
  if(len&&len<=MAX_PATH&&valid507(file))return 1;
 }
 file[0]=0;return 0;
}
static void launch507(int n,int choose){
 wchar_t file[MAX_PATH]={0},dir[MAX_PATH],caption[120],text[650];
 int manual=choose||!find507(n,file);
 if(manual){
  OPENFILENAMEW of={0};of.lStructSize=sizeof of;of.hwndOwner=win;of.lpstrFile=file;of.nMaxFile=MAX_PATH;
  swprintf(caption,120,L"Выберите установленный клиент %ls",app507(n));of.lpstrTitle=caption;
  of.lpstrFilter=L"Приложения (*.exe)\0*.exe\0\0";of.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
  if(!GetOpenFileNameW(&of))return;
 }
 if(!valid507(file)){say(L"Нужен локальный EXE-файл.");return;}
 if(choose){
  HKEY key;int ok=0;
  if(!RegCreateKeyExW(HKEY_CURRENT_USER,extKey507,0,NULL,0,KEY_SET_VALUE,NULL,&key,NULL)){
   ok=!RegSetValueExW(key,app507(n),0,REG_SZ,(BYTE*)file,(lstrlenW(file)+1)*sizeof(wchar_t));RegCloseKey(key);
  }
  say(ok?L"Путь к приложению сохранён.":L"Не удалось сохранить путь.");return;
 }
 if(activeUI&&tapMode){say(L"Остановите туннель Dimobox перед запуском другого VPN.");return;}
 swprintf(text,650,L"Открыть %ls?\n\n%ls\n\nПодключение выбирается в самом приложении. Локальные порты останутся активными. Ключи и подписки не передаются.%ls",app507(n),file,manual?L" Путь будет сохранён.":L"");
 if(MessageBoxW(win,text,APP,MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES)return;
 lstrcpyW(dir,file);*wcsrchr(dir,L'\\')=0;
 if((INT_PTR)ShellExecuteW(win,L"open",file,NULL,dir,SW_SHOWNORMAL)<=32){say(L"Не удалось запустить приложение. Проверьте путь и версию Windows.");return;}
 if(manual){
  HKEY key;if(!RegCreateKeyExW(HKEY_CURRENT_USER,extKey507,0,NULL,0,KEY_SET_VALUE,NULL,&key,NULL)){
   RegSetValueExW(key,app507(n),0,REG_SZ,(BYTE*)file,(lstrlenW(file)+1)*sizeof(wchar_t));RegCloseKey(key);
  }
 }

 say(L"Внешний клиент открыт. Выберите подключение в его окне.");
}
static HMENU parallelMenu507(void){
 HMENU m=CreatePopupMenu();
 item50(m,151,L"Открыть Happ…",1);item50(m,152,L"Открыть Incy…",1);
 AppendMenuW(m,MF_SEPARATOR,0,NULL);
 item50(m,153,sideWarp.process?L"Остановить WARP   ·   10810":L"Запустить WARP   ·   10810",!registering&&!fetching&&!testing);
 item50(m,154,sideTail.process?L"Остановить Tailscale   ·   10811":L"Запустить Tailscale   ·   10811",!tailActive&&!testing);
 item50(m,104,tg?L"Остановить TG WS Proxy":L"Запустить TG WS Proxy",usable(7));
 item50(m,109,L"Открыть Radmin VPN / OpenRad…",1);
 AppendMenuW(m,MF_SEPARATOR,0,NULL);
 item50(m,155,L"Выбрать файл Happ…",1);item50(m,156,L"Выбрать файл Incy…",1);
 item50(m,157,L"Как работают порты?",1);return m;
}
static void parallelCommand507(int id){
 if(id==151||id==152||id==155||id==156){launch507(id==152||id==156,id>=155);return;}
 if(id==153){
  if(sideWarp.process){close507(&sideWarp);say(L"WARP на порту 10810 остановлен.");return;}
  if(registering||fetching||testing)return;
  if(tcpLocal(10810,80)){say(L"Порт 10810 занят.");return;}
  stopAfter=0;parallelWarp=1;setupWarp();if(!registering)parallelWarp=0;
 }else if(id==154){
  if(sideTail.process){close507(&sideTail);say(L"Tailscale на порту 10811 остановлен.");}
  else tailMode507(1);
 }else if(id==157)MessageBoxW(win,L"Happ и Incy запускаются отдельно. Используйте один системный туннель.\n\nВ меню «Локальные порты» WARP и Tailscale работают параллельно как прокси SOCKS5 и HTTP на 127.0.0.1. Укажите в приложении порт 10810 для WARP или 10811 для своей сети Tailscale. Порты сами не меняют маршрут браузера.\n\nДля OpenRad нужен отдельный свободный TAP. Остановка Dimobox не завершает внешние программы.",APP,MB_OK);
}
static void poll507(void){
 if(sideWarp.process&&WaitForSingleObject(sideWarp.process,0)==WAIT_OBJECT_0){close507(&sideWarp);say(L"WARP завершился. Проверьте порт 10810 и конфигурацию.");}
 if(sideTail.process&&WaitForSingleObject(sideTail.process,0)==WAIT_OBJECT_0){close507(&sideTail);say(L"Tailscale завершился. Проверьте порт 10811 и ключ.");}
}
