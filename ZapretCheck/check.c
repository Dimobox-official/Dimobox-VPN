// Read-only compatibility report. Only fixed labels and numeric results leave this module.
#define WIN32_LEAN_AND_MEAN
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <wincrypt.h>
#include <winsvc.h>
#include <commdlg.h>
#include <stdio.h>
#include <wchar.h>
#include <stdarg.h>

static const char* clients[]={
 "3AD746360FE8FEB18E6636DA9B018FF62BAD7AB083A322A01F4E8D1A46F62FE3",
 "1C7BD952DA73234F1B126BFEB9FB15FF2872BCD5DCE4DFE88C62875B7ED608BD",
 "2D9D1E0EA85F8FD0E481E24AC92B3AB0EE3E7D8517525BE72A5ED48BAE2E5CFC",
 "47FA1B1EDE893E82D00BB681B65E1A304150805E8312C9E3131AB582AB6AFF31",
 "48E9B9950331C6BFE9707FCF4B24DD49E59A3CD4E30453F578C9311ADFE4A7A5"};
#define CHECK_STANDALONE
#include "../app47/src/zreport511.h"
typedef struct { wchar_t root[MAX_PATH];int label; } Folder;
static Folder folders[12];
static int folderCount;
static Report report;
static void refresh(HWND h){
 int sel=(int)SendDlgItemMessageW(h,101,CB_GETCURSEL,0,0);
 Folder *f=sel>=0&&sel<folderCount?folders+sel:NULL;
 makeReport(f?f->root:NULL,f?f->label:0,environment(),&report);
 SetDlgItemTextW(h,102,report.text);SetDlgItemTextW(h,103,report.summary);
 SetDlgItemTextW(h,105,L"Копировать отчёт");
}
static int addFolder(HWND h,const wchar_t*path,int label){
 if(!localDirectory(path))return -1;
 for(int i=0;i<folderCount;i++)if(!lstrcmpiW(folders[i].root,path))return i;
 wchar_t exe[MAX_PATH+45];swprintf(exe,MAX_PATH+45,L"%ls\\DimoboxVPNClient.exe",path);
 if(!localFile(exe)||folderCount>=12)return -1;
 int idx=folderCount++;
 lstrcpyW(folders[idx].root,path);folders[idx].label=label;
 wchar_t title[128];
 if(label)swprintf(title,128,L"Dimobox VPN 5.%d.%d",label/10%10,label%10);
 else swprintf(title,128,L"Выбранная папка %d",idx+1);
 SendDlgItemMessageW(h,101,CB_ADDSTRING,0,(LPARAM)title);
 return idx;
}
static void listClients(HWND h){
 for(int i=511;i>=504;i--){
  HKEY key;wchar_t path[MAX_PATH]={0},name[160];
  swprintf(name,160,L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\DimoboxVPN%d",i);
  if(RegOpenKeyExW(HKEY_CURRENT_USER,name,0,KEY_QUERY_VALUE,&key))continue;
  DWORD type=0,n=sizeof path;
  LONG rc=RegQueryValueExW(key,L"InstallLocation",NULL,&type,(BYTE*)path,&n);
  RegCloseKey(key);if(!rc&&type==REG_SZ&&n<sizeof path&&n>=2&&!(n%2)&&path[n/2-1]==0)addFolder(h,path,i);
 }
 wchar_t exe[MAX_PATH];DWORD n=GetModuleFileNameW(NULL,exe,MAX_PATH);
 if(n&&n<MAX_PATH&&wcsrchr(exe,L'\\')){*wcsrchr(exe,L'\\')=0;addFolder(h,exe,0);}
 if(folderCount)SendDlgItemMessageW(h,101,CB_SETCURSEL,0,0);
 refresh(h);
}
static void choose(HWND h){
 wchar_t exe[MAX_PATH]={0};
 OPENFILENAMEW dialog={0};dialog.lStructSize=sizeof dialog;dialog.hwndOwner=h;
 dialog.lpstrTitle=L"Выберите установленный DimoboxVPNClient.exe";
 dialog.lpstrFilter=L"Dimobox VPN\0DimoboxVPNClient.exe\0\0";
 dialog.lpstrFile=exe;dialog.nMaxFile=MAX_PATH;dialog.Flags=OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR|OFN_DONTADDTORECENT|OFN_PATHMUSTEXIST;
 if(!GetOpenFileNameW(&dialog))return;
 wchar_t *end=wcsrchr(exe,L'\\');int idx=-1;
 if(end&&!lstrcmpiW(end+1,L"DimoboxVPNClient.exe")){*end=0;idx=addFolder(h,exe,0);}
 if(idx<0){MessageBoxW(h,L"Нужна локальная папка с файлом DimoboxVPNClient.exe. Сетевые папки и ссылки не поддерживаются.",L"Проверка Zapret",MB_ICONINFORMATION);return;}
 SendDlgItemMessageW(h,101,CB_SETCURSEL,idx,0);refresh(h);
}
static INT_PTR CALLBACK procedure(HWND h,UINT msg,WPARAM wp,LPARAM lp){
 (void)lp;
 if(msg==WM_INITDIALOG){
  SendMessageW(h,WM_SETICON,ICON_SMALL,(LPARAM)LoadIconW(GetModuleHandleW(NULL),MAKEINTRESOURCEW(1)));
  listClients(h);return TRUE;
 }
 if(msg==WM_CLOSE||(msg==WM_COMMAND&&LOWORD(wp)==IDCANCEL)){EndDialog(h,0);return TRUE;}
 if(msg!=WM_COMMAND)return FALSE;
 switch(LOWORD(wp)){
 case 101:if(HIWORD(wp)==CBN_SELCHANGE)refresh(h);return TRUE;
 case 104:choose(h);return TRUE;
 case 105:
  if(copyReport(h,&report))SetDlgItemTextW(h,105,L"Скопировано");
  else MessageBoxW(h,L"Не удалось скопировать отчёт. Его можно выделить вручную.",L"Проверка Zapret",MB_ICONINFORMATION);
  return TRUE;
 case 106:refresh(h);return TRUE;
 }
 return FALSE;
}
#ifndef CHECK_TEST
int WINAPI WinMain(HINSTANCE h,HINSTANCE prev,LPSTR args,int show){
 (void)prev;(void)args;(void)show;
 SetErrorMode(SEM_FAILCRITICALERRORS);
 return (int)DialogBoxW(h,MAKEINTRESOURCEW(100),NULL,procedure);
}
#endif
