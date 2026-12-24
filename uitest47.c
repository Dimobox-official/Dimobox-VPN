#define _WIN32_WINNT 0x0501
#include <windows.h>
#include <stdio.h>
#include <wchar.h>
static HANDLE peerRead;
static int tailActive;
#include "app47/src/devices47.h"
int main(){
 char lines[][256]={"TS-BEGIN","S\ttrue\t100.64.0.1\tfd00::1\tdimobox\tdimobox.test\twindows","P\tfalse\t100.64.0.2\tfd00::2\tother\tother.test\twindows","TS-END"};
 for(int i=0;i<4;i++)peerParse(lines[i]);
 if(deviceCount!=2||!*localIP)return 2;
 WNDCLASSW c={0};c.hInstance=GetModuleHandleW(NULL);c.lpszClassName=L"TestPeers";c.lpfnWndProc=deviceProc47;RegisterClassW(&c);
 HWND w=CreateWindowW(c.lpszClassName,L"Tests",WS_OVERLAPPEDWINDOW,0,0,565,380,NULL,NULL,c.hInstance,NULL);
 if(!w||!chosen47()||!chosen47()->self)return 3;
 SetWindowTextW(peerSearch,L"OTHER");
 if(!chosen47()||chosen47()->self||SendMessageW(peerList,LB_GETCOUNT,0,0)!=1)return 4;
 SetWindowTextW(peerSearch,L"100.64.");if(SendMessageW(peerList,LB_GETCOUNT,0,0)!=2)return 5;
 peerReset();if(deviceCount||localIP[0]||chosen47())return 6;
 DestroyWindow(w);puts("peer list, self IP, search and disconnect OK");return 0;
}

