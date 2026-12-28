#define WinMain DisabledMain
#include "client.c"
#undef WinMain
static int checkPage(int k){
 switch505(k);
 if(!k)for(int j=0;j<5;j++){
  RECT r=rects[pages505[0][j]];
  if(IsRectEmpty(&r)||r.top<225+listHeight506()||r.bottom>(compact50?376:422))return 6;
 }
 for(int i=1;i<=26;i++){
  RECT r=rects[i];if(IsRectEmpty(&r))continue;
  if(r.left<0||r.right>620||r.top<0||r.bottom>(compact50?376:422))return 1;
  for(int j=i+1;j<=26;j++){RECT q;if(IntersectRect(&q,&r,&rects[j]))return 2;}
  POINT p={(r.left+r.right)/2,(r.top+r.bottom)/2};
  if(usable(i)&&hit(p)!=i)return 3;
 }
 return 0;
}
static void snapshot(int n){
 int height=compact50?416:462;
 HDC scr=GetDC(NULL),d=CreateCompatibleDC(scr);void *bits;
 BITMAPINFO info={0};info.bmiHeader=(BITMAPINFOHEADER){sizeof(BITMAPINFOHEADER),620,-height,1,32,BI_RGB};
 HBITMAP image=CreateDIBSection(scr,&info,DIB_RGB_COLORS,&bits,NULL,0);HGDIOBJ prev=SelectObject(d,image);
 draw505(d);
 if(count&&!page505)for(int j=0;j<listHeight506()/45;j++){
 DRAWITEMSTRUCT o={0};o.hDC=d;o.itemID=j;o.itemState=j?0:ODS_SELECTED;
 o.rcItem=(RECT){20,225+j*45,600,270+j*45};row(&o);}
 GdiFlush();
 char path[40];sprintf(path,"preview%d.bmp",n);FILE *out=fopen(path,"wb");
 BITMAPFILEHEADER fh={0x4d42,54+620*height*4,0,0,54};fwrite(&fh,14,1,out);fwrite(&info,40,1,out);fwrite(bits,620*height*4,1,out);fclose(out);
 SelectObject(d,prev);DeleteObject(image);DeleteDC(d);ReleaseDC(NULL,scr);
}
int main(void){
 win=CreateWindowW(L"STATIC",L"",0,0,0,0,0,NULL,NULL,GetModuleHandleW(NULL),NULL);
 font=face(14,400);big=face(21,700);mid=face(14,700);small=face(12,400);bg=CreateSolidBrush(NAVY);
 portbox=control(L"EDIT",L"10808",11,0,0,0,0,ES_NUMBER);
 profiles=control(L"LISTBOX",L"",0,0,0,0,0,LBS_NOTIFY);
 int warp=0;HMENU root=trayBuild50(&warp);
 int required[]={158,151,152,153,154,155,156,157,104,128,129,130,110,111,112,105,125,126,117,127,109,124,1,2,3,4,5,10,11,12,113,114,115,116,118,119,120};
 for(int i=0;i<sizeof required/sizeof required[0];i++)if(!parent505(root,required[i]))return 10;
 DestroyMenu(root);
 for(int c=0;c<=1;c++){
 compact50=c;count=0;source=NULL;activeUI=0;
 for(int k=0;k<3;k++){int e=checkPage(k);if(e)return e;snapshot(4*c+k);}
 count=3;source="https://example.invalid/";
 for(int j=0;j<count;j++){sprintf(arr[j].host,"server-%d.example.org",j+1);arr[j].port=443;ms[j]=42+j*31;}
 if(checkPage(0))return 4;snapshot(4*c+3);
 activeUI=1;if(checkPage(0)||hit((POINT){430,120})!=5)return 5;
 }
 puts("Navigation, menus and layout OK");return 0;
}
