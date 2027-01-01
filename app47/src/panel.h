#include <shellapi.h>
#include <tlhelp32.h>
#include "mbedtls/sha256.h"
#define INK RGB(239,249,255)
#define DIM RGB(165,193,215)
#define AQUA RGB(82,229,191)
#define NAVY RGB(25,33,49)
static HBRUSH bg;
static int tgPort=1443;
static int tailActive;
static HFONT mid,small;static int tg,zap,compat,native64,zapOK,activeUI,hot=-1,armed;
static wchar_t note[512]=L"Выберите способ подключения или откройте сервис без подписки.",base[MAX_PATH+80];
static int compact50,page505,focus510;
static int recording505(void);
static HFONT hero510;
static RECT rects[540];
static void switch505(int page);
static void click505(int id);

static HFONT face(int sz,int weight);
static int width510=928,height510=596;
static int idle(void){return !testing&&!activeUI&&!fetching;}
static int usable(int id){
 if(id==17||id==21)return idle();
 if(id>=12)return 1;
 if(id==11)return idle();
 if(id==5)return activeUI;
 if(id==6)return testing||(idle()&&count);
 if(id==8)return tailActive||idle();
 if(id==7||id==10)return !testing;
 if(!idle())return 0;
 return id==3?source!=NULL:id==4?count>0:1;
}
static void enable(void){EnableWindow(profiles,idle());EnableWindow(portbox,idle());InvalidateRect(win,NULL,FALSE);}
static void say(const wchar_t*t){lstrcpynW(note,t,512);enable();}
static void printAt(HDC d,HFONT f,COLORREF c,int x,int y,int w,int h,const wchar_t*s,int align){
 RECT r={x,y,x+w,y+h};SelectObject(d,f);SetTextColor(d,c);SetBkMode(d,TRANSPARENT);
 DrawTextW(d,s,-1,&r,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX|align);
}
static void tile(HDC d,RECT r,int radius,COLORREF c,COLORREF border){
 HBRUSH b=CreateSolidBrush(c);HPEN p=CreatePen(PS_SOLID,1,border);HGDIOBJ a=SelectObject(d,b),z=SelectObject(d,p);
 RoundRect(d,r.left,r.top,r.right,r.bottom,radius,radius);SelectObject(d,a);SelectObject(d,z);DeleteObject(b);DeleteObject(p);
}
static void row(DRAWITEMSTRUCT*o){
 if(o->itemID==(UINT)-1||o->itemID>=(unsigned)count)return;
 int i=o->itemID;RECT r=o->rcItem;HDC d=o->hDC;FillRect(d,&r,bg);
 int sel=o->itemState&ODS_SELECTED;r.bottom-=3;
 if(sel)tile(d,r,13,RGB(27,65,88),RGB(45,133,150));
 wchar_t fallback[280],ping[44],detail[340];const wchar_t*line=display513(arr+i,fallback);
 if(*arr[i].title)swprintf(detail,340,L"%ls   /   %hs:%d",labeltype(arr+i),arr[i].host,arr[i].port);
 printAt(d,mid,sel?AQUA:INK,r.left+11,r.top+3,r.right-r.left-120,21,line,0);
 printAt(d,small,DIM,r.left+11,r.top+23,r.right-r.left-120,17,*arr[i].title?detail:labeltype(arr+i),0);
 if(ms[i]>=0)swprintf(ping,44,L"%d мс",ms[i]);else wcscpy(ping,ms[i]==-1?L"Ядро":ms[i]==-4?L"Порт":ms[i]==-5?L"SOCKS":ms[i]==-6?L"Связь":ms[i]==-7?L"TLS":ms[i]==-8?L"HTTP":ms[i]==-2?L"Тест…":L"—");
 printAt(d,font,ms[i]>=0?AQUA:(ms[i]==-1||ms[i]<=-4)?RGB(253,168,132):DIM,r.right-90,r.top+6,78,32,ping,DT_RIGHT);
}
#define SURFACE RGB(27,36,53)
#define OUTLINE RGB(48,61,83)
#define CANVAS RGB(18,24,37)
static void stroke505(HDC d,int x,int y,int x2,int y2,COLORREF c,int size){
 HPEN p=CreatePen(PS_SOLID,size,c);HGDIOBJ old=SelectObject(d,p);
 MoveToEx(d,x,y,NULL);LineTo(d,x2,y2);SelectObject(d,old);DeleteObject(p);
}
static void shield505(HDC d,int x,int y,int filled){
 POINT pts[]={{x,y-15},{x+13,y-10},{x+12,y+3},{x+8,y+10},{x,y+16},{x-8,y+10},{x-12,y+3},{x-13,y-10},{x,y-15}};
 HPEN p=CreatePen(PS_SOLID,2,filled?AQUA:DIM);HGDIOBJ old=SelectObject(d,p);
 Polyline(d,pts,9);SelectObject(d,old);DeleteObject(p);
 if(filled){stroke505(d,x-6,y,x-1,y+5,AQUA,2);stroke505(d,x-1,y+5,x+6,y-5,AQUA,2);}
 else stroke505(d,x-5,y,x+6,y,DIM,2);
}
