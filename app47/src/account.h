#include <dpapi.h>
#define STORAGE L"Software\\Dimobox\\VPNClient"
#define VALUE L"WarpDevice1"
static int registering;
static int saved(void){
 HKEY k;LONG e=RegOpenKeyExW(HKEY_CURRENT_USER,STORAGE,0,KEY_QUERY_VALUE,&k);
 if(e==ERROR_FILE_NOT_FOUND)return 0;if(e!=ERROR_SUCCESS)return -1;
 DWORD size=0;e=RegQueryValueExW(k,VALUE,NULL,NULL,NULL,&size);RegCloseKey(k);
 return e==ERROR_FILE_NOT_FOUND?0:e==ERROR_SUCCESS&&size>0&&size<=16384?1:-1;
}
static int seal(const unsigned char*buf,DWORD size,DATA_BLOB*out){
 DATA_BLOB in={size,(BYTE*)buf};
 return CryptProtectData(&in,L"Dimobox WARP",NULL,NULL,NULL,CRYPTPROTECT_UI_FORBIDDEN,out);
}
static int unseal(DATA_BLOB*in,Profile*p){
 DATA_BLOB clear={0};if(!CryptUnprotectData(in,NULL,NULL,NULL,NULL,CRYPTPROTECT_UI_FORBIDDEN,&clear))return 0;
 int good=clear.cbData>1&&clear.cbData<4096&&!clear.pbData[clear.cbData-1]&&wgparse((char*)clear.pbData,p);
 SecureZeroMemory(clear.pbData,clear.cbData);LocalFree(clear.pbData);return good;
}
static int cacheProfile(char*buf,DWORD size){
 DATA_BLOB enc={0};if(!seal((BYTE*)buf,size,&enc))return 0;
 HKEY k;int good=0;
 if(RegCreateKeyExW(HKEY_CURRENT_USER,STORAGE,0,NULL,0,KEY_SET_VALUE,NULL,&k,NULL)==ERROR_SUCCESS){
 good=RegSetValueExW(k,VALUE,0,REG_BINARY,enc.pbData,enc.cbData)==ERROR_SUCCESS;RegCloseKey(k);}
 LocalFree(enc.pbData);return good;
}
static int restoreProfile(Profile*p){
 HKEY k;BYTE b[16384];DWORD ty=0,n=sizeof b;
 if(RegOpenKeyExW(HKEY_CURRENT_USER,STORAGE,0,KEY_QUERY_VALUE,&k)!=ERROR_SUCCESS)return 0;
 LONG e=RegQueryValueExW(k,VALUE,NULL,&ty,b,&n);RegCloseKey(k);
 DATA_BLOB in={n,b};return e==ERROR_SUCCESS&&ty==REG_BINARY&&unseal(&in,p);
}
static int obtain(Profile*p,int offline){
 wchar_t file[MAX_PATH+120],cmd[70];swprintf(file,MAX_PATH+120,L"%ls\\enroll.exe",base);
 if(!checked(file,"10C88D1773E3657CC63E3775471634F0786213DDE9623D869D66444236015C45"))return 7;
 wcscpy(cmd,offline?L"enroll.exe --offline":L"enroll.exe --register");
 SECURITY_ATTRIBUTES sa={sizeof sa,NULL,TRUE};STARTUPINFOW si={0};PROCESS_INFORMATION pi={0};
 HANDLE rd=NULL,wr=NULL,nul=INVALID_HANDLE_VALUE;char buf[4096]={0},copy[4096];int result=7;
 DWORD rc=7,n=0;
 if(!CreatePipe(&rd,&wr,&sa,8192)||!SetHandleInformation(rd,HANDLE_FLAG_INHERIT,0))goto done;
 nul=CreateFileW(L"NUL",GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,NULL);
 if(nul==INVALID_HANDLE_VALUE)goto done;
 si.cb=sizeof si;si.dwFlags=STARTF_USESTDHANDLES;si.hStdInput=si.hStdError=nul;si.hStdOutput=wr;
 if(!CreateProcessW(file,cmd,NULL,NULL,TRUE,CREATE_NO_WINDOW,NULL,base,&si,&pi))goto done;
 CloseHandle(wr);wr=NULL;
 if(WaitForSingleObject(pi.hProcess,35000)!=WAIT_OBJECT_0){TerminateProcess(pi.hProcess,1);result=2;goto done;}
 if(!GetExitCodeProcess(pi.hProcess,&rc))goto done;
 if(rc){result=rc>=2&&rc<=7?(int)rc:7;goto done;}
 if(!ReadFile(rd,buf,sizeof buf-1,&n,NULL)||!n||memchr(buf,0,n))goto done;
 memcpy(copy,buf,n+1);
 if(!wgparse(copy,p)){result=5;goto done;}
 if(offline){DATA_BLOB test={0};if(seal((BYTE*)buf,n+1,&test)){result=unseal(&test,p)?0:8;LocalFree(test.pbData);}else result=8;}
 else result=cacheProfile(buf,n+1)?0:8;
done:
 SecureZeroMemory(buf,sizeof buf);SecureZeroMemory(copy,sizeof copy);
 if(pi.hProcess)CloseHandle(pi.hProcess);if(pi.hThread)CloseHandle(pi.hThread);
 if(rd)CloseHandle(rd);if(wr)CloseHandle(wr);if(nul!=INVALID_HANDLE_VALUE)CloseHandle(nul);return result;
}
static unsigned __stdcall warpWorker(void*a){
 Profile*p=calloc(1,sizeof *p);int rc=7;
 HANDLE mutex=CreateMutexW(NULL,FALSE,L"Local\\DimoboxWarpSetup41");
 if(p&&mutex&&WaitForSingleObject(mutex,0)==WAIT_OBJECT_0){
 int state=saved();rc=state==0&&a?obtain(p,0):state==1&&restoreProfile(p)?0:9;ReleaseMutex(mutex);}
 if(mutex)CloseHandle(mutex);PostMessageW(win,WM_APP+4,rc,(LPARAM)p);return 0;
}
static void setupWarp(void){
 int state=saved();if(state<0){say(L"Не удалось прочитать сохранённый профиль. Импорт доступен через «Файл».");return;}
 if(count>=512){say(L"Достигнут предел списка профилей.");return;}
 if(!state&&MessageBoxW(win,L"Зарегистрировать устройство WARP без почты и запустить SOCKS5?\n\nНеофициальная интеграция. Cloudflare увидит IP, открытый ключ и параметры клиента. Полная анонимность не гарантируется. Профиль будет защищён средствами Windows и сохранён для текущего пользователя.\n\nНажимая «Да», вы принимаете условия Cloudflare.\nhttps://www.cloudflare.com/application/terms/\nhttps://www.cloudflare.com/application/privacypolicy/\n\nДля своего .conf нажмите «Нет» и выберите «Файл».",APP,MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES)return;
 registering=fetching=1;say(state?L"Открываю профиль WARP…":L"Регистрирую устройство в Cloudflare…");
 HANDLE h=(HANDLE)_beginthreadex(NULL,0,warpWorker,(void*)(intptr_t)!state,0,NULL);
 if(h)CloseHandle(h);else{registering=fetching=0;say(L"Не удалось запустить настройку WARP.");}
}
static int addDevice(Profile*p){
 int i=0;while(i<count&&(arr[i].proto!=WG||strcmp(arr[i].priv,p->priv)))i++;
 if(i==count){if(count>=512)return 0;arr[i]=*p;ms[i]=-3;count++;
 SendMessageW(profiles,LB_ADDSTRING,0,(LPARAM)L"Cloudflare WARP");ShowWindow(profiles,SW_SHOW);}
 SendMessageW(profiles,LB_SETCURSEL,i,0);return 1;
}
