/* Resource and local profile integration tests. No registration, user data or network. */
#define WinMain DisabledMain
#include "client.c"
#undef WinMain
int main(void){
 HINSTANCE h=GetModuleHandleW(NULL);
 win=CreateWindowW(L"STATIC",L"",0,0,0,0,0,NULL,NULL,h,NULL);
 size510(940,606);fonts510();
 portbox=control(L"EDIT",L"10808",11,0,0,0,0,ES_NUMBER);
 profiles=control(L"LISTBOX",L"",0,0,0,0,0,LBS_NOTIFY);
 char *buf=NULL;
 HWND input=CreateDialogParamW(h,MAKEINTRESOURCEW(810),win,inputDialog510,(LPARAM)&buf);
 if(!input||!GetDlgItem(input,811)||!GetDlgItem(input,812)||!GetDlgItem(input,IDOK))return 1;
 if(SendDlgItemMessageW(input,811,EM_GETLIMITTEXT,0,0)!=CAP+1)return 2;
 HWND boxInput=GetDlgItem(input,811);
 wchar_t *large=calloc(CAP/2+3,sizeof(wchar_t));
 if(!large)return 3;
 for(int i=0;i<CAP/2+1;i++)large[i]=L'ю';
 SetWindowTextW(boxInput,large);free(large);
 if(!encodeInput510(boxInput,&buf)||buf)return 4;
 SetWindowTextW(boxInput,L"trojan://demo@example.invalid:443?security=tls&type=ws&path=%2Fdemo\r\nss://YWVzLTEyOC1nY206ZGVtbw@example.invalid:444");
 if(encodeInput510(boxInput,&buf)||!buf)return 5;
 DestroyWindow(input);
 switch505(5);import(buf);
 if(page505||count!=2||activeUI||fetching||arr[0].proto!=TR||arr[1].proto!=SS)return 6;
 if(SendMessageW(profiles,LB_GETCURSEL,0,0)!=0||SendMessageW(profiles,LB_GETCOUNT,0,0)!=2)return 7;
 import(strdup("invalid profile"));
 if(count!=2||arr[0].proto!=TR||arr[1].proto!=SS)return 8;
 click505(31);
 if(page505!=1||(GetWindowLongW(profiles,GWL_STYLE)&WS_VISIBLE))return 9;
 Profile tunnel={0};tunnel.proto=WG;tunnel.port=51820;strcpy(tunnel.host,"example.invalid");
 if(!addDevice(&tunnel)||count!=3||page505||SendMessageW(profiles,LB_GETCURSEL,0,0)!=2)return 10;
 if(!(GetWindowLongW(profiles,GWL_STYLE)&WS_VISIBLE))return 11;
 HWND port=CreateDialogW(h,MAKEINTRESOURCEW(700),win,portDlg50);
 if(!port||GetDlgItemInt(port,701,NULL,FALSE)!=10808)return 12;
 SetDlgItemInt(port,701,23456,FALSE);SendMessageW(port,WM_COMMAND,IDOK,0);
 if(GetDlgItemInt(win,11,NULL,FALSE)!=23456)return 13;
 DestroyWindow(port);
 HWND route=CreateDialogW(h,MAKEINTRESOURCEW(200),win,routeDlg);
 if(!route||!IsDlgButtonChecked(route,202))return 14;
 CheckRadioButton(route,202,204,204);SendMessageW(route,WM_COMMAND,IDCANCEL,0);DestroyWindow(route);
 if(tapMode!=0)return 15;
 HWND prefs=CreateDialogW(h,MAKEINTRESOURCEW(500),win,prefs50);
 if(!prefs||!GetDlgItem(prefs,501)||!GetDlgItem(prefs,508))return 16;
 DestroyWindow(prefs);
 MSG msg={win,WM_KEYDOWN,VK_RETURN};
 focus510=33;
 if(!key510(&msg)||page505!=3)return 17;
 focus510=32;msg.wParam=VK_SPACE;
 if(!key510(&msg)||page505!=2)return 18;
 msg.wParam=VK_ESCAPE;
 if(!key510(&msg)||page505!=0)return 19;
 if(!zLoaderHint510(0xc0000135UL,1)||!zLoaderHint510(0xc0000139UL,1)||zLoaderHint510(0,0))return 20;
 puts("OK: 4 dialogs, UTF-8 limit, 2-profile import, list retention and navigation, local port, route cancel, Enter/Space/Esc, loader errors");
 return 0;
}
