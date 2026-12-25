#include "flow_profiles.h"
#define FLOW_COUNT ((int)(sizeof flowProfiles/sizeof flowProfiles[0]))
static int flowAvailable(void){
 OSVERSIONINFOW os={sizeof os};
 if(!GetVersionExW(&os)||os.dwMajorVersion<6||(os.dwMajorVersion==6&&os.dwMinorVersion<1))return 0;
 wchar_t file[MAX_PATH];if(wcslen(base)>MAX_PATH-42)return 0;
 swprintf(file,MAX_PATH,L"%ls\\Flowseal\\bin\\winws2.exe",base);
 return GetFileAttributesW(file)!=INVALID_FILE_ATTRIBUTES;
}
static int flowLaunch(void){
 if(!flowAvailable()||zChoice<3||zChoice>=3+FLOW_COUNT||zProc)return 0;
 wchar_t dir[MAX_PATH],file[MAX_PATH],cmd[8192];
 swprintf(dir,MAX_PATH,L"%ls\\Flowseal\\bin",base);
 swprintf(file,MAX_PATH,L"%ls\\winws2.exe",dir);
 swprintf(cmd,8192,L"winws2.exe %ls",flowProfiles[zChoice-3].args);
 STARTUPINFOW si={sizeof si};PROCESS_INFORMATION pi={0};
 JOBOBJECT_EXTENDED_LIMIT_INFORMATION lim={0};
 lim.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
 zJob=CreateJobObjectW(NULL,NULL);
 if(!zJob||!SetInformationJobObject(zJob,JobObjectExtendedLimitInformation,&lim,sizeof lim)||
    !CreateProcessW(file,cmd,NULL,NULL,FALSE,CREATE_NO_WINDOW|CREATE_SUSPENDED,NULL,dir,&si,&pi)){
   DWORD err=GetLastError();zStop();
   wchar_t msg[320];swprintf(msg,320,L"Не удалось запустить winws2 (ошибка %lu). Для WinDivert нужны права администратора. Проверьте комплект Flowseal и подпись драйвера.",err);
   MessageBoxW(win,msg,L"Flowseal",MB_ICONWARNING);return 0;
 }
 zProc=pi.hProcess;
 int ok=AssignProcessToJobObject(zJob,zProc)&&ResumeThread(pi.hThread)!=(DWORD)-1;
 CloseHandle(pi.hThread);
 if(!ok){TerminateProcess(zProc,1);zStop();return 0;}
 zRunning=1;return 1;
}
static void flowMenu(HMENU m){
 int available=flowAvailable();
 HMENU group=CreatePopupMenu();
 for(int i=0;i<FLOW_COUNT;i++){
   if(i==15||i==16||i==21)AppendMenuW(group,MF_SEPARATOR,0,NULL);
   AppendMenuW(group,MF_STRING|(zChoice==3+i?MF_CHECKED:0)|(zTesting?MF_GRAYED:0),500+i,flowProfiles[i].title);
 }
 AppendMenuW(m,MF_POPUP|(available?0:MF_GRAYED),(UINT_PTR)group,available?L"Flowseal 2.0.0   /   24 стратегии":L"Flowseal недоступен   /   Windows 7+");
 AppendMenuW(m,MF_STRING,530,L"О Flowseal и совместимости…");
}

