#include <winsvc.h>
#include <stdarg.h>
enum { OS_UNKNOWN=0, OS_X86=1, OS_X64=2, OS_ARM=3 };
enum { FILE_MISSING, FILE_UNREADABLE, FILE_BAD, FILE_X86, FILE_X64, FILE_OTHER };
typedef struct { int kind; DWORD error; char hash[65]; } ImageInfo;
typedef struct { int native,major,minor,build,bfe,mode; } Environment;
typedef struct { wchar_t text[4608],summary[280];int missing,mismatch,changed,unknown,checks; } Report;
#ifndef CALG_SHA_256
#define CALG_SHA_256 0x800c
#endif



static const wchar_t* names[]={L"winws2.exe",L"cygwin1.dll",L"WinDivert.dll",L"WinDivert32.sys",L"WinDivert64.sys"};
static const char* reference[2][4]={
 {"6228BB49963FF88DBC63711F9C47AB2E5D5089F01FD623951BEB6A1753EA16FA","F1F04586DA69854A6E00F978DCA5EDB8318BD585F51AA88C5FD6BA9B0E3FBB65",
  "B97C356CE2DA49944569ADE08528A0B538E102B1A60D78F0546CBDDED1B1086A","2F43F4251BE4D72DD56C91BF6CCE475D379EB9BA6C4DDA2BE3022EA633D5E807"},
 {"9F25492575FF7C3F9E0D6211DAAC85704C309A0CA695423F0276D9EBDE3156AA","103104A52E5293CE418944725DF19E2BF81AD9269B9A120D71D39028E821499B",
  "16ABD6A029E65557C6A309BEA7B13BF81FFF4E193567582E1CDDBF6719F323E0","8DA085332782708D8767BCACE5327A6EC7283C17CFB85E40B03CD2323A90DDC2"}};
static const wchar_t* needed[]={
 L"lua\\blobs.lua",L"lua\\quic-upgrade.lua",L"lua\\wssize-compensate.lua",L"lua\\wssize-retry.lua",
 L"lua\\zapret-antidpi.lua",L"lua\\zapret-lib.lua",L"lists\\list-general.txt",L"lists\\list-google.txt",
 L"lists\\list-exclude.txt",L"lists\\list-exclude-user.txt",L"lists\\list-general-user.txt",
 L"lists\\ipset-all.txt",L"lists\\ipset-exclude.txt",L"lists\\ipset-exclude-user.txt"};
