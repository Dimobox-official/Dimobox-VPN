#include "flow_profiles.h"
#define FLOW_COUNT ((int)(sizeof flowProfiles/sizeof flowProfiles[0]))
static int flowAvailable(void){
 OSVERSIONINFOW os={sizeof os};
 if(!GetVersionExW(&os)||os.dwMajorVersion<6||(os.dwMajorVersion==6&&os.dwMinorVersion<1))return 0;
 wchar_t file[MAX_PATH];if(wcslen(base)>MAX_PATH-42)return 0;
 swprintf(file,MAX_PATH,L"%ls\\Flowseal\\bin\\winws2.exe",base);
 DWORD attr=GetFileAttributesW(file);
 return attr!=INVALID_FILE_ATTRIBUTES&&!(attr&FILE_ATTRIBUTE_DIRECTORY);
}
static int flowLaunch(void){
 if(!flowAvailable())return zError510(L"Для Flowseal нужны Windows 7 или новее и файл Flowseal\\bin\\winws2.exe. На вкладке Zapret нажмите «Проверка». Доступен и локальный tpws.");
 if(zChoice<3||zChoice>=3+FLOW_COUNT)return zError510(L"Выберите профиль Flowseal на вкладке Zapret.");
 wchar_t dir[MAX_PATH],file[MAX_PATH],cmd[8192];
 swprintf(dir,MAX_PATH,L"%ls\\Flowseal\\bin",base);
 swprintf(file,MAX_PATH,L"%ls\\winws2.exe",dir);
 int n=swprintf(cmd,8192,L"winws2.exe %ls",flowProfiles[zChoice-3].args);
 if(n<=0||n>=8192)return zError510(L"Команда запуска Flowseal слишком длинная. Проверьте комплект установки.");
 return zCreate510(file,cmd,dir,1);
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

