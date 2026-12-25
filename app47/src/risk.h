#include <srrestoreptapi.h>
#include <setupapi.h>

static bool allowSession=false;
static const wchar_t* riskClass(const wchar_t*cls){
 if(!cls||!*cls)return L"Класс устройства неизвестен.";
 if(!_wcsicmp(cls,L"Net")||!_wcsicmp(cls,L"NetService")||!_wcsicmp(cls,L"NetTrans"))
  return L"Возможны потеря сети и разрыв VPN.";
 if(!_wcsicmp(cls,L"Display"))return L"Возможны отключение экрана и сбой видеодрайвера.";
 if(!_wcsicmp(cls,L"USB")||!_wcsicmp(cls,L"Keyboard")||!_wcsicmp(cls,L"Mouse")||!_wcsicmp(cls,L"HIDClass"))
  return L"Могут перестать работать устройства ввода или USB.";
 if(!_wcsicmp(cls,L"System")||!_wcsicmp(cls,L"SCSIAdapter")||!_wcsicmp(cls,L"HDC")||
    !_wcsicmp(cls,L"DiskDrive")||!_wcsicmp(cls,L"Volume")||!_wcsicmp(cls,L"Storage"))
  return L"Системный драйвер. Возможны синий экран и невозможность загрузить Windows.";
 if(!_wcsicmp(cls,L"Printer")||!_wcsicmp(cls,L"Monitor")||!_wcsicmp(cls,L"Image"))return NULL;
 return L"Влияние этого драйвера на стабильность Windows неизвестно.";
}
static INT_PTR CALLBACK riskProc(HWND h,UINT msg,WPARAM wp,LPARAM lp){
 if(msg==WM_INITDIALOG){
  SetDlgItemTextW(h,401,(const wchar_t*)lp);
  CheckDlgButton(h,402,BST_UNCHECKED);SetFocus(GetDlgItem(h,IDNO));return FALSE;
 }
 if(msg==WM_CLOSE){EndDialog(h,IDCANCEL);return TRUE;}
 if(msg!=WM_COMMAND)return FALSE;
 switch(LOWORD(wp)){
 case IDYES:
  if(IsDlgButtonChecked(h,402)==BST_CHECKED)allowSession=true;
  EndDialog(h,IDYES);return TRUE;
 case IDNO:case IDCANCEL:EndDialog(h,LOWORD(wp));return TRUE;
 }
 return FALSE;
}
static bool needsPrompt(const wchar_t*cls,bool local,bool optional,bool restore){
 return !allowSession&&(local||optional||!restore||riskClass(cls)!=NULL);
}
static int permission(const wchar_t*name,const wchar_t*cls,const wchar_t*id,bool local,bool optional,bool restore){
 if(!needsPrompt(cls,local,optional,restore))return IDYES;
 wchar_t msg[2400];const wchar_t*reason=riskClass(cls);
 _snwprintf(msg,2399,L"%.420ls\r\n%.100ls    %.360ls\r\n\r\n%ls\r\n%ls\r\n%ls\r\n\r\nДаже подписанный драйвер может вызвать сбой Windows. Сохраните работу перед установкой.",
 name,cls,id,reason?reason:L"Обновление может временно отключить устройство.",
 local?L"Локальный пакет. Совпадение оборудования и подпись проверены.":optional?L"Необязательное обновление Windows Update.":L"Источник — Windows Update.",
 restore?L"Windows подтвердила точку восстановления. Она может быть создана ранее.":L"Внимание! Windows не подтвердила точку восстановления.");
 msg[2399]=0;
 INT_PTR r=DialogBoxParamW(GetModuleHandleW(NULL),MAKEINTRESOURCEW(400),NULL,riskProc,(LPARAM)msg);
 return r==IDYES?IDYES:r==IDNO?IDNO:IDCANCEL;
}
struct Recovery {
 HMODULE dll=nullptr;
 decltype(&SRSetRestorePointW) set=nullptr;
 RESTOREPOINTINFOW info={};
 bool tried=false,ready=false;
 bool begin(){
  if(tried)return ready;
  tried=true;wchar_t file[MAX_PATH];UINT n=GetSystemDirectoryW(file,MAX_PATH);
  if(n&&n<MAX_PATH-16){
   lstrcatW(file,L"\\srclient.dll");dll=LoadLibraryW(file);
   if(dll)set=(decltype(set))GetProcAddress(dll,"SRSetRestorePointW");
  }
  info.dwEventType=BEGIN_SYSTEM_CHANGE;info.dwRestorePtType=DEVICE_DRIVER_INSTALL;
  lstrcpyW(info.szDescription,L"Dimobox — перед обновлением драйверов");
  STATEMGRSTATUS st={};
  ready=set&&set(&info,&st)&&st.nStatus==ERROR_SUCCESS&&st.llSequenceNumber>0;
  if(ready){info.llSequenceNumber=st.llSequenceNumber;line(L"Windows подтвердила точку восстановления № %I64d.",st.llSequenceNumber);}
  else line(L"Точка восстановления не подтверждена.");
  return ready;
 }
 ~Recovery(){
  if(ready){STATEMGRSTATUS st={};info.dwEventType=END_SYSTEM_CHANGE;
   if(!set(&info,&st)||st.nStatus!=ERROR_SUCCESS)line(L"Windows не подтвердила завершение точки восстановления.");}
  if(dll)FreeLibrary(dll);
 }
};
static bool pending(){
 const wchar_t*paths[]={L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Component Based Servicing\\RebootPending",
 L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\WindowsUpdate\\Auto Update\\RebootRequired"};
 SYSTEM_INFO si;auto native=(decltype(&GetSystemInfo))GetProcAddress(GetModuleHandleW(L"kernel32.dll"),"GetNativeSystemInfo");(native?native:GetSystemInfo)(&si);
 for(auto path:paths){
  HKEY key;LONG e=RegOpenKeyExW(HKEY_LOCAL_MACHINE,path,0,KEY_QUERY_VALUE|(si.wProcessorArchitecture==9?KEY_WOW64_64KEY:0),&key);
  if(e==ERROR_SUCCESS){RegCloseKey(key);return true;}
  if(e!=ERROR_FILE_NOT_FOUND&&e!=ERROR_PATH_NOT_FOUND){line(L"Нельзя проверить необходимость перезагрузки. Код %ld",e);return true;}
 }
 return false;
}
static bool riskTests(){
 allowSession=false;
 HWND dlg=CreateDialogParamW(GetModuleHandleW(NULL),MAKEINTRESOURCEW(400),NULL,riskProc,(LPARAM)L"Тест");
 if(!dlg)return false;
 bool defaults=GetDlgItem(dlg,402)&&IsDlgButtonChecked(dlg,402)==BST_UNCHECKED&&
  GetDlgItem(dlg,IDYES)&&GetDlgItem(dlg,IDCANCEL)&&GetDlgItem(dlg,IDNO);
 CheckDlgButton(dlg,402,BST_CHECKED);
 defaults=defaults&&IsDlgButtonChecked(dlg,402)==BST_CHECKED;
 DestroyWindow(dlg);
 bool ok=needsPrompt(L"SCSIAdapter",false,false,true)&&needsPrompt(L"Net",false,false,true)&&
 needsPrompt(L"Display",false,false,true)&&needsPrompt(L"unknown",false,false,true)&&
 !needsPrompt(L"Printer",false,false,true)&&needsPrompt(L"Printer",true,false,true)&&
 needsPrompt(L"Printer",false,true,true)&&needsPrompt(L"Printer",false,false,false);
 allowSession=true;
 ok=ok&&!needsPrompt(L"System",true,true,false)&&!safe(L"Firmware",L"DEV",L"BIOS")&&
 !safe(L"Net",L"",L"Adapter")&&FindResourceW(NULL,MAKEINTRESOURCEW(400),RT_DIALOG);
 allowSession=false;return ok&&defaults;
}

