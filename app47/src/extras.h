static int checked(const wchar_t*path,const char*expected){
 FILE*f=_wfopen(path,L"rb");if(!f)return 0;
 unsigned char buf[16384],hash[32];mbedtls_sha256_context ctx;mbedtls_sha256_init(&ctx);
 int bad=mbedtls_sha256_starts(&ctx,0);size_t n;while((n=fread(buf,1,sizeof buf,f)))bad|=mbedtls_sha256_update(&ctx,buf,n);
 bad|=ferror(f);fclose(f);bad|=mbedtls_sha256_finish(&ctx,hash);mbedtls_sha256_free(&ctx);
 for(int i=0;i<32;i++)if(hash[i]!=16*hex(expected[2*i])+hex(expected[2*i+1]))bad=1;
 return !bad;
}

#include "tglaunch.h"
static HANDLE tgProcess,tgJob;

static void stopBridge(void){
 if(tgJob){if(legacy50())TerminateJobObject(tgJob,0);CloseHandle(tgJob);tgJob=NULL;}
 if(tgProcess){WaitForSingleObject(tgProcess,1500);CloseHandle(tgProcess);tgProcess=NULL;}
 tg=0;tgOffer=0;
}
static int bridgeGreeting(void){
 TLS*t=openlink("127.0.0.1",tgPort,NULL);if(!t)return 0;
 DWORD tm=1000;setsockopt(t->s,SOL_SOCKET,SO_RCVTIMEO,(char*)&tm,sizeof tm);
 unsigned char b[2];int ok=put(t->s,(unsigned char*)"\5\1\0",3)&&exact(t->s,b,2)&&b[0]==5&&!b[1];drop(t);return ok;
}
static int startBridge(void){
 wchar_t file[MAX_PATH+80],cmd[80];tgPort=tcpLocal(1443,80)?1444:1443;wcscpy(cmd,tgPort==1443?L"TgBridge.exe --local":L"TgBridge.exe --local-alt");swprintf(file,MAX_PATH+80,L"%ls\\TgBridge.exe",base);
 if(tgProcess||!checked(file,"A06680D61EE39651CA6E916BAD97E58C4505162A1A47D7CA07946B32721465E7")||tcpLocal(tgPort,80))return 0;
 STARTUPINFOW si={0};PROCESS_INFORMATION pi={0};si.cb=sizeof si;
 JOBOBJECT_EXTENDED_LIMIT_INFORMATION lim={0};lim.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
 tgJob=CreateJobObjectW(NULL,NULL);
 if(!tgJob||(!legacy50()&&!SetInformationJobObject(tgJob,JobObjectExtendedLimitInformation,&lim,sizeof lim))||
    !CreateProcessW(file,cmd,NULL,NULL,FALSE,CREATE_NO_WINDOW|CREATE_SUSPENDED,NULL,base,&si,&pi)){stopBridge();return 0;}
 tgProcess=pi.hProcess;
 int ok=AssignProcessToJobObject(tgJob,tgProcess)&&ResumeThread(pi.hThread)!=(DWORD)-1;
 CloseHandle(pi.hThread);if(!ok){TerminateProcess(tgProcess,1);stopBridge();return 0;}
 tg=1;return 1;
}
static void scan(void){
 if(tgProcess&&WaitForSingleObject(tgProcess,0)==WAIT_OBJECT_0){stopBridge();say(L"TG WS завершён. Проверьте порты 1443, 1444 и cacert.pem.");}
 if(tg==1&&tgProcess&&tcpLocal(tgPort,50)&&bridgeGreeting()){
  tg=2;say(tgPort==1444?L"TG WS готов. Выберите SOCKS5 127.0.0.1:1444 в Telegram.":L"TG WS готов. Выберите SOCKS5 127.0.0.1:1443 в Telegram.");
  if(tgOffer){tgOffer=0;tgPrompt50(tgPort);}
 }
}
static void tailMode507(int side){
 if(sideTail.process||tailActive){say(L"Tailscale уже запущен.");return;}
 if(!side&&!idle())return;
 int useTap=side?IDNO:MessageBoxW(win,L"Подключить Tailscale через TAP для 100.64.0.0/10?\n\nДа — для приложений и игр по адресам Tailscale. Нужен свободный TAP Dimobox с DHCP и права администратора.\nНет — только локальный SOCKS5.\nОтмена — выйти.",L"Tailscale",MB_YESNOCANCEL|MB_DEFBUTTON2|MB_ICONQUESTION);
 if(useTap==IDCANCEL||!useTap)return;useTap=(useTap==IDYES);
 unsigned port=side?10811:GetDlgItemInt(win,11,NULL,FALSE);
 if(port<1||port>65535||port==1443||tcpLocal(port,60)){say(L"Выберите свободный порт, например 10808.");return;}
 if(MessageBoxW(win,L"Подключиться к своей сети Tailscale?\n\nСкопируйте одноразовый ключ авторизации своей сети tskey-auth-… в буфер обмена. При подтверждении клиент передаст его Tailscale. Будет создан временный узел dimobox. Данные состояния хранятся в %APPDATA%\\Dimobox\\Tailscale.\n\nИспользуйте только свой ключ и очистите буфер после подключения.",L"Tailscale",MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES)return;
 wchar_t file[MAX_PATH+80];swprintf(file,MAX_PATH+80,L"%ls\\box.exe",base);
 if(!checked(file,"0A6121C9807FEF700A2AD36378AF54FA77FA1DD37109957789DEE6C6E191C808")||!getenv("APPDATA")){say(L"Не найден box.exe или APPDATA.");return;}
 Profile p={0};p.proto=TS;
 if(OpenClipboard(win)){
  HANDLE h=GetClipboardData(CF_UNICODETEXT);wchar_t*key=h?GlobalLock(h):NULL;
  if(key){size_t cap=GlobalSize(h)/sizeof *key;size_t n=0;
   while(n<cap&&n<sizeof p.password-1&&key[n]&&key[n]<128){p.password[n]=(char)key[n];n++;}
   if(n>=cap||key[n])p.password[0]=0;
   GlobalUnlock(h);}
  CloseClipboard();
 }
 size_t n=strlen(p.password);
 if(n<18||strncmp(p.password,"tskey-auth-",11)||strspn(p.password,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=n){
  SecureZeroMemory(&p,sizeof p);say(L"В буфере нет корректного ключа Tailscale.");return;
 }
 if(side){
  int started=start507(&p,10811,0,&sideTail);SecureZeroMemory(&p,sizeof p);
  say(started?L"Tailscale • локальный порт 10811, вход в сеть…":L"Не удалось запустить Tailscale на порту 10811.");return;
 }
 tsSince=GetTickCount();tailActive=activeUI=boxstart(&p,port,useTap?2:0);SecureZeroMemory(&p,sizeof p);
 if(activeUI&&useTap){
  memset(&tapRoute,0,sizeof tapRoute);tapRoute.dwForwardDest=inet_addr("100.64.0.0");tapRoute.dwForwardMask=inet_addr("255.192.0.0");tsRoute=1;tapPending=1;tapStart=GetTickCount();say(L"Tailscale запущен. Ожидание TAP и адреса DHCP…");return;}
 say(activeUI?L"Tailscale запускается. Ожидание входа в сеть…":L"Не удалось запустить Tailscale.");
}
static void tailStart(void){tailMode507(0);}
static void extra(int id){
 if(id==13){
  if(activeUI&&(tapMode||tsRoute)){say(L"Сначала освободите TAP Dimobox кнопкой «Отключить».");return;}
  wchar_t dir[MAX_PATH+80],exe[MAX_PATH+80],cmd[]=L"javaw.exe -Xmx128m -Djava.net.preferIPv4Stack=true -cp engine.jar;kotlin.jar com.openrad.mobile.engine.DesktopKt";
  swprintf(dir,MAX_PATH+80,L"%ls\\OpenRad",base);
  swprintf(exe,MAX_PATH+80,L"%ls\\runtime\\bin\\javaw.exe",dir);
  STARTUPINFOW si={0};PROCESS_INFORMATION pi={0};si.cb=sizeof si;
  if(legacy50()&&GetFileAttributesW(exe)==INVALID_FILE_ATTRIBUTES){
   HKEY k;wchar_t home[MAX_PATH]={0};DWORD bytes=sizeof(home)-2,type=0;
   if(!RegOpenKeyExW(HKEY_LOCAL_MACHINE,L"SOFTWARE\\JavaSoft\\Java Runtime Environment\\1.6",0,KEY_QUERY_VALUE,&k)){
    if(!RegQueryValueExW(k,L"JavaHome",NULL,&type,(BYTE*)home,&bytes)&&type==REG_SZ&&home[0]&&home[1]==':'&&home[2]=='\\')
     swprintf(exe,MAX_PATH+80,L"%ls\\bin\\javaw.exe",home);
    RegCloseKey(k);
   }
   if(GetFileAttributesW(exe)==INVALID_FILE_ATTRIBUTES){MessageBoxW(win,L"Для OpenRad в Windows 2000 нужна совместимая Java 6 x86. Клиент ищет установленную Java 6 или OpenRad\\runtime\\bin\\javaw.exe. Используйте изолированную систему.",APP,MB_ICONINFORMATION);return;}
  }
  if(!CreateProcessW(exe,cmd,NULL,NULL,FALSE,0,NULL,dir,&si,&pi)){say(L"Не удалось открыть OpenRad. Проверьте комплект и версию Windows.");return;}
  CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
  say(L"OpenRad открыт отдельно. Подключение и выход — в окне OpenRad.");return;
 }
 if(id==7){
  if(tgProcess){stopBridge();say(L"TG WS остановлен.");return;}
  tgOffer=startBridge();say(tgOffer?L"Запуск Telegram WS…":L"Ошибка TG WS. Проверьте TgBridge.exe и порты 1443, 1444.");return;
 }
 if(id==8){if(tailActive){boxstop();activeUI=tailActive=0;say(L"Tailscale остановлен.");}else tailStart();return;}
 if(id==10){wchar_t file[MAX_PATH+80];swprintf(file,MAX_PATH+80,L"%ls\\DimoboxHost.exe",base);
 if((INT_PTR)ShellExecuteW(win,L"open",file,NULL,base,SW_SHOWNORMAL)<=32)say(L"Не найден DimoboxHost.exe.");}
}












