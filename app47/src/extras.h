static int checked(const wchar_t*path,const char*expected){
 FILE*f=_wfopen(path,L"rb");if(!f)return 0;
 unsigned char buf[16384],hash[32];mbedtls_sha256_context ctx;mbedtls_sha256_init(&ctx);
 int bad=mbedtls_sha256_starts(&ctx,0);size_t n;while((n=fread(buf,1,sizeof buf,f)))bad|=mbedtls_sha256_update(&ctx,buf,n);
 bad|=ferror(f);fclose(f);bad|=mbedtls_sha256_finish(&ctx,hash);mbedtls_sha256_free(&ctx);
 for(int i=0;i<32;i++)if(hash[i]!=16*hex(expected[2*i])+hex(expected[2*i+1]))bad=1;
 return !bad;
}

static HANDLE tgProcess,tgJob;

static void stopBridge(void){
 if(tgJob){CloseHandle(tgJob);tgJob=NULL;}
 if(tgProcess){WaitForSingleObject(tgProcess,1500);CloseHandle(tgProcess);tgProcess=NULL;}
 tg=0;
}
static int bridgeGreeting(void){
 TLS*t=openlink("127.0.0.1",1443,NULL);if(!t)return 0;
 DWORD tm=1000;setsockopt(t->s,SOL_SOCKET,SO_RCVTIMEO,(char*)&tm,sizeof tm);
 unsigned char b[2];int ok=put(t->s,(unsigned char*)"\5\1\0",3)&&exact(t->s,b,2)&&b[0]==5&&!b[1];drop(t);return ok;
}
static int startBridge(void){
 wchar_t file[MAX_PATH+80],cmd[]=L"TgBridge.exe --local";swprintf(file,MAX_PATH+80,L"%ls\\TgBridge.exe",base);
 if(tgProcess||!checked(file,"D62F7F5F50C3444865F5A9D03F8F48DEAD28771DD27CAAEB0C2A157B4B2F24EB")||tcpLocal(1443,80))return 0;
 STARTUPINFOW si={0};PROCESS_INFORMATION pi={0};si.cb=sizeof si;
 JOBOBJECT_EXTENDED_LIMIT_INFORMATION lim={0};lim.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
 tgJob=CreateJobObjectW(NULL,NULL);
 if(!tgJob||!SetInformationJobObject(tgJob,JobObjectExtendedLimitInformation,&lim,sizeof lim)||
    !CreateProcessW(file,cmd,NULL,NULL,FALSE,CREATE_NO_WINDOW|CREATE_SUSPENDED,NULL,base,&si,&pi)){stopBridge();return 0;}
 tgProcess=pi.hProcess;
 int ok=AssignProcessToJobObject(tgJob,tgProcess)&&ResumeThread(pi.hThread)!=(DWORD)-1;
 CloseHandle(pi.hThread);if(!ok){TerminateProcess(tgProcess,1);stopBridge();return 0;}
 tg=1;return 1;
}
static void scan(void){
 if(tgProcess&&WaitForSingleObject(tgProcess,0)==WAIT_OBJECT_0){stopBridge();say(L"TG WS завершён. Проверьте порт 1443 и cacert.pem.");}
 if(tg==1&&tgProcess&&tcpLocal(1443,50)&&bridgeGreeting()){
  tg=2;say(L"TG WS готов. Выберите SOCKS5 127.0.0.1:1443 в Telegram.");
 }
}
static void tailStart(void){
 if(!idle())return;
 int useTap=MessageBoxW(win,L"Подключить Tailscale через TAP для 100.64.0.0/10?\n\nДа — для приложений и игр по адресам Tailscale. Нужен свободный TAP Dimobox с DHCP и права администратора.\nНет — только локальный SOCKS5.\nОтмена — выйти.",L"Tailscale",MB_YESNOCANCEL|MB_DEFBUTTON2|MB_ICONQUESTION);
 if(useTap==IDCANCEL||!useTap)return;useTap=(useTap==IDYES);
 unsigned port=GetDlgItemInt(win,11,NULL,FALSE);
 if(port<1||port>65535||port==1443||tcpLocal(port,60)){say(L"Выберите свободный порт, например 10808.");return;}
 if(MessageBoxW(win,L"Подключиться к своей сети Tailscale?\n\nСкопируйте одноразовый ключ авторизации своей сети tskey-auth-… в буфер обмена. При подтверждении клиент передаст его Tailscale. Будет создан временный узел dimobox. Данные состояния хранятся в %APPDATA%\\Dimobox\\Tailscale.\n\nИспользуйте только свой ключ и очистите буфер после подключения.",L"Tailscale",MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES)return;
 wchar_t file[MAX_PATH+80];swprintf(file,MAX_PATH+80,L"%ls\\box.exe",base);
 if(!checked(file,"D95D7A85C84055720DD5E4981DC664F0C2A780D6DD51B38D2A8BB1F5944C447D")||!getenv("APPDATA")){say(L"Не найден box.exe или APPDATA.");return;}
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
 tsSince=GetTickCount();tailActive=activeUI=boxstart(&p,port,useTap?2:0);SecureZeroMemory(&p,sizeof p);
 if(activeUI&&useTap){
  memset(&tapRoute,0,sizeof tapRoute);tapRoute.dwForwardDest=inet_addr("100.64.0.0");tapRoute.dwForwardMask=inet_addr("255.192.0.0");tsRoute=1;tapPending=1;tapStart=GetTickCount();say(L"Tailscale запущен. Ожидание TAP и адреса DHCP…");return;}
 say(activeUI?L"Tailscale запускается. Ожидание входа в сеть…":L"Не удалось запустить Tailscale.");
}
static void extra(int id){
 if(id==13){
  if(activeUI&&(tapMode||tsRoute)){say(L"Сначала освободите TAP Dimobox кнопкой «Отключить».");return;}
  wchar_t dir[MAX_PATH+80],exe[MAX_PATH+80],cmd[]=L"javaw.exe -Xmx128m -Djava.net.preferIPv4Stack=true -cp engine.jar;kotlin.jar com.openrad.mobile.engine.DesktopKt";
  swprintf(dir,MAX_PATH+80,L"%ls\\OpenRad",base);
  swprintf(exe,MAX_PATH+80,L"%ls\\runtime\\bin\\javaw.exe",dir);
  STARTUPINFOW si={0};PROCESS_INFORMATION pi={0};si.cb=sizeof si;
  if(!CreateProcessW(exe,cmd,NULL,NULL,FALSE,0,NULL,dir,&si,&pi)){say(L"Не удалось открыть OpenRad. Проверьте комплект и версию Windows.");return;}
  CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
  say(L"OpenRad открыт отдельно. Подключение и выход — в окне OpenRad.");return;
 }
 if(id==7){
  if(tgProcess){stopBridge();say(L"TG WS остановлен.");return;}
  say(startBridge()?L"Запуск Telegram WS на 127.0.0.1:1443…":L"Ошибка TG WS. Проверьте TgBridge.exe и порт 1443.");return;
 }
 if(id==8){if(tailActive){boxstop();activeUI=tailActive=0;say(L"Tailscale остановлен.");}else tailStart();return;}
 if(id==10){wchar_t file[MAX_PATH+80];swprintf(file,MAX_PATH+80,L"%ls\\DimoboxHost.exe",base);
 if((INT_PTR)ShellExecuteW(win,L"open",file,NULL,base,SW_SHOWNORMAL)<=32)say(L"Не найден DimoboxHost.exe.");}
}











