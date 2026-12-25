#include <setupapi.h>
#include <newdev.h>

static const wchar_t* systemName(DWORD a,DWORD b,DWORD build){
 if(a==5&&!b)return L"Windows 2000";
 if(a==5&&(b==1||b==2))return b==1?L"Windows XP":L"Windows XP Professional x64";
 if(a==6&&b<4){const wchar_t*names[]={L"Windows Vista",L"Windows 7",L"Windows 8",L"Windows 8.1"};return names[b];}
 if(a==10)return build>=22000?L"Windows 11":L"Windows 10";
 return L"Windows";
}
struct Package{
 wchar_t cls[256],path[MAX_PATH],id[512],desc[256];
 DWORDLONG version;
 FILETIME date;
 bool conflict;
};
static Package candidates[512];
static unsigned found,files,verified,errors;
static bool trusted(const wchar_t*path){
 SP_INF_SIGNER_INFO_W si={};si.cbSize=sizeof si;
 auto verify=(decltype(&SetupVerifyInfFileW))GetProcAddress(GetModuleHandleW(L"setupapi.dll"),"SetupVerifyInfFileW");
 return verify&&verify(path,NULL,&si)&&si.CatalogFile[0]&&
 (!_wcsicmp(si.DigitalSigner,L"Microsoft Windows Hardware Compatibility Publisher")||
 !_wcsicmp(si.DigitalSigner,L"Microsoft Windows")||
 !_wcsicmp(si.DigitalSigner,L"Microsoft Windows Hardware Publisher"));
}
static bool exactID(const wchar_t*ids,const wchar_t*id){
 if(!id||!*id)return false;
 for(auto p=ids;*p;p+=wcslen(p)+1)if(!_wcsicmp(id,p))return true;
 return false;
}
static bool manual50,readonly50;
static void review50(const wchar_t*path);
static void addPackage(const wchar_t*path,const wchar_t*id,SP_DRVINFO_DATA_W&drv,const wchar_t*cls){
 if(wcslen(id)>=512||!drv.DriverVersion)return;
 for(unsigned i=0;i<found;i++)if(!_wcsicmp(candidates[i].id,id)&&(!manual50||!_wcsicmp(candidates[i].path,path))){
  if(_wcsicmp(candidates[i].path,path))candidates[i].conflict=true;
  return;
 }
 if(found>=512){errors++;return;}
 Package&c=candidates[found++];lstrcpynW(c.cls,cls,256);lstrcpyW(c.path,path);lstrcpyW(c.id,id);
 lstrcpynW(c.desc,drv.Description,256);c.version=drv.DriverVersion;c.date=drv.DriverDate;
}
// SetupAPI may return the published oemNN.inf path for a staged package.
static bool sameInf(const wchar_t*a,const wchar_t*b){
 if(!_wcsicmp(a,b))return true;
 FILE*x=_wfopen(a,L"rb"),*y=_wfopen(b,L"rb");
 bool ok=x&&y;unsigned char l[8192],r[8192];
 while(ok){
  size_t n=fread(l,1,sizeof l,x),m=fread(r,1,sizeof r,y);
  ok=n==m&&!memcmp(l,r,n)&&!ferror(x)&&!ferror(y);
  if(n<sizeof l)break;
 }
 if(x)fclose(x);if(y)fclose(y);return ok;
}
static void inspect(HDEVINFO set,SP_DEVINFO_DATA&dev,const wchar_t*path,const wchar_t*cls){
 wchar_t ids[4098]={};DWORD type;
 if(!SetupDiGetDeviceRegistryPropertyW(set,&dev,SPDRP_HARDWAREID,&type,(BYTE*)ids,8192,NULL)||type!=REG_MULTI_SZ)return;
 SP_DEVINSTALL_PARAMS_W params={};params.cbSize=sizeof params;
 if(!SetupDiGetDeviceInstallParamsW(set,&dev,&params)){errors++;return;}
 params.Flags|=DI_ENUMSINGLEINF|DI_QUIETINSTALL;
 lstrcpyW(params.DriverPath,path);
 if(!SetupDiSetDeviceInstallParamsW(set,&dev,&params)||!SetupDiBuildDriverInfoList(set,&dev,SPDIT_COMPATDRIVER)){
  if(GetLastError()!=ERROR_NO_COMPAT_DRIVERS)errors++;return;
 }
 SP_DRVINFO_DATA_W drv={};drv.cbSize=sizeof drv;
 for(DWORD j=0;SetupDiEnumDriverInfoW(set,&dev,SPDIT_COMPATDRIVER,j,&drv);j++){
  DWORD n=0;
  SetupDiGetDriverInfoDetailW(set,&dev,&drv,NULL,0,&n);
  if(n<sizeof(SP_DRVINFO_DETAIL_DATA_W)||n>1048576)continue;
  auto detail=(SP_DRVINFO_DETAIL_DATA_W*)calloc(1,n+4);if(!detail){errors++;break;}
  detail->cbSize=sizeof *detail;
  if(SetupDiGetDriverInfoDetailW(set,&dev,&drv,detail,n,NULL)&&sameInf(path,detail->InfFileName)&&
     exactID(ids,detail->HardwareID)&&safe(cls,detail->HardwareID,drv.Description))
    addPackage(path,detail->HardwareID,drv,cls);
  free(detail);
 }
 SetupDiDestroyDriverInfoList(set,&dev,SPDIT_COMPATDRIVER);
}
static void walk(const wchar_t*folder,HDEVINFO set,unsigned depth){
 if(depth>24||wcslen(folder)>MAX_PATH-4){errors++;return;}
 wchar_t path[MAX_PATH];WIN32_FIND_DATAW entry;
 swprintf(path,MAX_PATH,L"%ls\\*",folder);
 HANDLE h=FindFirstFileW(path,&entry);
 if(h==INVALID_HANDLE_VALUE){if(GetLastError()!=ERROR_FILE_NOT_FOUND)errors++;return;}
 do{
  auto name=entry.cFileName;size_t len=wcslen(name);
  if(!wcscmp(name,L".")||!wcscmp(name,L"..")||(entry.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT))continue;
  if(wcslen(folder)+len+2>MAX_PATH){errors++;continue;}
  swprintf(path,MAX_PATH,L"%ls\\%ls",folder,name);
  if(entry.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY){walk(path,set,depth+1);continue;}
  if(len<=4||_wcsicmp(name+len-4,L".inf"))continue;
  files++;
  if(manual50){review50(path);continue;}
  if(!trusted(path))continue;
  verified++;
  GUID guid;wchar_t cls[256]={};
  if(!SetupDiGetINFClassW(path,&guid,cls,256,NULL)||firmware(cls)||firmware(name))continue;
  SP_DEVINFO_DATA dev={};dev.cbSize=sizeof dev;
  for(DWORD i=0;SetupDiEnumDeviceInfo(set,i,&dev);i++)inspect(set,dev,path,cls);
 }while(FindNextFileW(h,&entry));
 FindClose(h);
}
static bool currentMatch(const Package&c){
 wchar_t cls[256]={};GUID guid;
 if(!trusted(c.path)||!SetupDiGetINFClassW(c.path,&guid,cls,256,NULL)||_wcsicmp(cls,c.cls)||!safe(cls,c.id,c.desc))return false;
 HDEVINFO h=SetupDiGetClassDevsW(NULL,NULL,NULL,DIGCF_ALLCLASSES|DIGCF_PRESENT);
 if(h==INVALID_HANDLE_VALUE)return false;
 unsigned matches=0;bool ok=true;SP_DEVINFO_DATA dev={};dev.cbSize=sizeof dev;
 for(DWORD i=0;SetupDiEnumDeviceInfo(h,i,&dev);i++){
  wchar_t ids[4098]={};DWORD type;
  if(!SetupDiGetDeviceRegistryPropertyW(h,&dev,SPDRP_HARDWAREID,&type,(BYTE*)ids,8192,NULL)||type!=REG_MULTI_SZ||!exactID(ids,c.id))continue;
  if(!IsEqualGUID(guid,dev.ClassGuid)){ok=false;break;}
  HKEY k=SetupDiOpenDevRegKey(h,&dev,DICS_FLAG_GLOBAL,0,DIREG_DRV,KEY_QUERY_VALUE);
  bool known=false;
  if(k!=INVALID_HANDLE_VALUE){
   wchar_t version[128]={};DWORD size=sizeof(version)-2;
   if(RegQueryValueExW(k,L"DriverVersion",NULL,&type,(BYTE*)version,&size)==ERROR_SUCCESS&&type==REG_SZ){
    unsigned a,b,d,e;
    if(swscanf(version,L"%u.%u.%u.%u",&a,&b,&d,&e)==4&&a<=65535&&b<=65535&&d<=65535&&e<=65535){
     DWORDLONG installed=((DWORDLONG)a<<48)|((DWORDLONG)b<<32)|((DWORDLONG)d<<16)|e;
     known=true;if(c.version<=installed)ok=false;
    }
   }
   RegCloseKey(k);
  }
  if(manual50&&!known)ok=false;
  matches++;
 }
 SetupDiDestroyDeviceInfoList(h);return ok&&matches>0;
}
static int localDrivers(const wchar_t*dir,bool scan){
 wchar_t full[MAX_PATH];DWORD n=GetFullPathNameW(dir,MAX_PATH,full,NULL);
 if(!n||n>=MAX_PATH||full[1]!=':'||full[2]!='\\')return fail(E_INVALIDARG);
 wchar_t root[]={full[0],':','\\',0};
 DWORD a=GetFileAttributesW(full);
 if(a==INVALID_FILE_ATTRIBUTES||!(a&FILE_ATTRIBUTE_DIRECTORY)||(a&FILE_ATTRIBUTE_REPARSE_POINT)||GetDriveTypeW(root)==DRIVE_REMOTE)return fail(E_INVALIDARG);
 while(n>3&&full[n-1]=='\\')full[--n]=0;
 if(n<=3){line(L"Выберите отдельную папку с драйверами.");return 2;}
 line(L"Поиск подписанных INF в %ls",full);
 HDEVINFO set=SetupDiGetClassDevsW(NULL,NULL,NULL,DIGCF_ALLCLASSES|DIGCF_PRESENT);
 if(set==INVALID_HANDLE_VALUE)return fail(HRESULT_FROM_WIN32(GetLastError()));
 walk(full,set,0);SetupDiDestroyDeviceInfoList(set);
 line(L"INF — %u. Подпись Microsoft подтверждена — %u. Ошибок — %u.",files,verified,errors);
 if(manual50)return errors?2:0;
 unsigned num=0;
 for(unsigned i=0;i<found;i++){
  Package&c=candidates[i];if(c.conflict){line(L"Пропуск, несколько пакетов для %ls",c.id);continue;}
  line(L"%u. %ls  %lu.%lu.%lu.%lu\n%ls\n%ls",++num,c.desc,(DWORD)(c.version>>48),(DWORD)(c.version>>32)&65535,(DWORD)(c.version>>16)&65535,(DWORD)c.version&65535,c.id,c.path);
 }
 line(L"Совместимых вариантов — %u. Приоритет версии определяет Windows.",num);
 if(scan||!num||errors)return errors?2:0;
 line(L"Сохраните работу. Возникнут кратковременные отключения устройств. Для обновления всех перечисленных устройств введите 1 и нажмите Enter.");
 if(!ask())return 0;
 Recovery recovery;bool reboot=false;unsigned ok=0,bad=0;
 if(pending()){line(L"Сначала завершите обновления Windows и перезагрузите компьютер.");return 3;}
 for(unsigned i=0;i<found;i++){
  Package&c=candidates[i];if(c.conflict)continue;
  BOOL need=FALSE;
  if(!currentMatch(c)){line(L"Пропуск — версия не новее, устройство изменилось или проверка не пройдена. %ls",c.id);continue;}
  wchar_t title[640];swprintf(title,640,L"%ls  %lu.%lu.%lu.%lu\r\n%ls",c.desc,(DWORD)(c.version>>48),(DWORD)(c.version>>32)&65535,(DWORD)(c.version>>16)&65535,(DWORD)c.version&65535,c.path);
  int answer=permission(title,c.cls,c.id,true,false,recovery.begin());
  if(answer==IDCANCEL){line(L"Установка остановлена.");return 3;}
  if(answer==IDNO){line(L"Пропущено — %ls",c.id);continue;}
  if(pending()){reboot=true;break;}
  if(!currentMatch(c)){line(L"Повторная проверка не пройдена — %ls",c.id);bad++;break;}
  if(UpdateDriverForPlugAndPlayDevicesW(NULL,c.id,c.path,0,&need)){
   ok++;reboot|=need!=FALSE;line(L"Обновлено — %ls",c.id);if(reboot)break;
  }else{
   DWORD e=GetLastError();
   if(e==ERROR_NO_MORE_ITEMS)line(L"Windows оставила текущий драйвер — %ls",c.id);
   else{bad++;line(L"Ошибка 0x%08lX — %ls",e,c.id);}
  }
 }
 line(L"Успешных обновлений — %u. Ошибок — %u.",ok,bad);
 if(reboot)line(L"Перезагрузите компьютер вручную.");
 return bad?4:0;
}

