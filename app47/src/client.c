#include "net.h"
#include "profile.h"
#include "relay.h"
#include "engine.h"
#include <commdlg.h>
#include <fcntl.h>
#include <io.h>
#define APP L"Dimobox VPN 5.1.0"
static HWND win,profiles,portbox;
static HFONT font,big;
static char *source;
static Profile arr[512];static int count;
static int fetching;
#include <math.h>
#include "checks.h"
static int zRunning;
#include "panel.h"
#include "zap46.h"
#include "zui46.h"
#include "dialog45.h"
#include "extras.h"
#include "account.h"
static HANDLE leader;
static int stopAfter;
#include "devices47.h"
#include "capture.h"
#include "settings50.h"
#include "tray.h"
#include "dashboard510.h"
static void apply(char*buf){
 Profile *tmp=calloc(512,sizeof(Profile));if(!tmp){say(L"Недостаточно памяти.");return;}
 int bad=0,n=starts(strip(buf),"[Interface]")?wgparse(buf,tmp):getprofiles(buf,tmp,&bad);
 if(n){
  SendMessageW(profiles,LB_RESETCONTENT,0,0);count=n;memcpy(arr,tmp,sizeof arr);
  switch505(0);for(int i=0;i<n;i++){ms[i]=-3;wchar_t text[380];swprintf(text,380,L"%d.  %hs:%d    /    %ls",i+1,arr[i].host,arr[i].port,labeltype(&arr[i]));SendMessageW(profiles,LB_ADDSTRING,0,(LPARAM)text);}
  SendMessageW(profiles,LB_SETCURSEL,0,0);
  wchar_t text[220];swprintf(text,220,L"Загружено профилей: %d. Пропущено: %d. Список хранится в памяти.",n,bad);say(text);
 }else say(L"Нет совместимых ключей. Прежний список сохранён.");
 SecureZeroMemory(tmp,sizeof arr);free(tmp);
}
static unsigned __stdcall loadurl(void*p){
 char*url=p,*response=fetch(url);PostMessageW(win,WM_APP+1,(WPARAM)url,(LPARAM)response);return 0;
}
static void update(char*url){
 if(!url||strlen(url)>8192||!starts(url,"https://")){say(L"Ожидается HTTPS-ссылка.");return;}
 const char*slash=strchr(url+8,'/');if(!slash||slash-url>264||memchr(url+8,'@',slash-url-8)){say(L"Некорректный адрес подписки.");return;}
 char host[280]={0};memcpy(host,url+8,slash-url-8);
 wchar_t prompt[440];swprintf(prompt,440,L"Получить подписку с %hs по HTTPS? Доверяйте только своему провайдеру.",host);
 if(MessageBoxW(win,prompt,APP,MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES||!idle())return;
 char*copy=strdup(url);if(!copy)return;fetching=1;say(L"Загрузка подписки по HTTPS…");
 HANDLE h=(HANDLE)_beginthreadex(NULL,0,loadurl,copy,0,NULL);
 if(h)CloseHandle(h);else{free(copy);fetching=0;say(L"Не удалось начать загрузку.");}
}
static void import(char*buf){
 if(!buf)return;
 char*s=buf;if(!strncmp(s,"\xef\xbb\xbf",3))s+=3;while(isspace((unsigned char)*s))s++;char*end=s+strlen(s);while(end>s&&isspace((unsigned char)end[-1]))*--end=0;
 if(!strchr(s,'\n'))s=unwrap(s);
 if(!s||starts(s,"happ://crypt")||starts(s,"v2raytun://crypt"))say(L"Зашифрованная ссылка. Попросите у провайдера открытый URL подписки.");
 else if(starts(s,"https://")&&!strchr(s,'\n'))update(s);
 else {int old=count;count=0;apply(s);if(count){free(source);source=NULL;}else count=old;enable();}
 free(buf);
}
#include "input510.h"
#include "links50.h"
static void clip(void){
 char*buf=NULL;
 if(OpenClipboard(win)){
  HANDLE h=GetClipboardData(CF_UNICODETEXT);wchar_t*t=h?GlobalLock(h):NULL;
  if(t){int n=WideCharToMultiByte(CP_UTF8,0,t,-1,NULL,0,NULL,NULL);if(n>1&&n<=CAP+1){buf=calloc(1,n+8);if(buf)WideCharToMultiByte(CP_UTF8,0,t,-1,buf,n,NULL,NULL);}GlobalUnlock(h);}
  CloseClipboard();
 }
 if(buf)import(buf);else say(L"Скопируйте ключ или ссылку подписки и повторите.");
}
static void loadfile(int wg){
 wchar_t name[MAX_PATH]={0};OPENFILENAMEW o={0};o.lStructSize=sizeof o;o.hwndOwner=win;o.lpstrFile=name;o.nMaxFile=MAX_PATH;o.lpstrFilter=wg?L"WireGuard (*.conf)\0*.conf\0Все файлы\0*.*\0":L"Все файлы\0*.*\0";o.Flags=OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR;
 if(!GetOpenFileNameW(&o))return;
 char*buf=calloc(1,CAP+8);FILE*f=_wfopen(name,L"rb");size_t n=f&&buf?fread(buf,1,CAP+1,f):0;if(f)fclose(f);
 if(n==0||n>CAP||memchr(buf,0,n)){free(buf);say(L"Ошибка чтения. Файл UTF-8 до 1 МиБ.");return;}
 if(!memcmp(buf,"\xef\xbb\xbf",3))memmove(buf,buf+3,n-2);import(buf);
}
static HWND control(const wchar_t*cls,const wchar_t*text,int id,int x,int y,int w,int h,DWORD style){
 HWND a=CreateWindowExW(0,cls,text,WS_CHILD|WS_VISIBLE|style,x,y,w,h,win,(HMENU)(intptr_t)id,GetModuleHandleW(NULL),NULL);
 SendMessageW(a,WM_SETFONT,(WPARAM)(id==9?big:font),TRUE);return a;
}
static int recording505(void){return movie50!=NULL;}
static void action(int id){
 if(id<1||!usable(id))return;

 if(id==16){if(DialogBoxW(GetModuleHandleW(NULL),MAKEINTRESOURCEW(500),win,prefs50)==1)say(L"Настройки автозапуска сохранены.");return;}
 if(id==14||id==15){switch505(2);return;}
 if(id==13){extra(13);return;}
 if(id==12){switch505(3);return;}
 if(id==11){if(DialogBoxW(GetModuleHandleW(NULL),MAKEINTRESOURCEW(200),win,routeDlg)==1)say(tapMode?L"Режим TAP выбран. Подключите профиль.":L"Выбран локальный прокси.");return;}
 if(id==1)clip();
 else if(id==2)loadfile(0);
 else if(id==9){stopAfter=0;setupWarp();}
 else if(id==3)update(source);
 else if(id==4){
  unsigned port=GetDlgItemInt(win,11,NULL,FALSE);int i=SendMessageW(profiles,LB_GETCURSEL,0,0);
  if(i<0||i>=count||port<1||port>65535){say(L"Выберите профиль и порт от 1 до 65535.");return;}
  activeUI=start45(arr+i,port);if(tapMode){enable();return;}
  say(activeUI?L"Прокси запущен. Для проверки сервера остановите его и нажмите «Тест всех».":L"Ошибка запуска. Проверьте порт, профиль и наличие box.exe.");
 }else if(id==5){boxstop();halt();tailActive=activeUI=0;say(L"Локальный прокси остановлен.");}
 else if(id==6){
  if(testing){InterlockedExchange(&cancel,1);say(L"Завершаю текущий замер…");return;}
  if(MessageBoxW(win,L"Отправить HTTPS-запрос к cp.cloudflare.com через каждый профиль по очереди?\n\nБудет использован трафик подписки. Время в миллисекундах включает подключение и ответ HTTPS.",APP,MB_YESNO|MB_ICONQUESTION)!=IDYES)return;
  testing=1;cancel=0;tested=0;for(int i=0;i<count;i++)ms[i]=-3;
  say(L"Проверяю соединения…");HANDLE h=(HANDLE)_beginthreadex(NULL,0,sweep,NULL,0,NULL);
  if(h)CloseHandle(h);else{testing=0;say(L"Не удалось начать проверку.");}
 }else extra(id);
}
static HFONT face(int sz,int weight){return CreateFontW(-sz,0,0,0,weight,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,LOBYTE(LOWORD(GetVersion()))<6?L"Tahoma":L"Segoe UI");}
static LRESULT CALLBACK proc(HWND wnd,UINT msg,WPARAM wp,LPARAM lp){
 if(msg==WM_CREATE){
  win=wnd;fonts510();
  bg=CreateSolidBrush(NAVY);






  RECT list=list510();
  profiles=control(L"LISTBOX",L"",0,list.left,list.top,list.right-list.left,list.bottom-list.top,WS_TABSTOP|LBS_OWNERDRAWFIXED|LBS_HASSTRINGS|LBS_NOINTEGRALHEIGHT|LBS_NOTIFY|WS_VSCROLL);
  SendMessageW(profiles,LB_SETITEMHEIGHT,0,45);ShowWindow(profiles,SW_HIDE);
  portbox=control(L"EDIT",L"10808",11,492,210,75,20,ES_CENTER|ES_NUMBER|WS_TABSTOP);
  ShowWindow(portbox,SW_HIDE);SendMessageW(portbox,EM_LIMITTEXT,5,0);
  for(int i=0;i<2;i++)keys50[i]=RegisterHotKey(wnd,50+i,MOD_CONTROL|MOD_ALT,VK_F9+i);
  taskbar=RegisterWindowMessageW(L"TaskbarCreated");scan();notifyTray(1);SetTimer(wnd,1,33,NULL);SetTimer(wnd,2,2500,NULL);return 0;
 }
 if(msg==WM_COPYDATA){
  const COPYDATASTRUCT *d=(const COPYDATASTRUCT*)lp;
  if(!d||d->dwData!=0x504d4944)return 0;
  if(!acceptLink50(d->lpData,d->cbData)){reveal();say(L"Ссылка не поддерживается, зашифрована или уже обрабатывается.");}
  return 1;
 }
 if(msg==WM_APP+51){openLink50();return 0;}
 if(msg==WM_APP+50){tailStart();return 0;}
 if(msg==WM_TIMER&&wp==50){tick50();return 0;}
 if(msg==WM_HOTKEY&&(wp==50||wp==51)){
  int k=wp-50;if(!held50[k]){held50[k]=1;capture50(114+k);}return 0;
 }
 if(msg==WM_QUERYENDSESSION&&movie50)stop50(0);
 if(msg==WM_CONTEXTMENU){trayMenu();return 0;}
 if(taskbar&&msg==taskbar){notifyTray(1);return 0;}
 if(msg==ICONMSG){if(lp==WM_RBUTTONUP)trayMenu();else if(lp==WM_LBUTTONUP)reveal();return 0;}
 if(msg==WM_SYSCOMMAND&&(wp&0xfff0)==SC_MINIMIZE&&inTray){ShowWindow(wnd,SW_HIDE);return 0;}
 if(msg==WM_MEASUREITEM){((MEASUREITEMSTRUCT*)lp)->itemHeight=45;return TRUE;}
 if(msg==WM_DRAWITEM){row((DRAWITEMSTRUCT*)lp);return TRUE;}
 if(msg==WM_ERASEBKGND)return 1;
 if(msg==WM_CTLCOLORLISTBOX||msg==WM_CTLCOLOREDIT){SetTextColor((HDC)wp,AQUA);SetBkColor((HDC)wp,NAVY);return (LRESULT)bg;}
 if(msg==WM_PAINT){paint(wnd);return 0;}
 if(msg==WM_SETCURSOR&&LOWORD(lp)==HTCLIENT&&hot>0){SetCursor(LoadCursor(NULL,IDC_HAND));return TRUE;}
 if(msg==WM_CAPTURECHANGED){armed=0;return 0;}
 if(msg==WM_LBUTTONDOWN){POINT p={(short)LOWORD(lp),(short)HIWORD(lp)};SetFocus(wnd);focus510=0;armed=hit(p);SetCapture(wnd);InvalidateRect(wnd,NULL,FALSE);return 0;}
 if(msg==WM_LBUTTONUP){POINT p={(short)LOWORD(lp),(short)HIWORD(lp)};int id=armed;armed=0;ReleaseCapture();if(id==hit(p))click505(id);return 0;}
 if(msg==WM_TIMER&&wp==1){
  for(int k=0;k<2;k++)if(!(GetAsyncKeyState(VK_F9+k)&0x8000))held50[k]=0;
  if(!IsWindowVisible(wnd)||IsIconic(wnd))return 0;POINT p;GetCursorPos(&p);ScreenToClient(wnd,&p);
  int h=hit(p),draw=hot!=h;hot=h;
  if(draw)InvalidateRect(wnd,NULL,FALSE);
  return 0;
 }
 if(msg==WM_TIMER&&wp==2){poll507();
  if(!testing&&box&&WaitForSingleObject(box,0)==WAIT_OBJECT_0){boxstop();tailActive=activeUI=0;say(L"Ядро завершилось. Проверьте профиль и порт.");}

  if(guardProcess&&WaitForSingleObject(guardProcess,0)==WAIT_OBJECT_0){boxstop();activeUI=0;say(L"Маршрутизация остановлена. Проверьте route print.");}
  if(tailActive&&box){
   int online=tsRunning();
   if(online!=tsOnline){
    tsOnline=online;tsSince=GetTickCount();
    say(online?(tsRoute?(tapPending?L"Tailscale в сети. Ожидание TAP…":L"Tailscale в сети. TAP и SOCKS5 включены."):L"Tailscale в сети. SOCKS5 включён."):L"Tailscale потерял соединение. Ожидаю сеть…");
   }else if(!online&&GetTickCount()-tsSince>90000){tsSince=GetTickCount();say(L"Tailscale не подтвердил вход. Проверьте сеть, часы и срок действия ключа.");}
  }
  peerPoll();pollTap();zPoll();scan();notifyTray(!inTray);

  return 0;
 }
 if(msg==WM_COMMAND&&profiles&&(HWND)lp==profiles&&HIWORD(wp)==LBN_DBLCLK&&idle()){action(4);return 0;}
 if(msg==WM_COMMAND&&profiles&&(HWND)lp==profiles&&HIWORD(wp)==LBN_SELCHANGE&&!testing&&!activeUI){int idx=SendMessageW(profiles,LB_GETCURSEL,0,0);if(idx>=0&&idx<count&&(ms[idx]==-1||ms[idx]<=-4))say(checkReason(ms[idx]));InvalidateRect(wnd,NULL,FALSE);return 0;}
 if(msg==WM_APP+46){zReport((int)wp);return 0;}
 if(msg==WM_APP+2&&wp<(WPARAM)count){
  ms[wp]=(int)lp;if((int)lp>=0)tested++;wchar_t s[120];swprintf(s,120,L"Проверка HTTPS   ·   %d из %d   ·   успешных ответов %d",(int)wp+1,count,tested);say(s);
  SendMessageW(profiles,LB_SETTOPINDEX,wp>=3?wp-3:0,0);InvalidateRect(profiles,NULL,FALSE);return 0;}
 if(msg==WM_APP+3){testing=0;if(!cancel&&count==1&&ms[0]<0){say(checkReason(ms[0]));return 0;}wchar_t s[120];swprintf(s,120,L"%ls   ·   HTTP 204 получен для %d из %d профилей.",cancel?L"Остановлено":L"Готово",tested,count);say(s);return 0;}
 if(msg==WM_APP+4){
  registering=fetching=0;Profile*p=(Profile*)lp;
  if(parallelWarp){
   parallelWarp=0;
   int ok=(wp==0||wp==8)&&p&&!stopAfter&&!tcpLocal(10810,80)&&start507(p,10810,0,&sideWarp);
   if(p){SecureZeroMemory(p,sizeof *p);free(p);}
   say(stopAfter?L"Запуск WARP отменён.":ok?(wp==8?L"WARP • 10810. Профиль не сохранён.":L"WARP • локальный порт 10810."):L"Не удалось запустить WARP. Проверьте профиль и порт 10810.");
   stopAfter=0;return 0;
  }
  int ok=(wp==0||wp==8)&&p&&addDevice(p);
  if(p){SecureZeroMemory(p,sizeof *p);free(p);}
  if(ok){enable();if(!stopAfter)action(4);else say(L"Профиль готов. Подключение отменено.");stopAfter=0;if(wp==8)MessageBoxW(win,L"Профиль WARP доступен только до выхода. Windows не смогла его сохранить.",APP,MB_ICONWARNING);}
  else say(wp==2?L"Сбой HTTPS. Проверьте сеть и системные часы.":wp==3?L"Cloudflare не принял запрос. Можно импортировать .conf через «Выбрать файл».":wp==4?L"Cloudflare ограничил запросы. Автоповтора нет.":wp==5?L"Ответ получен без пригодного профиля WireGuard.":wp==9?L"Не удалось открыть сохранённый профиль. Новая регистрация не выполнялась.":L"Не удалось запустить настройку. Проверьте enroll.exe и cacert.pem.");
  return 0;
 }
 if(msg==WM_CLOSE&&registering){say(L"Завершается настройка WARP. Дождитесь ответа перед закрытием.");return 0;}
 if(msg==WM_CLOSE&&testing){cancel=1;say(L"Прерываю тест. Закройте окно после завершения проверки.");return 0;}
 if(msg==WM_ENDSESSION&&wp)tapOff();
 if(msg==WM_DESTROY){close507(&sideWarp);close507(&sideTail);DeleteObject(bg);DeleteObject(font);DeleteObject(big);DeleteObject(mid);DeleteObject(small);DeleteObject(hero510);if(movie50)stop50(0);for(int i=0;i<2;i++)if(keys50[i])UnregisterHotKey(wnd,50+i);trayRemove();zStop();stopBridge();boxstop();halt();PostQuitMessage(0);return 0;}
 if(msg==WM_APP+1){
  char*url=(char*)wp,*buf=(char*)lp;fetching=0;
  if(buf){int old=count;count=0;apply(buf);if(count){free(source);source=url;url=NULL;}else count=old;free(buf);}
  else say(L"Ошибка HTTPS. Проверьте адрес, дату, сертификат и доступ к сети. Перенаправления не поддерживаются.");
  free(url);enable();return 0;
 }
 return DefWindowProcW(wnd,msg,wp,lp);
}
static int testNew(void){
 char vm[]="vmess://eyJ2IjoiMiIsImFkZCI6ImV4YW1wbGUuaW52YWxpZCIsInBvcnQiOiI0NDMiLCJpZCI6IjExMTExMTExLTIyMjItNDMzMy04NDQ0LTU1NTU1NTU1NTU1NSIsImFpZCI6IjAiLCJuZXQiOiJ3cyIsInRscyI6InRscyIsInBhdGgiOiIvc29ja2V0IiwiaG9zdCI6ImV4YW1wbGUuaW52YWxpZCJ9";
 char tuic[]="tuic://11111111-2222-4333-8444-555555555555:pass%3Aword@example.invalid:443?congestion_control=bbr&alpn=h3&sni=example.invalid";
 char any[]="anytls://demo%40key@example.invalid:443?sni=example.invalid";
 char reject[]="anytls://demo@example.invalid:443?insecure=1";
 char wrong[]="vmess://bad";
 char*t[]={vm,tuic,any};int valid=0;
 Profile p;
 for(int i=0;i<3;i++)if(parse(t[i],&p)&&p.proto==VM+i&&boxstart(&p,18089,1))valid|=1<<i;
 if(!parse(reject,&p)&&!parse(wrong,&p))valid|=8;
 memset(&p,0,sizeof p);p.proto=TS;
 if(boxstart(&p,18089,1))valid|=16;
 if(startBridge()){
  for(int i=0;i<100&&WaitForSingleObject(tgProcess,100)==WAIT_TIMEOUT;i++){
   if(tcpLocal(tgPort,120)&&bridgeGreeting()){valid|=32;break;}
  }
  stopBridge();
 }
 return valid;
}
static const wchar_t* statusOf(int v,int flag){return (v&flag)?L"OK":L"FAIL";}
static int selftest(int quiet){
 char sample[512]="incy://import/vless://11111111-2222-4333-8444-555555555555@192.0.2.1:443?security=tls&type=tcp&sni=example.invalid";
 char link[90]="happ://add/https%3A%2F%2Fexample.invalid%2Fdemo",other[90]="v2raytun://import/https://example.invalid/demo";
 int bad;int ok=getprofiles(sample,arr,&bad)==1&&EQ(unwrap(link),"https://example.invalid/demo")&&EQ(unwrap(other),"https://example.invalid/demo");
 char q50[]="quattro://import/https%3A%2F%2Fexample.invalid%2Fdemo",d50[]="dimobox://add/https://example.invalid/demo",bad50[]="happ://add/https%3A%2F%2Fexample.invalid%0A";
 ok=ok&&EQ(unwrap(q50),"https://example.invalid/demo")&&EQ(unwrap(d50),"https://example.invalid/demo")&&!unwrap(bad50);
 char mixed[512]="\xef\xbb\xbfhapp://add/vless://11111111-2222-4333-8444-555555555555@192.0.2.1:443?security=tls&type=tcp&sni=example.invalid\rtrojan://demo@example.invalid:443?security=tls&type=ws&path=%2Fdemo";
 ok=ok&&getprofiles(mixed,arr,&bad)==2&&!bad;
 char tr[220]="trojan://demo@example.invalid:443?security=tls&type=ws&path=%2Fdemo";
 char ss[220]="ss://YWVzLTEyOC1nY206ZGVtbw@example.invalid:444";
 char badlink[220]="trojan://demo@example.invalid:443?allowInsecure=1";
 Profile tmp;ok=ok&&parse(tr,&tmp)&&tmp.ws&&tmp.proto==TR&&parse(ss,&tmp)&&tmp.method==1&&!parse(badlink,&tmp);
 TLS*t=calloc(1,sizeof *t);mbedtls_x509_crt_init(&t->ca);int ca=mbedtls_x509_crt_parse(&t->ca,roots,strlen((char*)roots)+1);mbedtls_x509_crt_free(&t->ca);free(t);
 DWORD net45,mask45;
 int t45=subnet45("198.18.2.1/32",&net45,&mask45)&&net45==inet_addr("198.18.2.1")&&!subnet45("0.0.0.0/0",&net45,&mask45)&&!subnet45("127.0.0.0/8",&net45,&mask45)&&!subnet45("10.245.0.0/24",&net45,&mask45)&&!subnet45("192.168.1.1/24",&net45,&mask45)&&boxstart(arr,18089,3);
 int pass=0;
 if(ok&&launch(arr,18088)){
  SOCKET s=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);struct sockaddr_in a={0};a.sin_family=AF_INET;a.sin_addr.s_addr=htonl(INADDR_LOOPBACK);a.sin_port=htons(18088);
  unsigned char b[2];pass=!connect(s,(struct sockaddr*)&a,sizeof a)&&put(s,(unsigned char*)"\5\1\0",3)&&exact(s,b,2)&&b[0]==5&&!b[1];closesocket(s);halt();
 }
 char hy[]="hysteria2://demo@example.invalid:443?sni=example.invalid&obfs=salamander&obfs-password=test";
 char re[]="vless://11111111-2222-4333-8444-555555555555@192.0.2.1:443?security=reality&sni=localhost&flow=xtls-rprx-vision&pbk=izIY_I188EQA3zDr0J2gwM79TbyXwoVIFOhs1omOa38&sid=beef";
 int h2=parse(hy,&tmp)&&tmp.proto==HY&&boxstart(&tmp,18089,1);
 int rl=parse(re,&tmp)&&tmp.reality&&boxstart(&tmp,18089,1);
 char samplewg[]="[Interface]\nPrivateKey = AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8=\nAddress = 172.16.0.2/32\n[Peer]\nPublicKey = izIY/I188EQA3zDr0J2gwM79TbyXwoVIFOhs1omOa38=\nEndpoint = 127.0.0.1:29912\nAllowedIPs = 0.0.0.0/0, ::/0\n";
 int wg=wgparse(samplewg,&tmp)&&boxstart(&tmp,18089,1)&&boxstart(&tmp,18089,0);
 if(wg){wg=0;for(int k=0;k<40;k++){if(tcpLocal(18089,60)){wg=1;break;}Sleep(100);}}boxstop();
 int enrollment=obtain(&tmp,1)==0;int probe=enrollment&&warpProbe(&tmp);int v=testNew();wchar_t out[700];swprintf(out,700,L"Win32 x86  /  Windows %d.%d\r\nVLESS / Trojan / SS, links: %ls\r\nCA parse result: %d\r\nSOCKS5 localhost: %ls\r\nHysteria 2 config: %ls\r\nREALITY Vision config: %ls\r\nWireGuard SOCKS5: %ls\r\nWARP offline + DPAPI: %ls\r\nWARP DNS + UDP + Reserved: %ls\r\nVMess WSS: %ls   TUIC: %ls   AnyTLS: %ls\r\nReject invalid: %ls\r\nTailscale config: %ls\r\nTelegram SOCKS5 handshake: %ls\r\nTAP config + CIDR: %ls",LOBYTE(LOWORD(GetVersion())),HIBYTE(LOWORD(GetVersion())),ok?L"OK":L"FAIL",ca,pass?L"OK":L"FAIL",h2?L"OK":L"FAIL",rl?L"OK":L"FAIL",wg?L"OK":L"FAIL",enrollment?L"OK":L"FAIL",probe?L"OK":L"FAIL",statusOf(v,1),statusOf(v,2),statusOf(v,4),statusOf(v,8),statusOf(v,16),statusOf(v,32),t45?L"OK":L"FAIL");if(quiet){FILE*log=fopen("offline.txt","wb");if(log){fputwc(0xfeff,log);fwprintf(log,L"%ls",out);fclose(log);}}else MessageBoxW(NULL,out,APP,MB_OK);return !(pass&&ca==0&&h2&&rl&&wg&&enrollment&&probe&&t45&&v==63);
}
int WINAPI WinMain(HINSTANCE h,HINSTANCE prev,LPSTR args,int show){
 if(EQ(args,"--route-owner"))return guardMain();
 char deep[8200]={0};int opening=!strncmp(args,"--import ",9);
 if(opening){
  int argc=0;wchar_t**argv=CommandLineToArgvW(GetCommandLineW(),&argc);
  if(!argv||argc!=3||wcscmp(argv[1],L"--import")||!WideCharToMultiByte(CP_UTF8,0,argv[2],-1,deep,8193,NULL,NULL)){if(argv)LocalFree(argv);return 2;}
  LocalFree(argv);
  if(forward50(FindWindowW(L"DimoboxVPNClientXP",NULL),deep))return 0;
 }
 if(!initnet()){MessageBoxW(NULL,L"Ошибка TLS или не найден cacert.pem.",APP,MB_ICONERROR);return 1;} 
 if(!strncmp(args,"--tpws",6)&&strlen(args)==7&&args[6]>='0'&&args[6]<='2')return zServe(args[6]-'0');
 if(!initFolder510(prefRead46()))return 1;
 if(EQ(args,"--flow-menu-test")){
 if(!flowAvailable()||FLOW_COUNT!=24)return 1;
 for(int k=0;k<FLOW_COUNT;k++){
  zChoice=k+3;HMENU m=zBuild50();HMENU s=GetSubMenu(m,1);
  int ok=s&&(GetMenuState(s,500+k,MF_BYCOMMAND)&MF_CHECKED)&&GetMenuItemCount(s)==FLOW_COUNT+3;
  for(int j=0;j<FLOW_COUNT&&ok;j++){wchar_t text[90];ok=GetMenuStringW(s,500+j,text,90,MF_BYCOMMAND)>0&&!wcscmp(text,flowProfiles[j].title)&&((GetMenuState(s,500+j,MF_BYCOMMAND)&MF_CHECKED)!=0)==(j==k);}
  DestroyMenu(m);if(!ok)return k+2;
 }
 return 0;
 }if(EQ(args,"--test"))return selftest(0);if(EQ(args,"--offline"))return selftest(1);WNDCLASSW c={0};c.hIcon=LoadIconW(h,MAKEINTRESOURCEW(1));c.lpfnWndProc=proc;c.hInstance=h;c.hCursor=LoadCursor(NULL,IDC_ARROW);c.hbrBackground=(HBRUSH)(COLOR_BTNFACE+1);c.lpszClassName=L"DimoboxVPNClientXP";RegisterClassW(&c);
 RECT work={0,0,GetSystemMetrics(SM_CXSCREEN),GetSystemMetrics(SM_CYSCREEN)};
 SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0);
 DWORD style=WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_CLIPCHILDREN;
 RECT edges={0};AdjustWindowRect(&edges,style,0);
 size510(work.right-work.left-edges.right+edges.left,work.bottom-work.top-edges.bottom+edges.top);
 RECT size={0,0,width510,height510};AdjustWindowRect(&size,style,0);
 HWND wnd=CreateWindowW(c.lpszClassName,APP,style,work.left+max(0,(work.right-work.left-size.right+size.left)/2),work.top+max(0,(work.bottom-work.top-size.bottom+size.top)/2),size.right-size.left,size.bottom-size.top,NULL,NULL,h,NULL);
 if(!wnd)return 1;if(EQ(args,"--zapret-panel"))switch505(3);
 if(opening&&!acceptLink50(deep,strlen(deep)+1))say(L"Ссылка не поддерживается или зашифрована. Нужен открытый URL.");int autorun=startup50(args);ShowWindow(wnd,autorun&&inTray?SW_HIDE:SW_SHOW);MSG m;
 while(GetMessageW(&m,NULL,0,0)>0)if(m.message==WM_KEYDOWN&&m.wParam==VK_F8)trayMenu();
 else if(m.message==WM_KEYDOWN&&(m.hwnd==wnd||m.hwnd==profiles)&&key510(&m))continue;
 else if(m.message==WM_KEYDOWN&&m.hwnd==profiles&&m.wParam==VK_RETURN)action(4);else if(!(peerWnd&&IsDialogMessageW(peerWnd,&m))&&!IsDialogMessageW(wnd,&m)){TranslateMessage(&m);DispatchMessageW(&m);}return 0;
}


























