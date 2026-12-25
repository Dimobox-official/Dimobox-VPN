#define wmain disabledMain
#include "app47/src/drivers.cpp"
#undef wmain
static int cmd;
static bool tick;
static VOID CALLBACK choose(HWND,UINT,UINT_PTR timer,DWORD){
 HWND h=GetActiveWindow();
 if(!h||!GetDlgItem(h,402))return;
 KillTimer(NULL,timer);
 if(tick)CheckDlgButton(h,402,BST_CHECKED);
 PostMessageW(h,WM_COMMAND,cmd,0);
}
int wmain(){
 if(!riskTests())return 20;
 for(int k=0;k<4;k++){
 cmd=k==0?IDNO:k==1?IDCANCEL:IDYES;tick=k!=2;
 if(!SetTimer(NULL,0,50,choose))return 21;
 int r=permission(L"Test package",L"Net",L"Test NIC",true,false,false);
 if(r!=cmd||allowSession!=(k==3))return 22+k;
 }
 if(permission(L"other",L"System",L"test",true,false,false)!=IDYES)return 26;
 allowSession=false;
 if(!needsPrompt(L"Net",false,false,true))return 27;
 puts("skip, cancel, install once, install all, session reset OK");return 0;
}
