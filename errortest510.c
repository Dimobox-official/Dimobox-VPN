/* Local negative-path harness. It never creates or elevates a child process. */
#include <winsock2.h>
#include <windows.h>
static DWORD reason;
static int notices,attempts;
static BOOL WINAPI fakeStartup(LPCWSTR file,LPWSTR cmd,LPSECURITY_ATTRIBUTES a,LPSECURITY_ATTRIBUTES b,BOOL inherit,DWORD flags,LPVOID env,LPCWSTR dir,LPSTARTUPINFOW start,LPPROCESS_INFORMATION pi){
 attempts++;SetLastError(reason);return FALSE;
}
static int WINAPI captureNotice(HWND parent,LPCWSTR text,LPCWSTR title,UINT flags){
 notices++;return IDNO;
}
#define WinMain DisabledMain
#define CreateProcessW fakeStartup
#define MessageBoxW captureNotice
#include "client.c"
#undef MessageBoxW
#undef CreateProcessW
#undef WinMain
int main(void){
 win=CreateWindowW(L"STATIC",L"",0,0,0,0,0,NULL,NULL,GetModuleHandleW(NULL),NULL);
 if(!win)return 1;
 int reset=0,restored=0;
 for(int j=3;j<27;j++){
  base[0]=0;
  // v5.0.9 equivalent after reading Mode, before determining the executable directory
  zChoice=j;if(zChoice>=3&&!flowAvailable())zChoice=0;
  if(!zChoice)reset++;
  if(!initFolder510(j))return 2;
  if(zChoice==j)restored++;
 }
 printf("Control experiment: previous order reset %d/24, new restored %d/24\n",reset,restored);
 if(reset!=24||restored!=24)return 3;
 const struct {DWORD code;const wchar_t*word;} cases[]={{740,L"UAC"},{2,L"файл"},{126,L"DLL"},{193,L"формат"},{577,L"подпись"}};
 DWORD before,after;GetProcessHandleCount(GetCurrentProcess(),&before);
 for(int i=0;i<100;i++){
  reason=cases[i%5].code;notices=attempts=0;
  if(zLaunch()||zJob||zProc||zRunning||notices!=1||attempts!=1)return 4;
  if(!wcsstr(note,cases[i%5].word))return 5;
  if(reason==740&&(!wcsstr(note,L"740")||!wcsstr(note,L"tpws")))return 6;
 }
 GetProcessHandleCount(GetCurrentProcess(),&after);
 printf("100 simulated launch failures (740, 2, 126, 193, 577) OK, handle counts %lu -> %lu\n",before,after);
 if(!wcsstr(zFailure511,L"577"))return 8;
 zChoice=1;
 WSASetLastError(WSAENETDOWN);
 DWORD err=zSocketFailure511(INVALID_SOCKET,ZSOCKET511);
 if(!zDescribe511(err,0,zFailure511)||!wcsstr(zFailure511,L"10050")||wcsstr(zFailure511,L"занят"))return 9;
 if(zDescribe511(err,1,zFailure511)||zDescribe511(2,0,zFailure511))return 10;
 WSASetLastError(WSAEADDRINUSE);
 if(!zDescribe511(zSocketFailure511(INVALID_SOCKET,ZBIND511),0,zFailure511)||!wcsstr(zFailure511,L"10048"))return 11;
 say(L"private.invalid/test");
 HWND d=CreateDialogW(GetModuleHandleW(NULL),MAKEINTRESOURCEW(830),win,zapDialog511);
 if(!d||!GetDlgItem(d,834)||!wcsstr(zapReport511.text,L"10048")||wcsstr(zapReport511.text,L"private.invalid")||wcsstr(zapReport511.text,base))return 12;
 DestroyWindow(d);puts("Zapret report, Windows/Winsock error distinction and privacy OK");
 wchar_t path[MAX_PATH],buf[2048]={0};
 if(!GetCurrentDirectoryW(MAX_PATH-25,path))return 13;
 wcscat(path,L"\\journal-test.txt");
 if(logFile512||logOpen512(L"\\\\example.invalid\\journal.txt")||!logOpen512(path))return 14;
 say(L"private.invalid/password");
 zChoice=3;reason=740;
 if(zLaunch())return 15;
 logClose512();log512(L"unexpected");
 if(logFile512||logOpen512(path))return 16;
 HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL);
 DWORD len=0;
 if(f==INVALID_HANDLE_VALUE||!ReadFile(f,buf,sizeof buf-2,&len,NULL))return 17;
 CloseHandle(f);
 if(buf[0]!=0xfeff||!wcsstr(buf,L"740")||!wcsstr(buf,L"Запись завершена")||!wcsstr(buf,L"Запуск Flowseal")||wcsstr(buf,L"unexpected")||wcsstr(buf,L"private.invalid")||wcsstr(buf,base))return 18;
 puts("TXT journal UTF-16 BOM, error 740, privacy, stop and no overwrite OK");
 return after>before+2?7:0;
}
