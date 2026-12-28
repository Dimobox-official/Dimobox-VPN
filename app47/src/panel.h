#include <shellapi.h>
#include <tlhelp32.h>
#include "mbedtls/sha256.h"
#define INK RGB(239,249,255)
#define DIM RGB(165,193,215)
#define AQUA RGB(83,239,210)
#define NAVY RGB(16,31,54)
static HBRUSH bg;
static int tgPort=1443;
static int tailActive;
static HFONT mid,small;static int tg,zap,compat,native64,zapOK,activeUI,hot=-1,armed;
static wchar_t note[512]=L"F8   Все команды     ·     Ctrl + 1, 2, 3   Переключение вкладок",base[MAX_PATH+80];
static int compact50;
static int recording505(void);
static int page505;
static RECT rects[27];
static const int pages505[2][5]={{12,7,9,8,13},{16,14,15,10,22}};
static const wchar_t* nav505[]={L"Подключение",L"Сервисы",L"Инструменты"};
static const wchar_t* titles505[2][5]={
 {L"Zapret",L"Telegram",L"Cloudflare WARP",L"Tailscale",L"Radmin VPN"},
 {L"Настройки",L"Драйверы",L"Запись экрана и снимки",L"Хостинг",L"Помощь"}};
static const wchar_t* hints505[2][5]={
 {L"Выбор стратегии и проверка соединения",L"TG WS Proxy и клиент DimoGram",L"Настроить подключение через WireGuard",L"Частная сеть, мой IP и устройства",L"Открыть OpenRad для игры по сети"},
 {L"Режим подключения, порт и автозапуск",L"Проверить обновления или выбрать вручную",L"Запись  Ctrl + Alt + F9      Снимок  Ctrl + Alt + F10",L"Открыть панель домашнего сервера",L"Открыть инструкцию Dimobox VPN"}};
