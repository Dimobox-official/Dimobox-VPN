#define wmain toolmain
#include "drivers.cpp"
#undef wmain
int wmain(){
 manual50=true;readonly50=true;
 HWND h=CreateDialogW(GetModuleHandleW(NULL),MAKEINTRESOURCEW(600),NULL,manualProc50);
 if(!h)return 1;
 LRESULT count=SendDlgItemMessageW(h,601,CB_GETCOUNT,0,0);
 if(count<1)return 2;
 SetDlgItemTextW(h,602,L"review50");
 search50(h);
 printf("%ld devices, %u INF files, %u errors, best=%d\n",(long)count,found,errors,best50);
 int ret=found==2&&best50==-1&&!IsWindowEnabled(GetDlgItem(h,605))?0:3;
 DestroyWindow(h);return ret;
}
