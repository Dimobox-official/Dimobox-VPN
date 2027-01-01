// Main dashboard. Drawing, hit testing and Tab navigation use the same controls.
// Commands are dispatched directly. The tray menu remains a separate shortcut.
#define RAIL510 RGB(14,19,30)
#define SOFT510 RGB(35,47,67)
#define BLUE510 RGB(124,184,255)
#define WARN510 RGB(255,154,124)
static int left510,span510,top510,bottom510,rail510,mini510;
static int ids510[96],num510,valid510[540];
static int fontSize510,flowReady510,autoZap510;
static void manualInput510(void);
static void loadfile(int wg);
static wchar_t caption510[540][74];
static HFONT face(int sz,int weight);
static const wchar_t* pages510[]={L"Подключение",L"Сервисы",L"Инструменты",L"Zapret",L"Сети",L"Настройки"};
static const int navOrder510[]={0,3,1,4,2,5};
static int initFolder510(DWORD saved){
 DWORD n=GetModuleFileNameW(NULL,base,MAX_PATH);
 if(!n||n>=MAX_PATH)return 0;
 wchar_t* end=wcsrchr(base,L'\\');if(!end)return 0;*end=0;
 // flowAvailable() needs the actual installation directory, even at startup.
 flowReady510=flowAvailable();autoZap510=auto46(-1);
 zChoice=saved<=26?(int)saved:0;
 if(zChoice>=3&&!flowReady510){
  zChoice=0;
  lstrcpyW(note,L"Flowseal недоступен. Выбран локальный режим. Проверьте комплект в разделе Zapret.");
 }
 return 1;
}
static void size510(int w,int h){
 width510=min(940,max(610,w));height510=min(606,max(390,h));
 mini510=width510<754;compact50=height510<540;
 rail510=mini510?106:width510<850?171:181;
 int pad=mini510?11:width510<850?16:23;
 left510=rail510+pad;span510=width510-left510-pad;
 top510=compact50?48:68;bottom510=height510-(compact50?43:57);
 fontSize510=mini510?12:width510<850?14:15;
}
static void fonts510(void){
 font=face(fontSize510,400);big=face(mini510?18:22,600);
 mid=face(fontSize510,600);small=face(mini510?11:13,400);
 hero510=face(mini510?21:compact50?25:29,600);
}
static int heroEnd510(void){return top510+(bottom510-top510)*44/100;}
static RECT list510(void){
 int y=heroEnd510()+(compact50?44:57);
 int h=(bottom510-y)/45*45;
 return (RECT){left510,y,left510+span510,y+h};
}
static void switch505(int page){
 if(page<0||page>=6)return;
 if(page==3){flowReady510=flowAvailable();autoZap510=auto46(-1);}
 page505=page;hot=-1;armed=focus510=0;
 if(profiles)ShowWindow(profiles,!page&&count?SW_SHOW:SW_HIDE);
 SetFocus(win);InvalidateRect(win,NULL,FALSE);
}
static void fill510(HDC d,RECT r,COLORREF c){
 HBRUSH b=CreateSolidBrush(c);FillRect(d,&r,b);DeleteObject(b);
}
static void line510(HDC d,int x,int y,int u,int v,COLORREF c){stroke505(d,x,y,u,v,c,2);}
static void ring510(HDC d,int x,int y,int r,COLORREF c,int size){
 HPEN p=CreatePen(PS_SOLID,size,c);HGDIOBJ a=SelectObject(d,p),b=SelectObject(d,GetStockObject(NULL_BRUSH));
 Ellipse(d,x-r,y-r,x+r+1,y+r+1);SelectObject(d,b);SelectObject(d,a);DeleteObject(p);
}
static void navIcon510(HDC d,int k,int x,int y,COLORREF c){
 if(k==0){
  POINT p[]={{x,y-10},{x+9,y-7},{x+8,y+3},{x+5,y+7},{x,y+10},{x-5,y+7},{x-8,y+3},{x-9,y-7},{x,y-10}};
  for(int i=1;i<9;i++)line510(d,p[i-1].x,p[i-1].y,p[i].x,p[i].y,c);
 }else if(k==1){
  for(int i=0;i<4;i++){int a=x-9+11*(i%2),b=y-9+11*(i/2);tile(d,(RECT){a,b,a+8,b+8},4,c,c);}
 }else if(k==2){
  for(int i=-1;i<=1;i++){int b=y+7*i,u=i==0?x+5:x-4;line510(d,x-10,b,x+11,b,c);tile(d,(RECT){u-3,b-3,u+4,b+4},5,c,c);}
 }else if(k==3){
  POINT p[]={{x+2,y-10},{x-7,y+2},{x,y+2},{x-2,y+10},{x+8,y-2},{x+1,y-2},{x+2,y-10}};
  for(int i=1;i<7;i++)line510(d,p[i-1].x,p[i-1].y,p[i].x,p[i].y,c);
 }else if(k==4){
  line510(d,x-6,y+3,x-1,y-5,c);line510(d,x+6,y+3,x+1,y-5,c);line510(d,x-5,y+6,x+6,y+6,c);
  ring510(d,x,y-7,3,c,2);ring510(d,x-8,y+6,3,c,2);ring510(d,x+8,y+6,3,c,2);
 }else{
  ring510(d,x,y,7,c,2);ring510(d,x,y,2,c,2);
  for(int i=0;i<8;i++){double a=i*.785398;line510(d,x+(int)(cos(a)*8),y+(int)(sin(a)*8),x+(int)(cos(a)*11),y+(int)(sin(a)*11),c);}
 }
}
static void focusRect510(HDC d,int id){
 if(d&&id==focus510&&GetFocus()==win){
  RECT r=rects[id];InflateRect(&r,2,2);
  HBRUSH b=CreateSolidBrush(BLUE510);FrameRect(d,&r,b);DeleteObject(b);
 }
}
static void add510(int id,RECT r,const wchar_t* label,int on){
 ids510[num510++]=id;rects[id]=r;valid510[id]=!!on;lstrcpynW(caption510[id],label,74);
}
static void quickIcon510(HDC d,int id,int x,int y,COLORREF c){
 if(id==53||id==105){navIcon510(d,id==53?3:4,x,y,c);return;}
 if(id==41){shield505(d,x,y,1);return;}
 if(id==9){
  ring510(d,x,y,11,c,2);
  line510(d,x-10,y,x+10,y,c);
  for(int s=-1;s<=1;s+=2){line510(d,x,y-10,x+5*s,y,c);line510(d,x+5*s,y,x,y+11,c);}
  return;
 }
 if(id==109){
  for(int i=-1;i<=1;i+=2){
   int a=x+i*6,b=y+i*4;
   POINT p[]={{a-6,b-5},{a+6,b-5},{a+6,b+4},{a-6,b+4},{a-6,b-5}};
   for(int j=0;j<4;j++)line510(d,p[j].x,p[j].y,p[j+1].x,p[j+1].y,c);
   line510(d,a-4,b+7,a+5,b+7,c);
  }
  return;
 }
 const POINT paste[]={{-4,-9},{-9,-9},{-9,11},{9,11},{9,-9},{4,-9},{4,-6},{-4,-6},{-4,-11},{4,-11},{4,-8}};
 const POINT folder[]={{-12,-9},{-4,-9},{-1,-6},{11,-6},{11,-2},{-7,-2},{-11,9},{10,9},{13,-2},{10,-2}};
 const POINT pen[]={{-10,10},{-8,3},{6,-11},{11,-6},{-3,8},{-10,10}};
 const POINT send[]={{-12,0},{12,-10},{7,11},{-2,4},{7,-5},{-5,3},{-12,0}};
 const POINT *p=id==1?paste:id==2?folder:id==40?pen:send;
 int n=id==1?11:id==2?10:id==40?6:7;
 for(int j=1;j<n;j++)line510(d,x+p[j-1].x,y+p[j-1].y,x+p[j].x,y+p[j].y,c);
 if(id==1){line510(d,x-5,y-1,x+5,y-1,c);line510(d,x-5,y+4,x+2,y+4,c);}
 if(id==2)line510(d,x-12,y-10,x-12,y+10,c);
 if(id==40)line510(d,x+3,y-8,x+8,y-3,c);
}
// styles: 1 main, 2 selected, 3 stop, 4 link
static void btn510(HDC d,int id,RECT r,const wchar_t* text,int enabled,int style){
 add510(id,r,text,enabled);if(!d)return;
 int h=enabled&&(hot==id||focus510==id);
 COLORREF c=!enabled?RGB(31,40,55):style==1?(h?RGB(125,245,219):AQUA):style==2?RGB(18,75,77):
  style==3?RGB(80,48,53):h?RGB(49,72,98):style==4?SURFACE:SOFT510;
 COLORREF ink=!enabled?RGB(113,131,152):style==1?RAIL510:style==2?AQUA:style==3?WARN510:style==4?BLUE510:INK;
 tile(d,r,13,c,h||style==2?AQUA:style==1?c:style==3?RGB(126,65,68):OUTLINE);
 int w=r.right-r.left;HFONT f=mid;SIZE extent;
 SelectObject(d,f);GetTextExtentPoint32W(d,text,lstrlenW(text),&extent);if(extent.cx>w-10)f=small;
 int shift=0;
 if(page505==0&&!count&&r.top>=heroEnd510()&&r.bottom<=bottom510&&r.bottom-r.top>=63){
  int y=(r.top+r.bottom)/2;
  quickIcon510(d,id,(r.left+r.right)/2,y-13,!enabled?DIM:style==1?RAIL510:r.top>=bottom510-(r.bottom-r.top)-3?BLUE510:AQUA);
  shift=32;
 }
 printAt(d,f,ink,r.left+3,r.top+shift+(id==armed&&h),w-6,r.bottom-r.top-shift,text,DT_CENTER);
 focusRect510(d,id);
}
static RECT col510(int x,int y,int w,int h,int i,int n,int pad){
 return (RECT){x+i*(w+pad)/n,y,x+(i+1)*(w+pad)/n-pad,y+h};
}
static void sidebar510(HDC d){
 int a=compact50?55:82,step=min(54,(height510-a-(compact50?51:81))/6);
 if(d){
  fill510(d,(RECT){0,0,rail510,height510},RAIL510);
  int y=compact50?26:37;
  if(!mini510)shield505(d,28,y,1);
  printAt(d,big,INK,mini510?6:51,y-17,rail510-(mini510?12:55),34,L"Dimobox",mini510?DT_CENTER:0);
  stroke505(d,12,a-7,rail510-12,a-7,OUTLINE,1);
 }
 for(int j=0;j<6;j++){
  int k=navOrder510[j],id=30+k,sel=k==page505;
  RECT r={mini510?5:10,a+step*j+2,rail510-(mini510?5:10),a+step*(j+1)-3};
  add510(id,r,pages510[k],1);if(!d)continue;
  if(sel||hot==id)tile(d,r,14,sel?RGB(20,62,70):NAVY,sel?RGB(29,88,91):OUTLINE);
  COLORREF c=sel?AQUA:hot==id?INK:DIM;
  if(!mini510)navIcon510(d,k,32,(r.top+r.bottom)/2,c);
  printAt(d,mid,c,mini510?r.left:51,r.top,mini510?r.right-r.left:r.right-52,r.bottom-r.top,pages510[k],mini510?DT_CENTER:0);
  focusRect510(d,id);
 }
 if(d){
  printAt(d,small,DIM,0,height510-36,rail510,24,L"VPN   5.1.3",DT_CENTER);
  if(!compact50)printAt(d,small,DIM,0,height510-60,rail510,22,L"Ctrl + 1 – 6",DT_CENTER);
  printAt(d,big,INK,left510,0,span510-200,top510,pages510[page505],0);
 }
 int y=(top510-30)/2;
 btn510(d,127,(RECT){left510+span510-85,y,left510+span510,y+30},L"Справка",1,4);
 if(page505!=0&&d){
  COLORREF c=activeUI?AQUA:DIM;
  printAt(d,small,c,left510+span510-215,y,119,30,activeUI?(tailActive?L"Tailscale вкл.":tapMode?L"Туннель запущен":L"Прокси запущен"):L"Нет сеанса VPN",DT_RIGHT);
 }
}
static COLORREF blend510(COLORREF a,COLORREF b,double t){
 t=t<0?0:t>1?1:t;
 return RGB(GetRValue(a)*(1-t)+GetRValue(b)*t,GetGValue(a)*(1-t)+GetGValue(b)*t,GetBValue(a)*(1-t)+GetBValue(b)*t);
}
// Draw a smooth power ring even on old systems without Direct2D.
static void powerFace510(HDC d,int x,int y,int r,COLORREF ink,int hover){
 static RGBQUAD pixels[201*201];
 int b=r+17,n=2*b+1;if(n>201)return;
 BITMAPINFO info={0};info.bmiHeader=(BITMAPINFOHEADER){sizeof(BITMAPINFOHEADER),n,-n,1,32,BI_RGB};
 COLORREF inner=activeUI?RGB(56,34,47):RGB(14,42,58);
 for(int v=-b;v<=b;v++)for(int u=-b;u<=b;u++){
  double dist=sqrt((double)(u*u+v*v)),s=dist-r;
  COLORREF c=SURFACE;
  if(s<0)c=blend510(inner,ink,(hover?.18:.09)+.09*(1.0-(double)v/r)+.13*dist*dist/(r*r));
  else if(s<17)c=blend510(SURFACE,ink,.31*(17-s)*(17-s)/289);
  if(s<1.5&&s>-4.5)c=blend510(c,ink,(hover?2.45:1.9)-fabs(s+1.35));
  if(s>3&&s<16)c=blend510(c,ink,.24*(1-fabs(s-6)));
  if(s>10&&s<16)c=blend510(c,ink,.15*(1-fabs(s-13)));
  double py=v+(r<54?9:13),pr=r<54?10:16;
  if(abs(u)<=pr+3&&fabs(py)<=pr+6){
   double ring=2.1-fabs(sqrt(u*u+py*py)-pr);
   if(py<0&&abs(u)<pr*.45)ring=0;
   double line=2.15-sqrt(u*u+(py>0?py*py:py<-pr-3?(py+pr+3)*(py+pr+3):0));
   c=blend510(c,ink,max(line,ring));
  }
  pixels[(v+b)*n+u+b]=(RGBQUAD){GetBValue(c),GetGValue(c),GetRValue(c),0};
 }
 SetDIBitsToDevice(d,x-b,y-b,n,n,0,0,0,n,pixels,&info,DIB_RGB_COLORS);
}
static void power510(HDC d,RECT r,int id,int on,const wchar_t* text){
 add510(id,r,text,on);if(!d)return;
 int x=(r.left+r.right)/2,y=(r.top+r.bottom)/2,R=(r.right-r.left)/2-3;
 COLORREF color=!on?DIM:activeUI?WARN510:AQUA;
 powerFace510(d,x,y,R,color,hot==id||focus510==id);
 printAt(d,mid,color,x-R+1,y+6,2*R-2,24,text,DT_CENTER);focusRect510(d,id);
}
static void connectPage510(HDC d){
 int l=left510,w=span510,t=top510,end=heroEnd510(),ht=end-t,cy=t+ht/2;
 int radius=min(80,ht/2-17),x=l+w-radius-(mini510?24:48),pad=mini510?14:25;
 int right=x-radius-22,bh=compact50?30:37;
 if(d){
  tile(d,(RECT){l,t,l+w,end},24,SURFACE,OUTLINE);
  int textY=t+(compact50?10:21);
  const wchar_t*state=testing?L"Проверка серверов":fetching?L"Загрузка…":activeUI?(tailActive?L"Tailscale запущен":tapMode?L"Туннель запущен":L"Прокси запущен"):L"Не подключено";
  tile(d,(RECT){l+pad,textY+14,l+pad+9,textY+23},9,activeUI?AQUA:WARN510,activeUI?AQUA:WARN510);
  printAt(d,hero510,INK,l+pad+18,textY,right-l-pad-18,38,state,0);
  int i=(int)SendMessageW(profiles,LB_GETCURSEL,0,0);
  wchar_t line[330];
  if(i>=0&&i<count){wchar_t fallback[280];swprintf(line,330,L"%ls   /   %ls",display513(arr+i,fallback),labeltype(arr+i));}
  else lstrcpyW(line,width510<850?L"Добавьте сервер или откройте Link.":L"Добавьте профиль VPN или откройте Dimobox Link.");
  printAt(d,font,DIM,l+pad,textY+39,right-l-pad,22,tailActive?L"Частная сеть Tailscale":line,0);
 }
 int y=end-bh-(compact50?12:25),cw=right-l-pad,pw=mini510?105:131;
 wchar_t buf[50];swprintf(buf,50,L"Порт %u",GetDlgItemInt(win,11,NULL,FALSE));
 btn510(d,11,(RECT){l+pad,y,l+pad+min(cw-pw-9,189),y+bh},tapMode==2?L"Весь IPv4":tapMode?L"TAP и прокси":L"Локальный прокси",usable(11),0);
 int px=l+pad+min(cw-pw-9,189)+9;
 btn510(d,126,(RECT){px,y,px+pw,y+bh},buf,idle(),0);
 int power=activeUI?5:count?4:158;
 power510(d,(RECT){x-radius,cy-radius,x+radius,cy+radius},power,activeUI||!count||usable(4),
  activeUI?(radius<53?L"Стоп":L"Отключить"):count?(radius<53?L"Старт":L"Подключить"):(radius<58?L"Link":L"Открыть Link"));
 y=end+(compact50?7:13);
 if(count){
  int w2=mini510?76:width510<850?87:109;
  swprintf(buf,50,L"Серверы  ·  %d",count);
  if(d)printAt(d,mid,INK,l,y,w-5*w2-6,bh,buf,0);
  const int cmd[]={1,2,40,3,6};
  const wchar_t* tags[]={L"Вставить",L"Из файла",L"Вручную",L"Обновить",testing?L"Отменить":L"Тест всех"};
  for(int j=0;j<5;j++)btn510(d,cmd[j],col510(l+w-5*w2,y,5*w2,bh,j,5,6),tags[j],cmd[j]==40?idle():usable(cmd[j]),0);
 }else{
  int lh=compact50?24:33;
  int row=(bottom510-y-2*lh-(compact50?7:13))/2;
  for(int k=0;k<2;k++){
   if(d)printAt(d,mid,DIM,l,y,w,lh,k?L"Быстрый доступ":L"Добавить профиль",0);
   y+=lh;
   const int a[]={1,2,40,41},b[]={53,104,9,105,109};
   const wchar_t* s[]={L"Вставить ссылку",L"Выбрать файл",L"Ввести вручную",L"WireGuard .conf"};
   const wchar_t* q[]={L"Zapret",tg?L"Стоп TG":L"Telegram",L"WARP",tailActive?L"Стоп TS":L"Tailscale",L"OpenRad"};
   for(int j=0;j<(k?5:4);j++){
    int id=k?b[j]:a[j];
    int ok=!k?idle():j==1?usable(7):j==2?(usable(9)&&!sideWarp.process):j==3?(usable(8)&&!sideTail.process):1;
    btn510(d,id,col510(l,y,w,row,j,k?5:4,mini510?5:10),k?q[j]:s[j],ok,k?0:j==0?1:0);
   }
   y+=row+(compact50?7:13);
  }
 }
}
typedef struct {int id;const wchar_t*text;int active;int style;} Cmd510;
static void group510(HDC d,int j,int total,const wchar_t* title,const wchar_t* hint,Cmd510 a,Cmd510 b,Cmd510 c){
 int l=left510,w=span510,step=(bottom510-top510+7)/total,y=top510+j*step,cy=y+(step-7)/2;
 int n=c.id?3:b.id?2:1,tw=mini510?96:width510>=850?123:104,bw=tw*n,h=min(37,step-16);
 if(b.id==57)bw=mini510?290:332; int x=l+w-bw-(mini510?8:14);
 if(d){
  tile(d,(RECT){l,y,l+w,y+step-7},16,SURFACE,OUTLINE);
  int pos=l+(mini510?11:20);
  int both=step>=57&&!mini510;
  printAt(d,mid,INK,pos,cy-(both?21:12),x-pos-7,24,title,0);
  if(both)printAt(d,small,DIM,pos,cy+3,x-pos-7,19,hint,0);
 }
 Cmd510 cs[]={a,b,c};
 for(int i=0;i<n;i++)btn510(d,cs[i].id,b.id==57?(RECT){x+(i?118:0),cy-h/2,x+(i?bw:112),cy-h/2+h}:col510(x,cy-h/2,bw,h,i,n,6),cs[i].text,cs[i].active,cs[i].style);
}
#define CMD(i,s) (Cmd510){i,L##s,1,0}
#define GO(i,s,e,k) (Cmd510){i,s,e,k}
#define NONE510 (Cmd510){0}
static void pageRows510(HDC d){
 if(page505==1){
  group510(d,0,6,L"Dimobox Link",L"Wi-Fi, Quattro, SOCKS5 и SSH",
    GO(158,L"Открыть Link",1,1),CMD(159,"Win32"),CMD(56,"Инструкция"));
  group510(d,1,6,L"Telegram",L"Локальный TG WS Proxy и DimoGram",
    GO(104,tg?L"Стоп TG WS":L"Запуск TG WS",usable(7),tg?3:0),GO(128,L"В Telegram",tg==2,0),CMD(129,"DimoGram"));
  group510(d,2,6,L"Cloudflare WARP",L"Профиль WireGuard или локальный порт",
    GO(9,L"Подключить",usable(9)&&!sideWarp.process,0),GO(153,sideWarp.process?L"Стоп 10810":L"Пуск 10810",!registering&&!fetching&&!testing,sideWarp.process?3:0),NONE510);
  group510(d,3,6,L"Tailscale",L"Частная сеть и локальный прокси",
    GO(105,tailActive?L"Остановить":L"Подключить",usable(8)&&!sideTail.process,tailActive?3:0),
    GO(154,sideTail.process?L"Стоп 10811":L"Пуск 10811",!tailActive&&!testing,sideTail.process?3:0),CMD(111,"Устройства"));
  group510(d,4,6,L"Zapret",L"Локальный режим и Flowseal",
    GO(53,L"Настроить",1,0),GO(42,zRunning?L"Остановить":L"Запустить",!zTesting,zRunning?3:0),NONE510);
  group510(d,5,6,L"Radmin VPN",L"Сетевые игры и виртуальная сеть",
    CMD(109,"OpenRad"),CMD(157,"О портах"),NONE510);
 }else if(page505==4){
  group510(d,0,6,L"Tailscale",tsOnline?L"Подключено к вашей сети":L"Управление частной сетью",
    GO(110,L"Копировать IP",localIP[0]!=0,0),CMD(111,"Устройства"),CMD(112,"Консоль"));
  group510(d,1,6,L"Happ",L"Отдельный клиент",
    CMD(151,"Открыть"),CMD(155,"Выбрать EXE"),NONE510);
  group510(d,2,6,L"Incy",L"Отдельный клиент",
    CMD(152,"Открыть"),CMD(156,"Выбрать EXE"),NONE510);
  group510(d,3,6,L"DimoGram",L"Клиент для Telegram",
    CMD(129,"Открыть"),CMD(130,"Скачать"),NONE510);
  group510(d,4,6,L"Хостинг",L"Панель домашнего сервера",
    GO(124,L"Открыть",usable(10),0),NONE510,NONE510);
  group510(d,5,6,L"Локальные порты",L"WARP, Tailscale и внешние программы",
    CMD(157,"О портах"),CMD(56,"О Link"),NONE510);
 }else if(page505==2){
  group510(d,0,5,L"Драйверы",L"Проверка обновлений без установки",
    GO(118,L"Проверить",1,1),CMD(120,"Выбрать"),CMD(113,"Обновить все"));
  group510(d,1,5,L"TAP-Windows",L"Виртуальный сетевой адаптер",
    GO(119,legacy50()?L"Проверить":L"Установить",1,0),NONE510,NONE510);
  group510(d,2,5,L"Запись экрана",keys50[0]?L"Без звука    /    Ctrl + Alt + F9":L"Без звука    /    Сочетание клавиш занято",
    GO(114,movie50?L"Остановить":L"Записать",1,movie50?3:0),CMD(116,"Папка"),NONE510);
  group510(d,3,5,L"Снимок экрана",keys50[1]?L"Сохранить на этом ПК    /    Ctrl + Alt + F10":L"Сочетание клавиш занято",
    CMD(115,"Сделать снимок"),NONE510,NONE510);
  group510(d,4,5,L"Проверка VPN",L"Измерить отклик импортированных профилей",
    GO(6,testing?L"Отменить":L"Тест всех",usable(6),0),GO(3,L"Обновить",usable(3),0),NONE510);
 }else if(page505==5){
  group510(d,0,6,L"Маршрутизация",tapMode==2?L"Весь IPv4":tapMode?L"TAP и прокси":L"Локальный SOCKS5 и HTTP",
    GO(11,L"Изменить",usable(11),0),GO(126,L"Порт",idle(),0),NONE510);
  group510(d,1,6,L"Добавить профиль",L"Из буфера, файла или вручную",
    GO(1,L"Вставить",idle(),0),GO(2,L"Файл",idle(),0),GO(40,L"Вручную",idle(),0));
  group510(d,2,6,L"Подписка",L"Заново загрузить текущий список",
    GO(3,L"Обновить",usable(3),0),GO(41,L"WireGuard",idle(),0),NONE510);
  group510(d,3,6,L"Запуск и журнал",logFile512?L"Идёт запись действий в TXT":L"Запись выключена",
    CMD(117,"Автозапуск"),GO(57,logFile512?L"Остановить запись":L"Логировать действия",1,logFile512?3:0),NONE510);
  group510(d,4,6,L"Состояние",L"Последнее сообщение и сетевые модули",
    CMD(51,"Подробнее"),CMD(54,"Диагностика"),NONE510);
  group510(d,5,6,L"Сеанс Dimobox",L"Внешние VPN работают независимо",
    GO(107,L"Остановить",activeUI||tg||zRunning||testing||registering||sideWarp.process||sideTail.process,3),CMD(108,"Выйти"),NONE510);
 }
}
#undef GO
#undef CMD
#undef NONE510
static void zapPage510(HDC d){
 int l=left510,w=span510,h=bottom510-top510,t=top510;
 int available=flowReady510, a=compact50?30:37,gap=compact50?5:8;
 wchar_t name[130];
 swprintf(name,130,L"%ls   /   %ls",zRunning==2?L"Запущен":zRunning?L"Запускается":L"Остановлен",
  zChoice>=3?flowProfiles[zChoice-3].title:zChoice==0?L"tpws 1":zChoice==1?L"tpws 2":L"tpws 3");
 if(d)printAt(d,mid,zRunning?AQUA:INK,l,t,w-246,a,name,0);
 btn510(d,42,(RECT){l+w-238,t,l+w-123,t+a},zRunning?L"Остановить":L"Запустить",!zTesting&&(zRunning||zChoice<3||available),zRunning?3:1);
 btn510(d,43,(RECT){l+w-115,t,l+w,t+a},L"Тест HTTPS",zRunning==2&&!zTesting,0);
 t+=a+gap;
 const wchar_t* tp[]={L"tpws 1  ·  имя",L"tpws 2  ·  начало",L"tpws 3  ·  центр"};
 for(int j=0;j<3;j++)btn510(d,45+j,col510(l,t,w,a,j,4,gap),tp[j],!zTesting,zChoice==j?2:0);
 btn510(d,44,col510(l,t,w,a,3,4,gap),zTesting?L"Отмена теста":L"Сравнить tpws",zTesting||!zRunning||zChoice<3,0);
 t+=a+gap;
 int lh=compact50?20:30;
 if(d)printAt(d,small,available?DIM:WARN510,l,t,w,lh,available?L"FLOWSEAL    /    24 профиля     ·     для запуска нужны права администратора":L"Flowseal недоступен. Проверьте комплект и версию Windows.",0);
 t+=lh;
 int low=top510+h-a,step=(low-t)/6;
 for(int i=0;i<FLOW_COUNT;i++){
  const wchar_t* full=flowProfiles[i].title;
  wchar_t label[64];const wchar_t* tag=wcschr(full,L'(');
  lstrcpynW(label,tag?tag+1:full,64);
  wchar_t* end=wcschr(label,L')');if(end)*end=0;
  if(mini510&&i>=16&&i<=20)swprintf(label,64,i==20?L"TLS AUTO":L"TLS AUTO %d",i-15);
  RECT r=col510(l,t+(i/4)*step,w,step-gap,i%4,4,gap);
  btn510(d,500+i,r,label,available&&!zTesting,zChoice==3+i?2:0);
 }
 btn510(d,48,col510(l,low,w,a,0,5,gap),L"О tpws",1,4);
 btn510(d,530,col510(l,low,w,a,1,5,gap),L"О Flowseal",1,4);
 btn510(d,49,col510(l,low,w,a,2,5,gap),autoZap510?L"Авто: вкл":L"Авто: выкл",1,autoZap510?2:0);
 btn510(d,54,col510(l,low,w,a,3,5,gap),L"Проверка",1,0);
 btn510(d,50,col510(l,low,w,a,4,5,gap),L"Права UAC",1,0);
}
static void dashboard510(HDC d){
 ZeroMemory(rects,sizeof rects);ZeroMemory(valid510,sizeof valid510);num510=0;
 if(d)fill510(d,(RECT){0,0,width510,height510},CANVAS);
 sidebar510(d);
 if(page505==0)connectPage510(d);
 else if(page505==3)zapPage510(d);
 else pageRows510(d);
 int y=bottom510+5;
 if(d){
  stroke505(d,left510,y,left510+span510,y,OUTLINE,1);
  printAt(d,small,DIM,left510,y,span510-94,height510-y,note,0);
 }
 if(page505!=5)btn510(d,51,(RECT){left510+span510-84,y+5,left510+span510,height510-5},L"Детали",1,4);
}
static void draw505(HDC d){dashboard510(d);}
static void paint(HWND h){
 PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps),d=CreateCompatibleDC(dc);
 HBITMAP b=CreateCompatibleBitmap(dc,width510,height510);HGDIOBJ old=SelectObject(d,b);
 draw505(d);BitBlt(dc,0,0,width510,height510,d,0,0,SRCCOPY);
 SelectObject(d,old);DeleteObject(b);DeleteDC(d);EndPaint(h,&ps);
}
static int hit(POINT p){
 dashboard510(NULL);
 for(int j=0;j<num510;j++){int id=ids510[j];if(valid510[id]&&PtInRect(rects+id,p))return id;}
 return -1;
}
#include "zreport511.h"
static Report zapReport511;
static INT_PTR CALLBACK zapDialog511(HWND h,UINT m,WPARAM wp,LPARAM lp){
 (void)lp;
 if(m==WM_INITDIALOG||(m==WM_COMMAND&&LOWORD(wp)==833)){
  makeReport(base,511,environment(),&zapReport511);
  log512(L"Проверка Zapret. Совпало %d из 4, отсутствует %d, другая разрядность %d, изменено %d",zapReport511.checks,zapReport511.missing,zapReport511.mismatch,zapReport511.changed);
  add(&zapReport511,L"\r\nВыбран %ls %d. Состояние — %ls.\r\n",zChoice>=3?L"Flowseal":L"tpws",
   zChoice>=3?zChoice-2:zChoice+1,zRunning==2?L"запущен":zRunning?L"запуск":L"остановлен");
  if(*zFailure511)add(&zapReport511,L"Последняя попытка — %ls\r\n",zFailure511);
  SetDlgItemTextW(h,831,zapReport511.summary);SetDlgItemTextW(h,832,zapReport511.text);
  SetDlgItemTextW(h,834,L"Копировать отчёт");return TRUE;
 }
 if(m==WM_COMMAND&&LOWORD(wp)==834){
  if(copyReport(h,&zapReport511))SetDlgItemTextW(h,834,L"Скопировано");
  else MessageBoxW(h,L"Не удалось скопировать. Выделите текст отчёта вручную.",APP,MB_ICONINFORMATION);
  return TRUE;
 }
 if(m==WM_CLOSE||(m==WM_COMMAND&&LOWORD(wp)==IDCANCEL)){EndDialog(h,0);return TRUE;}
 return FALSE;
}
static void diagnostics510(void){
 flowReady510=flowAvailable();
 if(DialogBoxW(GetModuleHandleW(NULL),MAKEINTRESOURCEW(830),win,zapDialog511)==-1)say(L"Не удалось открыть проверку Zapret.");
}
static void admin510(void){
 if(!idle()||count||tg||zRunning||zTesting||sideWarp.process||sideTail.process||movie50||registering||peerWnd){
  MessageBoxW(win,L"Сначала завершите сеансы и запись в Dimobox. Если загружены профили, сохраните исходные ссылки и перезапустите клиент вручную от имени администратора. Это окно останется открытым.",APP,MB_ICONINFORMATION);return;
 }
 if(MessageBoxW(win,L"Открыть Dimobox с правами администратора для работы с системным драйвером Flowseal? Windows запросит подтверждение. Запуск профиля останется ручным. Продолжайте только для доверенной установки.",APP,MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES)return;
 wchar_t exe[MAX_PATH];DWORD n=GetModuleFileNameW(NULL,exe,MAX_PATH);
 if(!n||n>=MAX_PATH)return;
 SHELLEXECUTEINFOW s={0};s.cbSize=sizeof s;s.fMask=SEE_MASK_FLAG_NO_UI;s.hwnd=win;s.lpVerb=L"runas";s.lpFile=exe;s.lpParameters=L"--zapret-panel";s.lpDirectory=base;s.nShow=SW_SHOWNORMAL;
 if(!ShellExecuteExW(&s)){say(GetLastError()==ERROR_CANCELLED?L"Запрос прав отменён.":L"Не удалось запросить права администратора.");return;}
 PostMessageW(win,WM_CLOSE,0,0);
}
static void details510(void){
 wchar_t text[960];swprintf(text,960,L"%ls\n\nПодключение Dimobox   •   %ls\nZapret   •   %ls\nTelegram WS   •   %ls\nWARP на 10810   •   %ls\nTailscale на 10811   •   %ls\n\nВнешние VPN работают независимо.",note,
 activeUI?L"включено":L"выключено",zRunning==2?L"работает":zRunning?L"запуск":L"выключен",
 tg==2?L"работает":tg?L"запуск":L"выключен",sideWarp.process?L"запущен":L"выключен",sideTail.process?L"запущен":L"выключен");
 MessageBoxW(win,text,L"Dimobox   /   Состояние",MB_OK|MB_ICONINFORMATION);
}
static void toggleLog512(void){
 if(logFile512){logClose512();say(L"Журнал сохранён.");return;}
 SYSTEMTIME t;GetLocalTime(&t);
 wchar_t file[MAX_PATH];
 swprintf(file,MAX_PATH,L"Dimobox-%04d%02d%02d-%02d%02d%02d.txt",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond);
 OPENFILENAMEW o={0};o.lStructSize=sizeof o;o.hwndOwner=win;
 o.lpstrFilter=L"Журнал действий (*.txt)\0*.txt\0\0";o.lpstrDefExt=L"txt";
 o.lpstrFile=file;o.nMaxFile=MAX_PATH;o.lpstrTitle=L"Журнал Dimobox — выберите новый TXT-файл. Автоматической отправки нет";
 o.Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|OFN_DONTADDTORECENT|OFN_NOTESTFILECREATE;
 if(!GetSaveFileNameW(&o)){if(CommDlgExtendedError())MessageBoxW(win,L"Не удалось открыть окно сохранения.",APP,MB_ICONWARNING);return;}
 if(!logOpen512(file)){MessageBoxW(win,L"Укажите новое имя .txt на локальном диске. Существующие файлы не перезаписываются.",APP,MB_ICONWARNING);return;}
 Environment e=environment();
 log512(L"Windows %ls %ls, сборка %d.%d.%d, BFE — %ls",windowsName(e),archNames[e.native],e.major,e.minor,e.build,bfeTags[e.bfe]);
 log512(L"Выбран %ls %d",zChoice>=3?L"Flowseal":L"tpws",zChoice>=3?zChoice-2:zChoice+1);
 say(L"Запись в TXT начата. Остановить её можно в настройках.");
}
static void click505(int id){
 if(id<1||id>=540)return;
 dashboard510(NULL);if(!valid510[id])return;
 if(id==57){toggleLog512();enable();InvalidateRect(win,NULL,FALSE);return;}
 if(logFile512){if(id>=500&&id<524)log512(L"Выбран профиль Flowseal %d",id-499);else log512(L"Кнопка %d — %ls",id,caption510[id]);}
 if(id>=30&&id<=35){switch505(id-30);return;}
 if(id==53){switch505(3);return;}
 if(id==40)manualInput510();
 else if(id==41)loadfile(1);
 else if(id==50)admin510();
 else if(id==51)details510();
 else if(id==54)diagnostics510();
 else if(id==56){
  wchar_t file[MAX_PATH+50];swprintf(file,MAX_PATH+50,L"%ls\\Link\\README.txt",base);
  if((INT_PTR)ShellExecuteW(win,L"open",file,NULL,base,SW_SHOWNORMAL)<=32)say(L"Не удалось открыть инструкцию Link.");
 }
 else if(id>=42&&id<=49){
  const int cmd[]={1,2,5,10,11,12,4,3};zCommand50(cmd[id-42]);if(id==49)autoZap510=auto46(-1);
 }else if(id>=500)zCommand50(id);
 else if(id<18)action(id);
 else trayCommand505(id,0);
 if(IsWindow(win)){enable();notifyTray(0);}
}
static int key510(MSG*m){
 int k=(int)m->wParam;
 if((GetKeyState(VK_CONTROL)&0x8000)&&k>='1'&&k<='6'){switch505(navOrder510[k-'1']);return 1;}
 if(k==VK_ESCAPE){switch505(0);return 1;}
 if(k==VK_F1){trayCommand505(127,0);return 1;}
 if((k==VK_RETURN||k==VK_SPACE)&&m->hwnd==win&&focus510){
  if(!(m->lParam&(1L<<30)))click505(focus510);return 1;
 }
 if(k!=VK_TAB)return 0;
 dashboard510(NULL);
 int dir=(GetKeyState(VK_SHIFT)&0x8000)?-1:1,idx=dir>0?-1:num510;
 if(m->hwnd==win)for(int j=0;j<num510;j++)if(ids510[j]==focus510){idx=j;break;}
 for(int j=0;j<=num510;j++){
  idx+=dir;
  if(idx<0||idx>=num510){
   if(m->hwnd!=profiles&&count&&page505==0&&idle()){focus510=0;SetFocus(profiles);break;}
   idx=dir>0?0:num510-1;
  }
  if(valid510[ids510[idx]]){focus510=ids510[idx];SetFocus(win);break;}
 }
 InvalidateRect(win,NULL,FALSE);return 1;
}
