static int tgOffer;
static int tgOfficial50(int port){
 wchar_t uri[100],cmd[1024]={0};DWORD bytes=sizeof(cmd)-sizeof(wchar_t),type;HKEY key;
 swprintf(uri,100,L"tg://socks?server=127.0.0.1&port=%d",port);
 if(!RegOpenKeyExW(HKEY_CLASSES_ROOT,L"tg\\shell\\open\\command",0,KEY_QUERY_VALUE,&key)){
  LONG rc=RegQueryValueExW(key,NULL,NULL,&type,(BYTE*)cmd,&bytes);RegCloseKey(key);
  if(!rc&&(type==REG_SZ||type==REG_EXPAND_SZ)){
   CharLowerBuffW(cmd,lstrlenW(cmd));
   if(wcsstr(cmd,L"\\telegram.exe")&&(INT_PTR)ShellExecuteW(win,L"open",uri,NULL,NULL,SW_SHOWNORMAL)>32)return 1;
  }
 }
 const wchar_t*paths[]={L"%APPDATA%\\Telegram Desktop\\Telegram.exe",L"%LOCALAPPDATA%\\Telegram Desktop\\Telegram.exe",L"%ProgramFiles%\\Telegram Desktop\\Telegram.exe",L"%ProgramW6432%\\Telegram Desktop\\Telegram.exe",NULL};
 for(int i=0;paths[i];i++){
  DWORD n=ExpandEnvironmentStringsW(paths[i],cmd,1024);if(!n||n>1024||cmd[0]=='%'||GetFileAttributesW(cmd)==INVALID_FILE_ATTRIBUTES)continue;
  wchar_t arg[140];swprintf(arg,140,L"-startintray -- \"%ls\"",uri);
  if((INT_PTR)ShellExecuteW(win,L"open",cmd,arg,NULL,SW_SHOWNORMAL)>32)return 1;
 }
 return 0;
}
static void tgPrompt50(int port){
 if(port!=1443&&port!=1444)return;
 if(tgOfficial50(port))return;
 wchar_t path[MAX_PATH+32];swprintf(path,MAX_PATH+32,L"%ls\\DimoGram.exe",base);
 if((INT_PTR)ShellExecuteW(win,L"open",path,port==1443?L"--socks=1443":L"--socks=1444",base,SW_SHOWNORMAL)<=32)
  MessageBoxW(win,L"Не удалось открыть Telegram или DimoGram. Укажите адрес SOCKS5 из строки состояния.",APP,MB_ICONWARNING);
}
