#define _WIN32_WINNT 0x0501
#include <windows.h>
#include <stdio.h>
#include <wchar.h>
static HANDLE peerRead;
static int tailActive;
#include "app47/src/devices47.h"
int main(){
 FILE*f=fopen("tslab47/box.out","r");char s[4096];if(!f)return 1;
 while(fgets(s,sizeof s,f)){s[strcspn(s,"\r\n")]=0;peerParse(s);}
 fclose(f);if(deviceCount!=2||!*localIP)return 2;
 WNDCLASSW c={0};c.hInstance=GetModuleHandleW(NULL);c.lpszClassName=L"TestPeers";c.lpfnWndProc=deviceProc47;RegisterClassW(&c);
 HWND w=CreateWindowW(c.lpszClassName,L"Tests",WS_OVERLAPPEDWINDOW,0,0,565,380,NULL,NULL,c.hInstance,NULL);
 if(!w||!chosen47()||!chosen47()->self)return 3;
 SetWindowTextW(peerSearch,L"OTHER");
 if(!chosen47()||chosen47()->self||SendMessageW(peerList,LB_GETCOUNT,0,0)!=1)return 4;
 SetWindowTextW(peerSearch,L"100.64.");if(SendMessageW(peerList,LB_GETCOUNT,0,0)!=2)return 5;
 peerReset();if(deviceCount||localIP[0]||chosen47())return 6;
 DestroyWindow(w);puts("peer list, self IP, search and disconnect OK");return 0;
}
