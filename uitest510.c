// Offline Windows regression tests. Place the executable next to Flowseal/bin/winws2.exe.
// The file is detected by name only. No driver, network connection or UAC prompt is started.
#define WinMain DisabledMain
#include "client.c"
#undef WinMain
static int visits[540],pagesTested,buttonsTested;
static int checkPage(int k){
 click505(30+k);
 if(page505!=k)return 1;
 dashboard510(NULL);
 if(!num510||num510>=96)return 2;
 RECT list=list510();
 for(int i=0;i<num510;i++){
  int id=ids510[i];
  if(id<1||id>=540)return 3;
  RECT r=rects[id],cross;
  if(IsRectEmpty(&r)||r.left<0||r.right>width510||r.top<0||r.bottom>height510)return 4;
  if(!k&&count&&IntersectRect(&cross,&list,&r))return 5;
  for(int j=0;j<i;j++)if(IntersectRect(&cross,&r,&rects[ids510[j]])){
   printf("Overlap %d %d\n",id,ids510[j]);return 6;
  }
  POINT pt={(r.left+r.right)/2,(r.top+r.bottom)/2};
  if(hit(pt)!=(valid510[id]?id:-1))return 7;
  if(!caption510[id][0])return 8;
  visits[id]++;buttonsTested++;
 }
 if(k==0&&(!valid510[activeUI?5:count?4:158]&&!testing&&!fetching))return 9;
 if(k==3)for(int j=0;j<FLOW_COUNT;j++)if(valid510[500+j]!=!!(flowReady510&&!zTesting))return 10;
 pagesTested++;return 0;
}
static int preview510(int n){
 int w=width510,h=height510;
 HDC scr=GetDC(NULL),d=CreateCompatibleDC(scr);void *bits=NULL;
 BITMAPINFO info={0};info.bmiHeader=(BITMAPINFOHEADER){sizeof(BITMAPINFOHEADER),w,-h,1,32,BI_RGB};
 HBITMAP image=CreateDIBSection(scr,&info,DIB_RGB_COLORS,&bits,NULL,0);HGDIOBJ prev=SelectObject(d,image);
 if(!image||!bits||!prev)return 30;
 draw505(d);
 if(count&&!page505){
  RECT r=list510();fill510(d,r,NAVY);
  for(int j=0;j<count&&r.top+45<=r.bottom;j++,r.top+=45){
   DRAWITEMSTRUCT o={0};o.hDC=d;o.itemID=j;o.itemState=j?0:ODS_SELECTED;
   o.rcItem=(RECT){r.left,r.top,r.right,r.top+45};row(&o);
  }
 }
 GdiFlush();
 char path[40];sprintf(path,"preview%d.bmp",n);FILE *out=fopen(path,"wb");
 if(!out)return 31;
 BITMAPFILEHEADER fh={0x4d42,54+w*h*4,0,0,54};fwrite(&fh,14,1,out);fwrite(&info,40,1,out);fwrite(bits,w*h*4,1,out);fclose(out);
 SelectObject(d,prev);DeleteObject(image);DeleteDC(d);ReleaseDC(NULL,scr);return 0;
}
int main(int argc,char**argv){
 int render=argc==1,noPack=argc>1&&!strcmp(argv[1],"--no-pack");
 for(int j=0;j<3+FLOW_COUNT;j++){
  ZeroMemory(base,sizeof base);
  if(!initFolder510(j)||zChoice!=(noPack&&j>=3?0:j)){printf("Restore failed %d\n",j);return 11;}
 }
 if(!initFolder510(9999)||zChoice!=0)return 12;
 printf("Startup choices 3 + 24 and invalid input OK, pack %d\n",flowReady510);
 win=CreateWindowW(L"STATIC",L"",0,0,0,0,0,NULL,NULL,GetModuleHandleW(NULL),NULL);
 bg=CreateSolidBrush(NAVY);keys50[0]=keys50[1]=1;
 portbox=control(L"EDIT",L"10808",11,0,0,0,0,ES_NUMBER);
 profiles=control(L"LISTBOX",L"",0,0,0,0,0,LBS_NOTIFY);
 if(!win||!portbox||!profiles||GetDlgItemInt(win,11,NULL,FALSE)!=10808)return 13;
 HWND input=CreateWindowExW(0,L"EDIT",L"  ",ES_MULTILINE|WS_CHILD,0,0,0,0,win,NULL,NULL,NULL);
 char*text=NULL;
 if(!input||!encodeInput510(input,&text)||text)return 14;
 SetWindowTextW(input,L"Пример\r\nhttps://example.invalid/");
 if(encodeInput510(input,&text)||!text||strcmp(text,"Пример\r\nhttps://example.invalid/"))return 15;
 free(text);DestroyWindow(input);
 int dims[][2]={{940,606},{610,390},{620,416},{776,530},{754,540},{849,539},{850,540},{940,390}};
 for(int i=0;i<sizeof dims/sizeof dims[0];i++){
  size510(dims[i][0],dims[i][1]);fonts510();
  for(int state=0;state<5;state++){
   count=state?3:0;source=count?"https://example.invalid/":NULL;activeUI=state==2;
   testing=state==3;fetching=state==4;zTesting=testing;zRunning=activeUI?2:0;
   zChoice=!noPack&&state?3:0;
   SendMessageW(profiles,LB_RESETCONTENT,0,0);
   for(int j=0;j<count;j++){
    sprintf(arr[j].host,"server-%d.example.org",j+1);arr[j].port=443;ms[j]=42+j*31;arr[j].proto=j==1?TR:j==2?WG:VM;
    SendMessageW(profiles,LB_ADDSTRING,0,(LPARAM)L"example");
   }
   if(count)SendMessageW(profiles,LB_SETCURSEL,0,0);
   if(!noPack)lstrcpyW(note,!count?L"Выберите способ подключения или откройте сервис без подписки.":activeUI?L"Прокси запущен. Для проверки сервера остановите его и нажмите «Тест всех».":L"Загружено 3 профиля. Выберите сервер для подключения.");
   for(int p=0;p<6;p++){
    int err=checkPage(p);
    if(err){printf("Layout %d x %d state %d page %d error %d\n",width510,height510,state,p,err);return err;}
    if(render&&i<4&&(!state||(!p&&state<3)||(p==3&&state==2))){
     if(preview510(i*10+(!state?p:p==3?8:5+state)))return 16;
    }
   }
   click505(30);click505(53);if(page505!=(count?0:3))return 17;
   MSG back={win,WM_KEYDOWN,VK_ESCAPE};if(!key510(&back)||page505)return 18;
  }
  DeleteObject(font);DeleteObject(big);DeleteObject(mid);DeleteObject(small);DeleteObject(hero510);
 }
 int actions[]={1,2,3,4,5,6,9,11,40,41,42,43,44,45,46,47,48,49,50,51,53,54,56,57,104,105,107,108,109,110,111,112,113,114,115,116,117,118,119,120,124,126,127,128,129,130,151,152,153,154,155,156,157,158,159,530};
 for(int i=0;i<sizeof actions/sizeof actions[0];i++)if(!visits[actions[i]]){printf("Missing button %d\n",actions[i]);return 19;}
 for(int i=0;i<FLOW_COUNT;i++)if(!visits[500+i])return 20;
 DestroyWindow(win);DeleteObject(bg);
 printf("OK: %d layouts, %d controls, manual input, navigation and profile list\n",pagesTested,buttonsTested);
 return 0;
}
