// In-memory substitutes only. Test code never changes Windows startup.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <wchar.h>
static wchar_t stored[512],testexe[]=L"C:\\Demo path\\DimoboxVPNClient.exe";
static DWORD storedSize;
static DWORD path46(HMODULE h,wchar_t*buf,DWORD size){wcscpy(buf,testexe);return wcslen(testexe);}
static LONG read46(HKEY key,const wchar_t*name,DWORD*r,DWORD*type,BYTE*data,DWORD*n){
 if(!storedSize||storedSize>*n)return 2;*type=REG_SZ;*n=storedSize;memcpy(data,stored,*n);return 0;
}
static LONG save46(HKEY k,const wchar_t*name,DWORD r,DWORD type,const BYTE*data,DWORD n){
 if(type!=REG_SZ||n>sizeof stored||wcscmp(name,L"DimoboxZapretXP46"))return 1;
 memcpy(stored,data,n);storedSize=n;return 0;
}
#define RegQueryValueExW read46
#define RegSetValueExW save46
#define GetModuleFileNameW path46
#define RegCreateKeyExW(...) 0
#define RegOpenKeyExW(...) 0
#define RegCloseKey(...) 0
#define RegDeleteValueW(...) (storedSize=0,0)
#include "regpart.h"
int main(void){
 if(auto46(-1)||!auto46(1)||!auto46(-1)||wcscmp(stored,L"\"C:\\Demo path\\DimoboxVPNClient.exe\" --zap-start"))return 1;
 puts("quoted startup command, opt-in and readback OK");
 stored[1]='D';if(auto46(-1))return 2;
 if(!auto46(1)||!auto46(0)||auto46(-1))return 3;
 puts("different path, removal and disabled state OK");return 0;
}
