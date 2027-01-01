// UI thread only. Callers must supply fixed labels and numeric diagnostics.
// No general status text, paths, command lines or user-provided strings.
static HANDLE logFile512;
static int logWrite512(const wchar_t*text){
 DWORD size=(DWORD)wcslen(text)*sizeof(wchar_t),wrote;
 if(WriteFile(logFile512,text,size,&wrote,NULL)&&wrote==size)return 1;
 CloseHandle(logFile512);logFile512=NULL;
 MessageBoxW(win,L"Запись журнала остановлена. Проверьте свободное место и доступ к файлу.",APP,MB_ICONWARNING);
 return 0;
}
static void log512(const wchar_t*fmt,...){
 if(!logFile512)return;
 SYSTEMTIME t;GetLocalTime(&t);
 wchar_t msg[512]={0},line[600];
 va_list args;va_start(args,fmt);int n=vswprintf(msg,512,fmt,args);va_end(args);
 if(n<0||n>=512)return;
 swprintf(line,600,L"%02d:%02d:%02d.%03d   %ls\r\n",t.wHour,t.wMinute,t.wSecond,t.wMilliseconds,msg);
 logWrite512(line);
}
static void logClose512(void){
 if(!logFile512)return;
 log512(L"Запись завершена");
 if(logFile512)CloseHandle(logFile512);
 logFile512=NULL;
}
static int logOpen512(const wchar_t*path){
 if(logFile512||!path||wcslen(path)>=MAX_PATH||wcslen(path)<8||path[1]!=L':'||path[2]!=L'\\'||wcschr(path+2,L':')||lstrcmpiW(path+wcslen(path)-4,L".txt"))return 0;
 wchar_t root[4]={path[0],L':',L'\\',0};
 UINT drive=GetDriveTypeW(root);
 if(drive!=DRIVE_FIXED&&drive!=DRIVE_REMOVABLE)return 0;
 HANDLE f=CreateFileW(path,GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
 if(f==INVALID_HANDLE_VALUE)return 0;
 if(GetFileType(f)!=FILE_TYPE_DISK){CloseHandle(f);return 0;}
 logFile512=f;
 if(!logWrite512(L"\xfeff" APP L"    /    Журнал действий\r\n"))return 0;
 log512(L"Запись включена");
 return logFile512!=NULL;
}