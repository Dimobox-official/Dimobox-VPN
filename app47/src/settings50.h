static void driver50(int id){
 wchar_t file[MAX_PATH+80];swprintf(file,MAX_PATH+80,L"%ls\\%ls",base,id==119?L"TAP-Setup.exe":L"DimoboxDrivers.exe");
 if(id==119&&legacy50()){
  const wchar_t*names[]={L"OemWin2k.inf",L"tap0901.cat",L"tap0901.sys"};
  const char*hash[]={"8892D224AE879CC35FFE216691FC6BA3266D88B6239838F7D38B3A4FF4AD74B6","AA83670A92681A19B6AED64CF0509C2B53B56C11352A88764FC25C7BF6F5C5F9","741B41F7467D312AF4CC733EA31F647FBCD06985CBB6A14117E8A87A6F7B06F5"};
  for(int i=0;i<3;i++){
   swprintf(file,MAX_PATH+80,L"%ls\\TAP-2000\\%ls",base,names[i]);
   if(!checked(file,hash[i])){say(L"Файл TAP отсутствует или контрольная сумма не совпала.");return;}
  }
  if(MessageBoxW(win,L"Контрольные суммы TAP-Windows x86 совпали. Совместимость с Windows 2000 не подтверждена. Драйвер рассчитан на NT 5.1. Возможны потеря сети и сбой загрузки. Установка автоматически не выполняется.\n\nОткрыть папку пакета для проверки?",L"TAP   /   Windows 2000",MB_YESNO|MB_DEFBUTTON2|MB_ICONWARNING)!=IDYES)return;
  *wcsrchr(file,92)=0;
 }
 if((INT_PTR)ShellExecuteW(win,L"open",file,id==118?L"--scan":id==120?L"--manual":NULL,base,SW_SHOWNORMAL)<=32)
 MessageBoxW(win,L"Не удалось запустить модуль. Проверьте комплект установки и версию Windows.",L"Драйверы",MB_ICONERROR);
}
static void driverOptions50(HMENU m){
  AppendMenuW(m,MF_STRING,120,L"Выбрать драйвер для устройства…");
  AppendMenuW(m,MF_STRING,118,L"Проверить обновления без установки");
  AppendMenuW(m,MF_STRING,113,L"Обновить все драйверы…");
  AppendMenuW(m,MF_STRING,119,legacy50()?L"Проверить пакет TAP x86…":L"Установить TAP для VPN…");
}
static void tools50(int id){
 HMENU m=CreatePopupMenu();
 if(id==14)driverOptions50(m);else options50(m);
 POINT p={rects[id].left,rects[id].bottom};ClientToScreen(win,&p);
 int n=TrackPopupMenu(m,TPM_RETURNCMD,p.x,p.y,0,win,NULL);DestroyMenu(m);
 if(n==120||n==113||n==118||n==119)driver50(n);else capture50(n);
}
static INT_PTR CALLBACK prefs50(HWND h,UINT msg,WPARAM wp,LPARAM lp){
 if(msg==WM_INITDIALOG){
  int flags=startFlags50(-1);
  for(int i=0;i<8;i++)CheckDlgButton(h,501+i,(flags>>i)&1);
  return TRUE;
 }
 if(msg==WM_COMMAND){
  int id=LOWORD(wp);
  if(id==IDCANCEL){EndDialog(h,0);return TRUE;}
  if(id==IDOK){
   int flags=0;for(int i=0;i<8;i++)if(IsDlgButtonChecked(h,501+i)==BST_CHECKED)flags|=1<<i;
   if(!startFlags50(flags)){MessageBoxW(h,L"Не удалось сохранить автозапуск. Проверьте права и длину пути.",APP,MB_ICONERROR);return TRUE;}
   EndDialog(h,1);return TRUE;
  }
 }
 return FALSE;
}
static int startup50(const char*args){
 int f=EQ(args,"--zap-start")?131:!strncmp(args,"--startup ",10)?startFlags50(-1):0;
 if(!f)return 0;
 int hide=!!(f&128);
 if((f&2)&&!zLaunch()){say(L"Не удалось запустить Zapret XP.");hide=0;}
 if((f&4)&&!startBridge()){say(L"Не удалось запустить Telegram WS.");hide=0;}
 if(f&8)extra(13);
 if(f&16)extra(10);
 if(f&32)driver50(118);
 if(f&64){hide=0;PostMessageW(win,WM_APP+50,0,0);}
 return hide;
}