static const wchar_t *archNames[]={L"не определена",L"x86",L"x64",L"ARM"};
static const wchar_t *fileTags[]={L"нет файла",L"нет доступа",L"ошибка формата",L"x86",L"x64",L"иная архитектура"};
static const wchar_t *bfeTags[]={L"неизвестно",L"работает",L"не запущена",L"не найдена"};
static void add(Report*r,const wchar_t *fmt,...){
 size_t off=wcslen(r->text),left=sizeof r->text/sizeof *r->text-off;
 if(left<2)return;
 va_list ap;va_start(ap,fmt);vswprintf(r->text+off,left,fmt,ap);va_end(ap);
 r->text[sizeof r->text/sizeof *r->text-1]=0;
}
static int localDirectory(const wchar_t*dir){
 if(!dir||wcslen(dir)<3||wcslen(dir)>MAX_PATH-72||dir[1]!=L':'||dir[2]!=L'\\'||wcschr(dir+2,L':')||
    wcschr(dir,L'/')||wcsstr(dir,L"\\..")||wcsstr(dir,L"\\.\\"))return 0;
 wchar_t tmp[MAX_PATH];lstrcpynW(tmp,dir,4);
 if(GetDriveTypeW(tmp)!=DRIVE_FIXED&&GetDriveTypeW(tmp)!=DRIVE_REMOVABLE)return 0;
 lstrcpyW(tmp,dir);
 for(wchar_t*p=tmp+3;;p++){
  if(*p&&*p!=L'\\')continue;
  wchar_t old=*p;*p=0;DWORD a=GetFileAttributesW(tmp);*p=old;
  if(a==INVALID_FILE_ATTRIBUTES||!(a&FILE_ATTRIBUTE_DIRECTORY)||(a&FILE_ATTRIBUTE_REPARSE_POINT))return 0;
  if(!old)break;
 }
 return 1;
}
static int localFile(const wchar_t*path){
 if(wcslen(path)>=MAX_PATH)return 0;
 wchar_t dir[MAX_PATH];lstrcpyW(dir,path);wchar_t*end=wcsrchr(dir,L'\\');
 if(!end)return 0;*end=0;if(!localDirectory(dir))return 0;
 DWORD a=GetFileAttributesW(path);
 return a!=INVALID_FILE_ATTRIBUTES&&!(a&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT));
}
static int matchesAt(HANDLE f,DWORD where,void*data,DWORD size){
 DWORD n=0;
 return SetFilePointer(f,where,NULL,FILE_BEGIN)!=INVALID_SET_FILE_POINTER&&ReadFile(f,data,size,&n,NULL)&&n==size;
}
static void hashFile(HANDLE f,char out[65]){
 HCRYPTPROV h=0;HCRYPTHASH hash=0;BYTE b[16384],digest[32];DWORD n=0,len=32;
 if(!CryptAcquireContextW(&h,NULL,NULL,PROV_RSA_AES,CRYPT_VERIFYCONTEXT|CRYPT_SILENT))return;
 if(!CryptCreateHash(h,CALG_SHA_256,0,0,&hash)||SetFilePointer(f,0,NULL,FILE_BEGIN)==INVALID_SET_FILE_POINTER)goto done;
 for(;;){
  if(!ReadFile(f,b,sizeof b,&n,NULL))goto done;
  if(!n)break;
  if(!CryptHashData(hash,b,n,0))goto done;
 }
 if(CryptGetHashParam(hash,HP_HASHVAL,digest,&len,0)&&len==32)
  for(int i=0;i<32;i++)sprintf(out+i*2,"%02X",digest[i]);
done:
 if(hash)CryptDestroyHash(hash);CryptReleaseContext(h,0);
}
static ImageInfo inspect(const wchar_t *path){
 ImageInfo info={0};
 if(!localFile(path))return info;
 HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,
  FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,NULL);
 if(f==INVALID_HANDLE_VALUE){info.kind=FILE_UNREADABLE;info.error=GetLastError();return info;}
 info.kind=FILE_BAD;
 LARGE_INTEGER size;IMAGE_DOS_HEADER dos;DWORD sig;IMAGE_FILE_HEADER header;WORD magic;
 if(!GetFileSizeEx(f,&size)||size.QuadPart>64*1024*1024||!matchesAt(f,0,&dos,sizeof dos)||
    dos.e_magic!=IMAGE_DOS_SIGNATURE||dos.e_lfanew<(LONG)sizeof dos||dos.e_lfanew>size.QuadPart-26)goto done;
 DWORD offset=(DWORD)dos.e_lfanew;
 if(!matchesAt(f,offset,&sig,4)||sig!=IMAGE_NT_SIGNATURE||!matchesAt(f,offset+4,&header,sizeof header)||
    !header.NumberOfSections||header.SizeOfOptionalHeader<2||!matchesAt(f,offset+24,&magic,2))goto done;
 if(header.Machine==IMAGE_FILE_MACHINE_I386&&magic==IMAGE_NT_OPTIONAL_HDR32_MAGIC)info.kind=FILE_X86;
 else if(header.Machine==IMAGE_FILE_MACHINE_AMD64&&magic==IMAGE_NT_OPTIONAL_HDR64_MAGIC)info.kind=FILE_X64;
 else info.kind=FILE_OTHER;
 hashFile(f,info.hash);
