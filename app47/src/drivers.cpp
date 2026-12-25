#define _WIN32_WINNT 0x0501

#define _UNICODE
#include <windows.h>
#include <initguid.h>
#include <wuapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <stdio.h>
#include <stdarg.h>

// Leading methods of IWindowsDriverUpdate, absent from older MinGW headers.
struct Driver: IUpdate {
 virtual HRESULT STDMETHODCALLTYPE get_DriverClass(BSTR*)=0;
 virtual HRESULT STDMETHODCALLTYPE get_DriverHardwareID(BSTR*)=0;
};
static const GUID driverIID={0xb383cd1a,0x5ce9,0x4504,{0x9f,0x63,0x76,0x4b,0x12,0x36,0xf1,0x91}};
template<class T> struct Ref {
 T*p=nullptr;
 ~Ref(){if(p)p->Release();}
 T*operator->(){return p;}
};
struct Str{BSTR p=nullptr;~Str(){SysFreeString(p);}};
static void line(const wchar_t*fmt,...){
 wchar_t buf[4096];va_list a;va_start(a,fmt);int n=_vsnwprintf(buf,4095,fmt,a);va_end(a);
 if(n<0)n=4094;buf[n++]='\n';DWORD used;
 HANDLE h=GetStdHandle(STD_OUTPUT_HANDLE);
 if(!WriteConsoleW(h,buf,n,&used,NULL)){
 char raw[16384];int z=WideCharToMultiByte(CP_UTF8,0,buf,n,raw,sizeof raw,NULL,NULL);
 WriteFile(h,raw,z,&used,NULL);}
}
static bool ask(){
 wchar_t b[32];DWORD n=0;return ReadConsoleW(GetStdHandle(STD_INPUT_HANDLE),b,31,&n,NULL)&&n==3&&b[0]=='1'&&b[1]=='\r'&&b[2]=='\n';
}
static const wchar_t*phase=L"Инициализация";
static int fail(HRESULT hr){
 if(hr==REGDB_E_CLASSNOTREG){
  line(L"Компонент не зарегистрирован (0x80040154). Для локальной проверки откройте «Драйверы» → «Выбрать драйвер для устройства» и выберите папку с распакованными INF.");
  return 2;
 }
 line(L"\n%ls — ошибка 0x%08lX. Проверьте Центр обновления Windows, сеть и права доступа.",phase,(unsigned long)hr);
 line(L"Если для этой ОС служба недоступна, используйте сайт изготовителя устройства.");return 2;
}
#define CHECK(x) do{HRESULT r_=(x);if(FAILED(r_))return fail(r_);}while(0)
static bool firmware(const wchar_t*s){
 const wchar_t*blocked[]={L"firmware",L"bios",L"uefi",L"прошив",L"микропрограмм",L"встроенное по"};
 for(auto k:blocked)for(auto p=s;*p;p++)if(!_wcsnicmp(p,k,wcslen(k)))return true;
 return false;
}
static bool safe(const wchar_t*cls,const wchar_t*id,const wchar_t*name){
 return cls&&*cls&&id&&*id&&name&&*name&&!firmware(cls)&&!firmware(name)&&!firmware(id)&&_wcsnicmp(id,L"UEFI\\",5)!=0;
}
#include "risk.h"
static bool metadata(IUpdate*u,Str&cls,Str&id){
 Ref<Driver>d;
 return SUCCEEDED(u->QueryInterface(driverIID,(void**)&d.p))&&SUCCEEDED(d->get_DriverClass(&cls.p))&&SUCCEEDED(d->get_DriverHardwareID(&id.p))&&id.p&&*id.p;
}
static bool eligible(IUpdate*u,const wchar_t*name,Str&cls,Str&id){
 VARIANT_BOOL v;UpdateType type;Ref<IInstallationBehavior>b;
 return SUCCEEDED(u->get_Type(&type))&&type==utDriver&&
 SUCCEEDED(u->get_IsBeta(&v))&&!v&&SUCCEEDED(u->get_IsInstalled(&v))&&!v&&
 SUCCEEDED(u->get_IsHidden(&v))&&!v&&SUCCEEDED(u->get_CanRequireSource(&v))&&!v&&
 SUCCEEDED(u->get_InstallationBehavior(&b.p))&&SUCCEEDED(b->get_CanRequestUserInput(&v))&&!v&&
 metadata(u,cls,id)&&safe(cls.p,id.p,name);
}
static int run(bool offline,bool scan){
 Ref<IUpdateSession>session;Ref<IUpdateSearcher>s;Ref<ISearchResult>result;Ref<IUpdateCollection>all,selected;
 CHECK(CoCreateInstance(CLSID_UpdateSession,NULL,CLSCTX_INPROC_SERVER,IID_IUpdateSession,(void**)&session.p));
 CHECK(session->CreateUpdateSearcher(&s.p));
 CHECK(s->put_ServerSelection(ssWindowsUpdate));
 CHECK(s->put_Online(offline?VARIANT_FALSE:VARIANT_TRUE));
 CHECK(s->put_IncludePotentiallySupersededUpdates(VARIANT_FALSE));
 Str q;q.p=SysAllocString(L"IsInstalled=0 and IsHidden=0 and Type='Driver' and DeploymentAction='Installation'");
 phase=L"Поиск драйверов";
 line(offline?L"Локальный кэш Windows Update. Установка отключена.":L"Windows Update подбирает драйверы для всех устройств. Это может занять несколько минут…");
 CHECK(s->Search(q.p,&result.p));
 OperationResultCode status;CHECK(result->get_ResultCode(&status));
 if(status!=orcSucceeded){line(L"Поиск не завершён полностью. Установка отменена.");return 2;}
 CHECK(result->get_Updates(&all.p));long count=0;CHECK(all->get_Count(&count));
 CLSID col;CHECK(CLSIDFromProgID(L"Microsoft.Update.UpdateColl",&col));
 CHECK(CoCreateInstance(col,NULL,CLSCTX_INPROC_SERVER,IID_IUpdateCollection,(void**)&selected.p));
 long num=0;
 for(long i=0;i<count;i++){
 Ref<IUpdate>u;Str name,cls,id;CHECK(all->get_Item(i,&u.p));CHECK(u->get_Title(&name.p));
 bool ok=eligible(u.p,name.p,cls,id);
 for(long j=0;ok&&j<count;j++)if(i!=j){
 Ref<IUpdate>other;Str cl,key;CHECK(all->get_Item(j,&other.p));
 if(metadata(other.p,cl,key)&&!_wcsicmp(id.p,key.p))ok=false;
 }
 if(!ok){line(L"Пропущено (фильтр безопасности или несколько вариантов) — %ls",name.p?name.p:L"Нет описания");continue;}
 long index;CHECK(selected->Add(u.p,&index));num++;
 line(L"\n%ld. %ls\n   %ls   /   %ls",num,name.p,cls.p,id.p);
 }
 line(L"\nПредложено Windows Update — %ld. Подходит для общей установки — %ld.",count,num);
 if(!num||offline||scan)return 0;
 Ref<IUpdateInstaller>ins;CHECK(session->CreateUpdateInstaller(&ins.p));
 phase=L"Подготовка";VARIANT_BOOL flag;
 CHECK(ins->get_IsBusy(&flag));if(flag){line(L"Уже идёт установка обновлений.");return 3;}
 CHECK(ins->get_RebootRequiredBeforeInstallation(&flag));if(flag){line(L"Сначала перезагрузите компьютер.");return 3;}
 line(L"Сохраните работу. Возможны потеря сети и перезапуск экрана. Автоперезагрузки нет.");
 line(L"Чтобы перейти к проверке и установке перечисленных драйверов, введите 1 и нажмите Enter. Enter без числа отменит установку.");
 if(!ask())return 0;
 if(pending()){line(L"Сначала завершите обновления Windows и перезагрузите компьютер.");return 3;}
 for(long i=0;i<num;i++){
 Ref<IUpdate>u;CHECK(selected->get_Item(i,&u.p));CHECK(u->get_EulaAccepted(&flag));
 if(!flag){
 Str text,title;CHECK(u->get_Title(&title.p));CHECK(u->get_EulaText(&text.p));
 if(!text.p||!*text.p)return fail(E_FAIL);
 line(L"%ls",title.p);for(BSTR p=text.p;*p;){int len=lstrlenW(p);if(len>2000)len=2000;line(L"%.*ls",len,p);p+=len;}
 line(L"Принять условия? 1 и Enter — да. Enter — отменить весь пакет.");
 if(!ask())return 0;CHECK(u->AcceptEula());
 }}
 phase=L"Загрузка";line(L"Загрузка через Windows Update…");
 Ref<IUpdateDownloader>down;Ref<IDownloadResult>dr;
 CHECK(session->CreateUpdateDownloader(&down.p));CHECK(down->put_Updates(selected.p));CHECK(down->Download(&dr.p));
 CHECK(dr->get_ResultCode(&status));
 if(status!=orcSucceeded){LONG hr=0;dr->get_HResult(&hr);return fail(hr?hr:E_FAIL);}
 for(long i=0;i<num;i++){Ref<IUpdate>u;CHECK(selected->get_Item(i,&u.p));CHECK(u->get_IsDownloaded(&flag));if(!flag)return fail(E_FAIL);}
 phase=L"Установка";
 Recovery recovery;long done=0,skipped=0;
 CHECK(ins->put_AllowSourcePrompts(VARIANT_FALSE));
 for(long i=0;i<num;i++){
  Ref<IUpdate>u;Str name,cls,id;CHECK(selected->get_Item(i,&u.p));CHECK(u->get_Title(&name.p));
  if(!eligible(u.p,name.p,cls,id)){line(L"Повторная проверка не пройдена. Остановка.");return 4;}
  VARIANT_BOOL recommended=VARIANT_FALSE;
  bool optional=FAILED(u->get_AutoSelectOnWebSites(&recommended))||!recommended;
  int answer=permission(name.p,cls.p,id.p,false,optional,recovery.begin());
  if(answer==IDCANCEL){line(L"Установка остановлена.");return 3;}
  if(answer==IDNO){line(L"Пропущено — %ls",name.p);skipped++;continue;}
  CHECK(ins->get_RebootRequiredBeforeInstallation(&flag));
  if(flag||pending()){line(L"Сначала перезагрузите Windows.");return 3;}
  Ref<IUpdateCollection>one;long pos;
  CHECK(CoCreateInstance(col,NULL,CLSCTX_INPROC_SERVER,IID_IUpdateCollection,(void**)&one.p));
  CHECK(one->Add(u.p,&pos));CHECK(ins->put_Updates(one.p));
  line(L"Установка — %ls. Не выключайте компьютер.",name.p);
  Ref<IInstallationResult>ir;CHECK(ins->Install(&ir.p));
  Ref<IUpdateInstallationResult>item;LONG hr;
  CHECK(ir->GetUpdateResult(0,&item.p));CHECK(item->get_ResultCode(&status));CHECK(item->get_HResult(&hr));
  VARIANT_BOOL reboot;CHECK(ir->get_RebootRequired(&reboot));CHECK(item->get_RebootRequired(&flag));
  if(reboot||flag)line(L"Перезагрузите Windows перед следующей установкой.");
  OperationResultCode total;CHECK(ir->get_ResultCode(&total));
  if(total!=orcSucceeded||status!=orcSucceeded||FAILED(hr)){line(L"Сбой 0x%08lX — %ls. Остановка.",hr,name.p);return 4;}
  done++;line(L"Установлено — %ls",name.p);
  if(reboot||flag)break;
 }
 line(L"Установлено %ld из %ld. Пропущено пользователем — %ld.",done,num,skipped);
 return 0;
}
#include "localdrivers.h"
#include "manual50.h"
int wmain(int argc,wchar_t**argv){
 bool offline=argc==2&&!wcscmp(argv[1],L"--offline");
 bool scan=argc==2&&!wcscmp(argv[1],L"--scan");
 bool test=argc==2&&!wcscmp(argv[1],L"--test");
 bool folder=argc==3&&!wcscmp(argv[1],L"--folder");
 manual50=argc==2&&!wcscmp(argv[1],L"--manual");
 if(argc>1&&!manual50&&!offline&&!scan&&!test&&!folder)return 5;
 SetConsoleTitleW(L"Dimobox   /   Обновить все драйверы");
 SYSTEM_INFO si={};auto nativeInfo=(decltype(&GetSystemInfo))GetProcAddress(GetModuleHandleW(L"kernel32.dll"),"GetNativeSystemInfo");(nativeInfo?nativeInfo:GetSystemInfo)(&si);
 OSVERSIONINFOW os={};os.dwOSVersionInfoSize=sizeof os;
 auto ver=(LONG (WINAPI*)(OSVERSIONINFOW*))GetProcAddress(GetModuleHandleW(L"ntdll.dll"),"RtlGetVersion");
 if((!ver||ver(&os))&&!GetVersionExW(&os))return fail(E_FAIL);
 line(L"Dimobox 5.0   /   Обновить все драйверы\n%ls (%lu.%lu)  •  сборка %lu  •  %ls\n",systemName(os.dwMajorVersion,os.dwMinorVersion,os.dwBuildNumber),os.dwMajorVersion,os.dwMinorVersion,os.dwBuildNumber,si.wProcessorArchitecture==9?L"x64":si.wProcessorArchitecture==0?L"x86":L"ARM");
 if(test){
 bool ok=riskTests()&&!wcscmp(systemName(6,2,9200),L"Windows 8")&&!wcscmp(systemName(6,3,9600),L"Windows 8.1")&&exactID(L"PCI\\A\0PCI\\B\0",L"pci\\b")&&!exactID(L"PCI\\AB\0",L"PCI\\A")&&safe(L"Net",L"PCI\\VEN_1234",L"Network adapter")&&!safe(L"Firmware",L"UEFI\\X",L"Update")&&!safe(L"System",L"ACPI\\X",L"BIOS update")&&!safe(L"Net",L"",L"Adapter");
 line(ok?L"OK":L"FAIL");return ok?0:1;}
 auto admin=(BOOL(WINAPI*)())GetProcAddress(GetModuleHandleW(L"shell32.dll"),"IsUserAnAdmin");
 if((argc==1||manual50)&&!(admin?admin():[](){SID_IDENTIFIER_AUTHORITY nt=SECURITY_NT_AUTHORITY;PSID sid=NULL;BOOL ok=FALSE;
  if(AllocateAndInitializeSid(&nt,2,SECURITY_BUILTIN_DOMAIN_RID,DOMAIN_ALIAS_RID_ADMINS,0,0,0,0,0,0,&sid)){
   if(!CheckTokenMembership(NULL,sid,&ok))ok=FALSE;FreeSid(sid);
  }return ok;}())){
 line(L"Для установки потребуются права администратора. Введите 1 для запроса прав или нажмите Enter только для поиска.");
 if(ask()){
 wchar_t path[MAX_PATH];DWORD n=GetModuleFileNameW(NULL,path,MAX_PATH);
 if(!n||n>=MAX_PATH)return 2;
 return (INT_PTR)ShellExecuteW(NULL,L"runas",path,manual50?L"--manual":NULL,NULL,SW_SHOWNORMAL)>32?0:2;
 }scan=true;}
 if(manual50){
  readonly50=scan||(si.wProcessorArchitecture==9&&sizeof(void*)!=8)||(si.wProcessorArchitecture!=0&&si.wProcessorArchitecture!=9);
  HRESULT init=CoInitializeEx(NULL,COINIT_APARTMENTTHREADED);
  INT_PTR result=DialogBoxW(GetModuleHandleW(NULL),MAKEINTRESOURCEW(600),NULL,manualProc50);
  if(SUCCEEDED(init))CoUninitialize();return (int)result;
 }
 if(argc==1||folder){
  if(!folder)line(L"1 и Enter — выбрать папку с распакованными драйверами. Enter — Windows Update.");
  if(folder||ask()){
   if((si.wProcessorArchitecture==9&&sizeof(void*)!=8)||(si.wProcessorArchitecture!=0&&si.wProcessorArchitecture!=9)){
    line(L"Запустите установленную версию для разрядности этой Windows.");if(!folder)ask();return 2;
   }
   wchar_t dir[MAX_PATH]={};
   if(!folder){
    line(L"Введите путь к папке с INF без кавычек, например D:\\Drivers");
    DWORD n=0;if(!ReadConsoleW(GetStdHandle(STD_INPUT_HANDLE),dir,MAX_PATH-1,&n,NULL)||n<3||dir[n-1]!='\n')return 1;
    dir[wcscspn(dir,L"\r\n")]=0;
   }
   phase=L"Локальный поиск";int ret=localDrivers(folder?argv[2]:dir,scan||folder);
   if(!folder){line(L"Enter — закрыть");ask();}return ret;
  }
 }
 HRESULT hr=CoInitializeEx(NULL,COINIT_APARTMENTTHREADED);
 int ret=FAILED(hr)?fail(hr):run(offline,scan);
 if(SUCCEEDED(hr))CoUninitialize();
 if(argc==1||scan){line(L"Enter — закрыть");ask();}
 return ret;
}