static int listHeight506(void){return compact50?90:135;}
static int barTop506(void){return 225+listHeight506()+22;}
static void layout505(void){
 ZeroMemory(rects,sizeof rects);
 rects[18]=(RECT){216,12,354,49};rects[19]=(RECT){359,12,462,49};rects[20]=(RECT){467,12,600,49};
 if(page505){
  if(page505==1){rects[23]=(RECT){20,66,104,98};rects[24]=(RECT){111,66,195,98};rects[25]=(RECT){202,66,368,98};rects[26]=(RECT){375,66,600,98};}
  for(int j=0;j<5;j++){
   int y=page505==1?104+j*(63-9*compact50):76+j*(69-9*compact50);
   rects[pages505[page505-1][j]]=(RECT){20,y,600,y+(page505==1?58:62)-9*compact50};
  }
  return;
 }
 int bar=barTop506();
 for(int j=0;j<5;j++){
  int x=20+117*j;
  rects[pages505[0][j]]=(RECT){x,bar,x+112,bar+34};
 }
 rects[11]=(RECT){94,123,271,153};rects[21]=(RECT){275,123,389,153};
 rects[activeUI?5:4]=(RECT){410,99,580,144};
 if(count){
  rects[17]=(RECT){477,179,600,214};
  rects[6]=(RECT){351,179,470,214};
  if(source)rects[3]=(RECT){233,179,344,214};
 }else{
  int y=272-compact50*24;
  rects[1]=(RECT){112,y,316,y+42};rects[2]=(RECT){326,y,508,y+42};
 }
}
static void switch505(int page){
 page505=page;hot=-1;armed=0;layout505();
 ShowWindow(profiles,!page&&count?SW_SHOW:SW_HIDE);
 SetFocus(win);InvalidateRect(win,NULL,FALSE);
}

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
static int hit(POINT p){
 layout505();for(int i=1;i<=26;i++)if((i==7||i==8||usable(i))&&PtInRect(rects+i,p))return i;return -1;
}
static void row(DRAWITEMSTRUCT*o){
 if(o->itemID==(UINT)-1||o->itemID>=(unsigned)count)return;
 int i=o->itemID;RECT r=o->rcItem;HDC d=o->hDC;FillRect(d,&r,bg);
 int sel=o->itemState&ODS_SELECTED;r.bottom-=3;
 if(sel)tile(d,r,13,RGB(27,65,88),RGB(45,133,150));
 wchar_t line[300],ping[44];swprintf(line,300,L"%hs:%d",arr[i].host,arr[i].port);
 printAt(d,mid,sel?AQUA:INK,r.left+11,r.top+3,r.right-r.left-120,21,line,0);
 printAt(d,small,DIM,r.left+11,r.top+23,r.right-r.left-120,17,labeltype(arr+i),0);
 if(ms[i]>=0)swprintf(ping,44,L"%d мс",ms[i]);else wcscpy(ping,ms[i]==-1?L"Ядро":ms[i]==-4?L"Порт":ms[i]==-5?L"SOCKS":ms[i]==-6?L"Связь":ms[i]==-7?L"TLS":ms[i]==-8?L"HTTP":ms[i]==-2?L"Тест…":L"—");
 printAt(d,font,ms[i]>=0?AQUA:(ms[i]==-1||ms[i]<=-4)?RGB(253,168,132):DIM,r.right-90,r.top+6,78,32,ping,DT_RIGHT);
}
#define SURFACE RGB(23,42,64)
#define OUTLINE RGB(44,68,91)
#define CANVAS RGB(12,25,42)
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
static void button505(HDC d,int id,const wchar_t*s,int primary){
 RECT r=rects[id];int en=id==7||id==8||usable(id),over=hot==id;
 COLORREF c=!en?RGB(35,52,71):primary?(id==5?RGB(255,176,145):over?RGB(127,246,224):AQUA):over?RGB(41,76,99):RGB(29,53,78);
 tile(d,r,15,c,over?AQUA:primary?c:OUTLINE);
 printAt(d,mid,!en?RGB(135,157,175):primary?NAVY:INK,r.left,r.top,r.right-r.left,r.bottom-r.top,s,DT_CENTER);
}
static void toolIcon505(HDC d,int j,int y,COLORREF c){
 int x=53;
 if(j==0){
  for(int n=-1;n<=1;n++){
   int u=x+(n?-4:4),v=y+7*n;
   stroke505(d,x-10,v,x+11,v,c,2);
   tile(d,(RECT){u-3,v-3,u+4,v+4},7,NAVY,c);
  }
 }else if(j==1){
  tile(d,(RECT){x-10,y-9,x+11,y+6},4,NAVY,c);
  stroke505(d,x,y+5,x,y+10,c,2);stroke505(d,x-6,y+10,x+7,y+10,c,2);
 }else if(j==2){
  tile(d,(RECT){x-11,y-8,x+12,y+9},5,NAVY,c);
  tile(d,(RECT){x-4,y-4,x+5,y+5},9,c,c);
 }else if(j==3){
  for(int n=-1;n<=1;n+=2){
   int v=y+n*5;
   tile(d,(RECT){x-10,v-4,x+11,v+4},4,NAVY,c);
   stroke505(d,x-6,v,x-3,v,c,2);
  }
 }else printAt(d,mid,c,35,y-18,36,36,L"?",DT_CENTER);
}
static void draw505(HDC d){
 layout505();
 RECT all={0,0,620,462};HBRUSH surface=CreateSolidBrush(CANVAS);FillRect(d,&all,surface);DeleteObject(surface);
 shield505(d,36,30,1);
 printAt(d,big,INK,60,10,155,40,L"Dimobox",0);
 for(int j=0;j<3;j++){
  RECT r=rects[18+j];
  if(j==page505||hot==18+j)tile(d,r,18,j==page505?RGB(22,67,78):SURFACE,j==page505?RGB(31,96,101):SURFACE);
  printAt(d,mid,j==page505?AQUA:hot==18+j?INK:DIM,r.left,r.top,r.right-r.left,37,nav505[j],DT_CENTER);
 }
 stroke505(d,20,60,600,60,OUTLINE,1);
 wchar_t s[256];
 if(!page505){
  tile(d,(RECT){20,76,600,165},24,SURFACE,OUTLINE);
  tile(d,(RECT){38,96,86,144},48,activeUI?RGB(21,77,80):RGB(36,59,81),SURFACE);
  shield505(d,62,120,activeUI);
  printAt(d,big,activeUI?AQUA:INK,104,88,296,34,testing?L"Проверка серверов…":fetching?L"Загрузка…":activeUI?(tailActive?L"Tailscale запущен":tapMode?L"Туннель запущен":L"Прокси запущен"):L"Не подключено",0);
  printAt(d,font,hot==11?AQUA:DIM,104,122,166,28,tapMode==2?L"Весь IPv4   ›":tapMode?L"TAP и прокси   ›":L"Локальный прокси   ›",0);
  stroke505(d,268,129,268,144,OUTLINE,1);
  swprintf(s,256,L"Порт %u   ›",GetDlgItemInt(win,11,NULL,FALSE));
  printAt(d,font,hot==21?AQUA:DIM,287,122,116,28,s,0);
  button505(d,activeUI?5:4,activeUI?L"Отключить":L"Подключить",1);
  if(!count){
   int y=184-compact50*15;
   printAt(d,big,INK,28,y,564,36,L"Добавьте первый сервер",DT_CENTER);
   printAt(d,font,DIM,28,y+34,564,26,L"Вставьте ссылку на подписку или выберите файл с настройками.",DT_CENTER);
   button505(d,1,L"+   Вставить ссылку",1);button505(d,2,L"Выбрать файл…",0);
  }else{
   swprintf(s,256,L"Мои серверы   ·   %d",count);printAt(d,mid,INK,23,179,201,35,s,0);
   if(source)button505(d,3,L"Обновить",0);
   button505(d,6,testing?L"Отменить":L"Тест всех",0);button505(d,17,L"+  Добавить",0);
  }
  static const wchar_t* quick[]={L"Zapret",L"Telegram",L"WARP",L"Tailscale",L"Radmin VPN"};
  int bar=barTop506();
  printAt(d,small,DIM,21,bar-22,210,22,L"Без подписки на VPN",0);
  stroke505(d,154,bar-11,600,bar-11,OUTLINE,1);
  for(int j=0;j<5;j++){
   int id=pages505[0][j];
   button505(d,id,quick[j],0);
   if((id==7&&tg)||(id==8&&tailActive)||(id==12&&zRunning)){
    int x=rects[id].left+8;
    tile(d,(RECT){x,bar+14,x+6,bar+20},6,AQUA,AQUA);
   }
  }
 }else{
  int k=page505-1;
  if(!k){button505(d,23,L"Happ",0);button505(d,24,L"Incy",0);button505(d,25,sideWarp.process||sideTail.process?L"Порты   •   вкл":L"Локальные порты",0);button505(d,26,L"Dimobox Link  ·  трафик",1);}
  static const wchar_t* badges[]={L"Z",L"TG",L"W",L"TS",L"R"};
  for(int j=0;j<5;j++){
   int id=pages505[k][j];RECT r=rects[id];int y=(r.top+r.bottom)/2;
   int on=id==12?zRunning:id==7?tg:id==8?tailActive:id==15?recording505():0;
   tile(d,r,18,hot==id?RGB(30,57,79):SURFACE,hot==id?RGB(64,142,149):OUTLINE);
   COLORREF accent=id==15&&on?RGB(255,165,148):on||j==0?AQUA:RGB(143,202,255);
   tile(d,(RECT){35,y-18,71,y+18},13,on||j==0?RGB(21,70,78):RGB(32,59,88),SURFACE);
   if(k)toolIcon505(d,j,y,accent);else printAt(d,mid,accent,35,y-18,36,36,badges[j],DT_CENTER);
   printAt(d,mid,(id==7||id==8||usable(id))?INK:DIM,87,y-21,370,23,titles505[k][j],0);
   printAt(d,font,DIM,87,y+1,388,21,hints505[k][j],0);
   if(on)printAt(d,mid,accent,467,y-16,90,32,id==15?L"Идёт запись":id==8&&!tsOnline?L"Вход…":L"Вкл",DT_RIGHT);
   stroke505(d,571,y-5,577,y+1,DIM,2);stroke505(d,577,y,571,y+6,DIM,2);
  }
 }
 int y=422-46*compact50;
 stroke505(d,20,y,600,y,OUTLINE,1);
 printAt(d,font,DIM,22,y+1,576,36,note,0);
}
static void paint(HWND h){
 PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps),d=CreateCompatibleDC(dc);
 HBITMAP b=CreateCompatibleBitmap(dc,620,462);HGDIOBJ old=SelectObject(d,b);
 draw505(d);BitBlt(dc,0,0,620,462,d,0,0,SRCCOPY);
 SelectObject(d,old);DeleteObject(b);DeleteDC(d);EndPaint(h,&ps);
}



















