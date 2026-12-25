// Manual mode never forces a driver or bypasses the system's ranking.
static HDEVINFO devices50=INVALID_HANDLE_VALUE;
static SP_DEVINFO_DATA chosen50;
static wchar_t instance50[512],reasons50[512][160];
static int best50=-1;
static bool selected50(const Package&c){
 if(!currentMatch(c))return false;
 HDEVINFO h=SetupDiGetClassDevsW(NULL,NULL,NULL,DIGCF_ALLCLASSES|DIGCF_PRESENT);
 if(h==INVALID_HANDLE_VALUE)return false;
 SP_DEVINFO_DATA d={};d.cbSize=sizeof d;unsigned n=0;bool ok=true;
 for(DWORD i=0;SetupDiEnumDeviceInfo(h,i,&d);i++){
  DWORD type;wchar_t ids[4098]={},key[512]={};
  if(!SetupDiGetDeviceRegistryPropertyW(h,&d,SPDRP_HARDWAREID,&type,(BYTE*)ids,8192,NULL)){
   if(GetLastError()!=ERROR_INVALID_DATA)ok=false;
   continue;
  }
  if(type==REG_MULTI_SZ&&exactID(ids,c.id)){
   n++;
   if(!SetupDiGetDeviceInstanceIdW(h,&d,key,512,NULL)||_wcsicmp(key,instance50))ok=false;
  }
 }
 if(GetLastError()!=ERROR_NO_MORE_ITEMS)ok=false;
 SetupDiDestroyDeviceInfoList(h);return ok&&n==1;
}
static void review50(const wchar_t*path){
 if(found>=512){errors++;return;}
 unsigned i=found;Package &c=candidates[i];ZeroMemory(&c,sizeof c);
 GUID g;wchar_t cls[256]={};const wchar_t*reason=NULL;
 if(!SetupDiGetINFClassW(path,&g,cls,256,NULL))reason=L"Не удалось определить класс INF";
 else if(firmware(cls)||firmware(path))reason=L"Прошивки исключены";
 else if(!IsEqualGUID(g,chosen50.ClassGuid))reason=IsEqualGUID(chosen50.ClassGuid,GUID_NULL)?L"Класс устройства неизвестен":L"Несовместим — другой класс устройства";
 else if(!trusted(path))reason=L"Подпись Microsoft не подтверждена";
 else{
  unsigned before=errors;
  inspect(devices50,chosen50,path,cls);
  if(found==i)reason=errors!=before?L"Ошибка проверки SetupAPI":L"Нет подтверждённого совпадения ID и платформы";
  else if(c.conflict)reason=L"Несколько вариантов в одном INF";
  else if(!selected50(c))reason=L"Версия неизвестна или не новее, устройство изменилось или ID не уникален";
 }
 if(found==i){found++;lstrcpynW(c.path,path,MAX_PATH);}
 c.conflict=reason!=NULL;
 lstrcpynW(reasons50[i],reason?reason:L"",160);
 if(!reason&&(best50<0||c.version>candidates[best50].version))best50=i;
}
static void reset50(HWND h){
 SendDlgItemMessageW(h,604,LB_RESETCONTENT,0,0);
 EnableWindow(GetDlgItem(h,605),FALSE);SetDlgItemTextW(h,606,L"");
 found=errors=files=0;best50=-1;
}
static int selection50(HWND h){
 LRESULT pos=SendDlgItemMessageW(h,604,LB_GETCURSEL,0,0);
 if(pos<0)return -1;
 LRESULT i=SendDlgItemMessageW(h,604,LB_GETITEMDATA,pos,0);
 return i>=0&&i<found?(int)i:-1;
}
static void explain50(HWND h){
 int i=selection50(h);if(i<0)return;
 Package &c=candidates[i];const wchar_t*r=riskClass(c.cls);
 wchar_t s[2000];
 swprintf(s,2000,L"%ls\r\n%ls\r\n%ls\r\n%ls",c.path,c.id,c.conflict?reasons50[i]:i==best50?L"Рекомендован по версии среди проверенных пакетов для этого ID.":L"Подходящий пакет с подтверждённой подписью.",c.conflict?L"Установка заблокирована.":r?r:L"Возможно временное отключение устройства.");
 SetDlgItemTextW(h,606,s);EnableWindow(GetDlgItem(h,605),!readonly50&&!c.conflict);
}
static void search50(HWND h){
 reset50(h);int index=SendDlgItemMessageW(h,601,CB_GETCURSEL,0,0);
 if(index<0)return;
 DWORD j=SendDlgItemMessageW(h,601,CB_GETITEMDATA,index,0);
 chosen50.cbSize=sizeof chosen50;
 if(!SetupDiEnumDeviceInfo(devices50,j,&chosen50)||!SetupDiGetDeviceInstanceIdW(devices50,&chosen50,instance50,512,NULL)){SetDlgItemTextW(h,606,L"Не удалось определить устройство.");return;}
 wchar_t dir[MAX_PATH]={};GetDlgItemTextW(h,602,dir,MAX_PATH);
 SetDlgItemTextW(h,606,L"Идёт проверка INF…");UpdateWindow(h);
 int err=localDrivers(dir,true);
 if(!found){SetDlgItemTextW(h,606,err?L"Выберите доступную локальную папку с INF.":L"В папке нет INF.");return;}
 for(int pass=0;pass<3;pass++)for(int i=0;i<(int)found;i++){
  Package &c=candidates[i];if(pass!=(i==best50?0:c.conflict?2:1))continue;
  wchar_t text[800];const wchar_t *file=wcsrchr(c.path,92);
  if(c.conflict)swprintf(text,800,L"×  %ls   ·   %ls",reasons50[i],file?file+1:c.path);
  else swprintf(text,800,L"%ls%ls   %lu.%lu.%lu.%lu   %ls",i==best50?L"★ РЕКОМЕНДОВАН   ":L"",riskClass(c.cls)?L"⚠ Риск":L"Подходит",(DWORD)(c.version>>48),(DWORD)(c.version>>32)&65535,(DWORD)(c.version>>16)&65535,(DWORD)c.version&65535,c.desc);
  LRESULT row=SendDlgItemMessageW(h,604,LB_ADDSTRING,0,(LPARAM)text);
  if(row>=0)SendDlgItemMessageW(h,604,LB_SETITEMDATA,row,i);
 }
 SendDlgItemMessageW(h,604,LB_SETCURSEL,0,0);explain50(h);
 if(errors)MessageBoxW(h,L"Часть файлов не удалось проверить. Список может быть неполным. Максимум 512 INF.",L"Драйверы",MB_ICONWARNING);
}
static void install50(HWND h){
 int i=selection50(h);if(i<0)return;
 Package c=candidates[i];
 if(readonly50||c.conflict||pending()||!selected50(c)){SetDlgItemTextW(h,606,L"Проверка не пройдена. Обновите список или завершите обновления Windows.");return;}
 if(MessageBoxW(h,L"Установить выбранный пакет? Сохраните работу перед продолжением.",c.desc,MB_YESNO|MB_DEFBUTTON2|MB_ICONWARNING)!=IDYES)return;
 Recovery recovery;allowSession=false;
 if(permission(c.path,c.cls,c.id,true,false,recovery.begin())!=IDYES)return;
 search50(h);
 bool same=false;
 for(unsigned k=0;k<found;k++){
  Package&v=candidates[k];
  if(!v.conflict&&v.version==c.version&&!_wcsicmp(c.path,v.path)&&!_wcsicmp(c.id,v.id)&&!_wcsicmp(c.desc,v.desc))same=true;
 }
 if(!same||pending()||!selected50(c)){reset50(h);SetDlgItemTextW(h,606,L"Данные изменились. Установка отменена.");return;}
 BOOL restart=FALSE;
 BOOL ok=UpdateDriverForPlugAndPlayDevicesW(h,c.id,c.path,0,&restart);
 DWORD err=GetLastError();reset50(h);
 wchar_t s[256];swprintf(s,256,L"Windows не установила пакет. Код %lu.",err);
 SetDlgItemTextW(h,606,ok?(restart?L"Готово. Перезагрузите компьютер.":L"Драйвер обновлён."):s);
}
static INT_PTR CALLBACK manualProc50(HWND h,UINT msg,WPARAM wp,LPARAM lp){
 if(msg==WM_INITDIALOG){
  if(readonly50)SetWindowTextW(h,L"Dimobox   /   Только просмотр. Для установки нужны права администратора и родная архитектура.");
  devices50=SetupDiGetClassDevsW(NULL,NULL,NULL,DIGCF_PRESENT|DIGCF_ALLCLASSES);
  if(devices50==INVALID_HANDLE_VALUE){EndDialog(h,2);return TRUE;}
  SP_DEVINFO_DATA d={};d.cbSize=sizeof d;
  for(DWORD i=0;SetupDiEnumDeviceInfo(devices50,i,&d);i++){
   wchar_t name[512]={},ids[4098]={},label[1080];DWORD t;
   if(!SetupDiGetDeviceRegistryPropertyW(devices50,&d,SPDRP_HARDWAREID,&t,(BYTE*)ids,8192,NULL)||t!=REG_MULTI_SZ)continue;
   if(!SetupDiGetDeviceRegistryPropertyW(devices50,&d,SPDRP_FRIENDLYNAME,&t,(BYTE*)name,1022,NULL))SetupDiGetDeviceRegistryPropertyW(devices50,&d,SPDRP_DEVICEDESC,&t,(BYTE*)name,1022,NULL);
   swprintf(label,1080,L"%ls  ·  %.500ls",name,ids);
   LRESULT n=SendDlgItemMessageW(h,601,CB_ADDSTRING,0,(LPARAM)label);
   if(n>=0)SendDlgItemMessageW(h,601,CB_SETITEMDATA,n,i);
  }
  SendDlgItemMessageW(h,601,CB_SETCURSEL,0,0);SendDlgItemMessageW(h,602,EM_LIMITTEXT,MAX_PATH-1,0);
  SendDlgItemMessageW(h,604,LB_SETHORIZONTALEXTENT,1400,0);
  reset50(h);return TRUE;
 }
 if(msg==WM_DESTROY&&devices50!=INVALID_HANDLE_VALUE){SetupDiDestroyDeviceInfoList(devices50);devices50=INVALID_HANDLE_VALUE;}
 if(msg!=WM_COMMAND)return FALSE;
 switch(LOWORD(wp)){
 case 601:if(HIWORD(wp)==CBN_SELCHANGE)reset50(h);break;
 case 602:if(HIWORD(wp)==EN_CHANGE)reset50(h);break;
 case 603:search50(h);break;
 case 604:if(HIWORD(wp)==LBN_SELCHANGE)explain50(h);break;
 case 605:install50(h);break;
 case 607:{
  BROWSEINFOW b={};b.hwndOwner=h;b.ulFlags=BIF_RETURNONLYFSDIRS;b.lpszTitle=L"Папка с распакованными драйверами";
  auto p=SHBrowseForFolderW(&b);wchar_t dir[MAX_PATH];
  if(p){if(SHGetPathFromIDListW(p,dir))SetDlgItemTextW(h,602,dir);CoTaskMemFree(p);}break;}
 case IDCANCEL:EndDialog(h,0);break;
 default:return FALSE;
 }
 return TRUE;
}
