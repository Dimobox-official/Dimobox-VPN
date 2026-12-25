#include <shellapi.h>
#include <tlhelp32.h>
#include "mbedtls/sha256.h"
#define INK RGB(239,249,255)
#define DIM RGB(165,193,215)
#define AQUA RGB(83,239,210)
#define NAVY RGB(16,31,54)
static HBITMAP sky;static HBRUSH bg;
static int tgPort=1443;
static int tailActive;
static HFONT mid,small;static int tg,zap,compat,native64,zapOK,activeUI,hot=-1,speed[17],tick,armed;
static wchar_t note[512]=L"Добавьте ссылку или выберите файл подписки.",base[MAX_PATH+80];
static wchar_t* names[]={L"",L"+   Вставить",L"Файл",L"Обновить",L"Подключить",L"Отключить",L"Тест всех",L"TG WS Proxy",L"Tailscale",L"Cloudflare WARP",L"Хостинг",L"Режим",L"Zapret XP  ›",L"Radmin VPN",L"Драйверы   ›",L"Запись и скриншоты   ›",L"Настройки   ›"};
static int compact50;
static RECT rects[]={{0},{241,17,347,49},{352,17,415,49},{420,17,505,49},{406,247,590,285},{406,247,590,285},{278,80,367,110},{14,310,158,380},{163,310,307,380},{312,310,456,380},{510,17,601,49},{399,78,593,107},{150,80,269,110},{461,310,606,380},{14,386,177,420},{183,386,423,420},{429,386,606,420}};
static int idle(void){return !testing&&!activeUI&&!fetching;}
static int usable(int id){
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
static int hit(POINT p){
 for(int i=1;i<=16;i++)if((i!=4||!activeUI)&&usable(i)&&PtInRect(rects+i,p))return i;return -1;
}
static void row(DRAWITEMSTRUCT*o){
 if(o->itemID==(UINT)-1||o->itemID>=(unsigned)count)return;
 int i=o->itemID;RECT r=o->rcItem;HDC d=o->hDC;FillRect(d,&r,bg);
 int sel=o->itemState&ODS_SELECTED;r.bottom-=3;
 if(sel)tile(d,r,13,RGB(27,65,88),RGB(45,133,150));
 wchar_t line[300],ping[44];swprintf(line,300,L"%hs:%d",arr[i].host,arr[i].port);
 printAt(d,mid,sel?AQUA:INK,r.left+11,r.top+3,218,21,line,0);
 printAt(d,small,DIM,r.left+11,r.top+23,218,17,labeltype(arr+i),0);
 if(ms[i]>=0)swprintf(ping,44,L"%d мс",ms[i]);else wcscpy(ping,ms[i]==-1?L"Ядро":ms[i]==-4?L"Порт":ms[i]==-5?L"SOCKS":ms[i]==-6?L"Связь":ms[i]==-7?L"TLS":ms[i]==-8?L"HTTP":ms[i]==-2?L"Тест…":L"—");
 printAt(d,font,ms[i]>=0?AQUA:(ms[i]==-1||ms[i]<=-4)?RGB(253,168,132):DIM,r.right-90,r.top+6,78,32,ping,DT_RIGHT);
}
static void paint(HWND h){
 PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps),d=CreateCompatibleDC(dc),src=CreateCompatibleDC(dc);
 HBITMAP b=CreateCompatibleBitmap(dc,620,462);HGDIOBJ old=SelectObject(d,b),oldS=SelectObject(src,sky);
 BitBlt(d,0,0,620,424,src,0,0,SRCCOPY);
 printAt(d,big,INK,76,8,159,30,L"Dimobox",0);printAt(d,small,AQUA,78,35,155,17,L"V P N   C L I E N T    /   5.0",0);
 wchar_t s[128];swprintf(s,128,L"Профили   ·   %d",count);printAt(d,mid,INK,28,80,188,30,s,0);
 if(!count){
  printAt(d,mid,INK,30,151,334,30,L"Добавьте первый сервер",DT_CENTER);
  printAt(d,font,DIM,30,187,334,24,L"Ссылка, подписка HTTPS или файл",DT_CENTER);
  printAt(d,small,AQUA,28,222,336,20,L"VLESS   /   VMess   /   TUIC   /   AnyTLS   /   HY2   /   SS",DT_CENTER);
 }
 printAt(d,mid,INK,408,80,177,25,tapMode==2?L"Весь IPv4   ›":tapMode?L"TAP + прокси   ›":L"Локальный прокси   ›",DT_CENTER);
 for(int j=0;j<42;j++){
  double a=6.283185307*j/42;int x=498+(int)(32*sin(a)),y=142-(int)(32*cos(a));
  int k=(tick/2+42-j)%42;
  COLORREF cc=activeUI||testing||fetching?(k<10?AQUA:RGB(23,136,157)):RGB(63,107,139);
  tile(d,(RECT){x-2,y-2,x+3,y+3},5,cc,cc);
 }
 printAt(d,mid,activeUI?AQUA:INK,464,124,68,35,testing?L"Тест":fetching?L"…":activeUI?L"Вкл":L"Выкл",DT_CENTER);
 printAt(d,font,DIM,404,178,188,23,activeUI?(legacy50()&&!box?L"SOCKS5":L"SOCKS5 + HTTP"):L"SOCKS5   /   127.0.0.1",DT_CENTER);
 printAt(d,font,INK,425,207,65,24,L"Порт",0);
 for(int i=1;i<=16;i++){
  if(i==11)continue;
  if((i==4&&activeUI)||(i==5&&!activeUI))continue;
  RECT r=rects[i];int v=speed[i],en=usable(i),main=i==4||i==5,card=(i>=7&&i<=9)||i==13;
  COLORREF c=!en?RGB(34,54,76):main?(activeUI?RGB(255,172,140):RGB(75+v,226,207)):RGB(28+v/3,58+v/2,85+v/2);
  if(i==7){RECT band={0,304,620,384};FillRect(d,&band,bg);}
  if(card)c=RGB(21+v/3,48+v/2,75+v/2);
  tile(d,r,card?26:16,c,hot==i?AQUA:main&&en?c:RGB(47,83,108));
  if(card){
   int x=r.left+8;int online=i==13?0:i==7?tg==2:i==8?tsOnline:!tailActive&&activeUI&&(unsigned)SendMessageW(profiles,LB_GETCURSEL,0,0)<(unsigned)count&&arr[SendMessageW(profiles,LB_GETCURSEL,0,0)].proto==WG;
   COLORREF dot=online?AQUA:i==9?RGB(255,175,96):RGB(102,170,235);
   tile(d,(RECT){x,329-13*compact50,x+9,338-13*compact50},9,dot,dot);
   printAt(d,mid,INK,x+13,321-13*compact50,119,24,names[i],0);
   const wchar_t*sub=i==13?L"OpenRad   ›":i==7?(tg==2?(tgPort==1444?L"Стоп   ·   1444":L"Стоп   ·   1443"):tg?L"Запуск…":L"Запустить   ›"):
   i==8?(tailActive?L"Остановить":L"Ключ сети   ›"):L"Подключить   ›";
   printAt(d,small,DIM,x,346-22*compact50,128,23,sub,0);
  }else printAt(d,main?mid:font,!en?RGB(133,157,179):main?NAVY:INK,r.left,r.top,r.right-r.left,r.bottom-r.top,i==12&&zRunning?L"Zapret XP   •   вкл":i==6&&testing?L"Отменить":names[i],DT_CENTER);
 }
 RECT footer={0,423-30*compact50,620,462};FillRect(d,&footer,bg);
 printAt(d,font,DIM,17,425-32*compact50,586,compact50?21:31,note,0);
 BitBlt(dc,0,0,620,462,d,0,0,SRCCOPY);
 SelectObject(d,old);SelectObject(src,oldS);DeleteObject(b);DeleteDC(d);DeleteDC(src);EndPaint(h,&ps);
}



