done:
 CloseHandle(f);return info;
}
static int bfeState(void){
 int result=0;
 SC_HANDLE manager=OpenSCManagerW(NULL,NULL,SC_MANAGER_CONNECT);
 if(!manager)return 0;
 SC_HANDLE service=OpenServiceW(manager,L"BFE",SERVICE_QUERY_STATUS);
 if(!service){if(GetLastError()==ERROR_SERVICE_DOES_NOT_EXIST)result=3;}
 else{SERVICE_STATUS status;if(QueryServiceStatus(service,&status))result=status.dwCurrentState==SERVICE_RUNNING?1:2;CloseServiceHandle(service);}
 CloseServiceHandle(manager);return result;
}
static Environment environment(void){
 Environment e={0};OSVERSIONINFOW os={sizeof os};GetVersionExW(&os);
 e.major=os.dwMajorVersion;e.minor=os.dwMinorVersion;e.build=os.dwBuildNumber;
 SYSTEM_INFO si;typedef void(WINAPI *NativeFn)(LPSYSTEM_INFO);
 NativeFn native=(NativeFn)GetProcAddress(GetModuleHandleW(L"kernel32.dll"),"GetNativeSystemInfo");
 if(native)native(&si);else GetSystemInfo(&si);
 WORD cpu=si.wProcessorArchitecture;
 e.native=cpu==PROCESSOR_ARCHITECTURE_INTEL?OS_X86:cpu==PROCESSOR_ARCHITECTURE_AMD64?OS_X64:cpu==12||cpu==5?OS_ARM:OS_UNKNOWN;
 e.mode=-1;HKEY key;
 if(!RegOpenKeyExW(HKEY_CURRENT_USER,L"Software\\Dimobox\\ZapretXP",0,KEY_QUERY_VALUE,&key)){
  DWORD value=0,type=0,size=sizeof value;
  if(!RegQueryValueExW(key,L"Mode",NULL,&type,(BYTE*)&value,&size)&&type==REG_DWORD&&size==4&&value<=26)e.mode=(int)value;
  RegCloseKey(key);
 }
 e.bfe=bfeState();return e;
}
static const wchar_t* windowsName(Environment e){
 if(e.major==5)return e.minor==0?L"2000":L"XP/2003";
 if(e.major==6){
  if(!e.minor)return L"Vista";
  if(e.minor==1)return L"7";
  if(e.minor==2)return L"8";
  if(e.minor==3)return L"8.1";
 }
 if(e.major==10)return e.build>=22000?L"11":L"10";
 return L"NT";
}
static void makeReport(const wchar_t*dir,int hint,Environment e,Report*r){
 ZeroMemory(r,sizeof *r);
 add(r,L"Dimobox • Проверка Zapret 1.0\r\nWindows %ls  /  %ls  /  сборка %d.%d.%d\r\n",windowsName(e),archNames[e.native],e.major,e.minor,e.build);
 if(e.mode<0)add(r,L"Режим в настройках не найден\r\n");
 else if(e.mode<3)add(r,L"Сохранён локальный tpws %d\r\n",e.mode+1);
 else add(r,L"Сохранён Flowseal, профиль %d из 24\r\n",e.mode-2);
 add(r,L"Служба базовой фильтрации (BFE) — %ls\r\n",bfeTags[e.bfe]);
 int unsupported=e.major<6||(e.major==6&&e.minor<1);
 if(unsupported||e.native==OS_ARM||e.native==OS_UNKNOWN){
  lstrcpyW(r->summary,unsupported?L"Для системного Flowseal нужна Windows 7 или новее. На старых системах доступен только локальный режим tpws.":L"Комплект рассчитан на Windows x86 и x64. Проверка файлов пропущена.");
  add(r,L"Этот вариант ОС не поддерживается комплектом Flowseal.\r\n");return;
 }
 if(!dir||!localDirectory(dir)){
  lstrcpyW(r->summary,L"Папка Dimobox недоступна. Проверьте путь к клиенту.");
  add(r,L"Папка клиента не выбрана или недоступна.\r\n");return;
 }
 wchar_t path[MAX_PATH+96];
 swprintf(path,MAX_PATH+96,L"%ls\\DimoboxVPNClient.exe",dir);
#ifdef CHECK_STANDALONE
 ImageInfo client=inspect(path);int ver=0;
 for(unsigned i=0;i<sizeof clients/sizeof clients[0];i++)if(!strcmp(client.hash,clients[i]))ver=507+i;
 if(ver)add(r,L"Клиент 5.%d.%d, %ls\r\n",ver/10%10,ver%10,fileTags[client.kind]);
 else if(hint)add(r,L"Запись установки 5.%d.%d, клиент %ls, версия не подтверждена\r\n",hint/10%10,hint%10,fileTags[client.kind]);
 else add(r,L"Клиент %ls, версия не подтверждена\r\n",fileTags[client.kind]);
 if(client.kind!=FILE_X86&&client.kind!=FILE_X64)r->missing++;
 if(client.kind==FILE_X64&&e.native==OS_X86)r->mismatch++;
#else
 int ver=511;(void)hint;
 add(r,L"Dimobox VPN 5.1.1, x86\r\n");
#endif
 int wide=e.native==OS_X64;
 add(r,L"\r\nКомплект Flowseal для %ls\r\n",archNames[e.native]);
 for(int j=0;j<4;j++){
  const wchar_t*name=names[j==3?j+wide:j];
  swprintf(path,MAX_PATH+96,L"%ls\\Flowseal\\bin\\%ls",dir,name);
  ImageInfo f=inspect(path);const wchar_t *tag;
  if(f.kind<FILE_X86){r->missing++;tag=L"проверить установку";}
  else if(f.kind!=(wide?FILE_X64:FILE_X86)){r->mismatch++;tag=L"не та разрядность";}
  else if(!f.hash[0]){r->unknown++;tag=L"хеш недоступен";}
  else if(strcmp(f.hash,reference[wide][j])){r->changed++;tag=L"отличается от комплекта";}
  else{r->checks++;tag=L"совпадает";}
  add(r,L"%ls — %ls, %ls\r\n",name,fileTags[f.kind],tag);
 }
 int absent=0;
 for(unsigned i=0;i<sizeof needed/sizeof needed[0];i++){
  swprintf(path,MAX_PATH+96,L"%ls\\Flowseal\\%ls",dir,needed[i]);
  if(!localFile(path))absent++;
 }
 r->missing+=absent;
 add(r,L"Сценарии и списки — найдено %d из 14\r\n",14-absent);
 if(ver>=507&&ver<=509&&e.mode>=3)add(r,L"В этой версии возможен сброс профиля при запуске.\r\n");
 add(r,L"Драйвер не запускался. Права клиента не проверялись.\r\n");
 if(r->mismatch)lstrcpyW(r->summary,L"Найдены файлы другой разрядности. Установите полный комплект Dimobox для этой системы.");
 else if(r->missing)lstrcpyW(r->summary,L"Не все файлы доступны. Проверьте комплект установки. Не отключайте защиту Windows.");
 else if(r->changed||r->unknown)lstrcpyW(r->summary,L"Часть файлов не удалось сопоставить с комплектом 5.0.7–5.1.1. Другая версия файла сама по себе не доказывает неисправность.");
 else if(e.bfe==2||e.bfe==3)lstrcpyW(r->summary,L"Служба BFE не работает или не найдена. Это может мешать запуску системного драйвера.");
 else if(ver>=507&&ver<=509&&e.mode>=3)lstrcpyW(r->summary,L"Файлы совпадают. В этой версии мог сбрасываться выбор профиля. Порядок запуска исправлен в 5.1.0.");
 else if(!ver)lstrcpyW(r->summary,L"Файлы Flowseal совпадают. Версия клиента не подтверждена.");
 else lstrcpyW(r->summary,L"Файлы Flowseal совпадают. Загрузку драйвера эта проверка не подтверждает.");
}
static int copyReport(HWND dlg,const Report*r){
 size_t len=(wcslen(r->text)+1)*sizeof(wchar_t);
 HGLOBAL m=GlobalAlloc(GMEM_MOVEABLE,len);
 if(!m)return 0;void*dst=GlobalLock(m);if(!dst){GlobalFree(m);return 0;}
 memcpy(dst,r->text,len);GlobalUnlock(m);
 if(!OpenClipboard(dlg)){GlobalFree(m);return 0;}
 int ok=EmptyClipboard()&&SetClipboardData(CF_UNICODETEXT,m)!=NULL;
 CloseClipboard();if(!ok)GlobalFree(m);return ok;
}
