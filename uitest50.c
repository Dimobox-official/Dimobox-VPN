#define WinMain DisabledMain
#include "client.c"
#undef WinMain
static int contains50(HMENU m,int id){
 for(int i=0;i<GetMenuItemCount(m);i++){
  HMENU sub=GetSubMenu(m,i);
  if(sub?contains50(sub,id):GetMenuItemID(m,i)==id)return 1;
 }
 return 0;
}
int main(void){
 wchar_t key[128];swprintf(key,128,L"Software\\DimoboxTest_%lu_%lu",GetCurrentProcessId(),GetTickCount());
 run46=key;
 for(int i=1;i<=255;i++){
  if(!startFlags50(i)||startFlags50(-1)!=(i==128?0:i))return 1;
 }
 if(!startFlags50(4)||!auto46(1)||startFlags50(-1)!=6||!auto46(0)||startFlags50(-1)!=4)return 2;
 if(!startFlags50(0)||startFlags50(-1))return 3;
 RegDeleteKeyW(HKEY_CURRENT_USER,key);
 win=CreateWindowW(L"STATIC",L"",0,0,0,0,0,NULL,NULL,GetModuleHandleW(NULL),NULL);
 if(!win)return 4;
 const char*links[]={"quattro://import/https%3A%2F%2Fexample.invalid%2Fdemo","happ://add/https://example.invalid/demo","dimobox://import/https://example.invalid/demo","v2raytun://import/https://example.invalid/demo","incy://import/https://example.invalid/demo",NULL};
 for(int i=0;links[i];i++){
  if(!acceptLink50(links[i],strlen(links[i])+1)||strcmp(pendingLink50,"https://example.invalid/demo"))return 5;
  free(pendingLink50);pendingLink50=NULL;
 }
 const char*bad[]={"file:///tmp/x","dimobox://import/--startup 255","dimobox://import/https%3a%2f%2fx%0a","happ://crypt/xyz","https://demo.invalid/\" --test","dimobox://import/http://demo.invalid/",NULL};
 for(int i=0;bad[i];i++)if(acceptLink50(bad[i],strlen(bad[i])+1))return 6;
 HWND dialog=CreateDialogW(GetModuleHandleW(NULL),MAKEINTRESOURCEW(500),win,prefs50);
 if(!dialog||!GetDlgItem(dialog,508))return 7;
 DestroyWindow(dialog);
 HWND port=CreateDialogW(GetModuleHandleW(NULL),MAKEINTRESOURCEW(700),win,portDlg50);
 if(!port||!GetDlgItem(port,701))return 8;
 DestroyWindow(port);
 count=32;
 int warp=0;HMENU tray=trayBuild50(&warp);
 int expected[]={100,101,102,103,104,105,107,108,109,110,111,112,113,114,115,116,117,118,119,120,121,122,123,124,125,126,127,1,2,3,4,5,10,11,12};
 for(int i=0;i<sizeof(expected)/sizeof(*expected);i++)if(!contains50(tray,expected[i])){printf("missing %d\n",expected[i]);return 9;}
 for(int i=0;i<count;i++)if(!contains50(tray,1000+i))return 10;
 DestroyMenu(tray);DestroyWindow(win);
 puts("tray, port dialog and 32 profiles OK");
 puts("startup combinations, settings dialog, activation links OK");return 0;
}
