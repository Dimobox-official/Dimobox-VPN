static HANDLE zProc,zJob;
static int zTesting,zChoice;
static const wchar_t*run46=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const wchar_t*pref46=L"Software\\Dimobox\\ZapretXP";
static DWORD prefRead46(void){
 HKEY key;DWORD value=0,type=0,n=sizeof value;
 if(RegOpenKeyExW(HKEY_CURRENT_USER,pref46,0,KEY_QUERY_VALUE,&key)==0){
  if(RegQueryValueExW(key,L"Mode",NULL,&type,(BYTE*)&value,&n)||type!=REG_DWORD||value>26)value=0;
  RegCloseKey(key);
 }
 return value;
}
static int startFlags50(int set){
 wchar_t cmd[MAX_PATH+60],file[MAX_PATH],value[MAX_PATH+60]={0};
 DWORD n=sizeof value,type=0,len=GetModuleFileNameW(NULL,file,MAX_PATH);
 if(!len||len>=MAX_PATH)return 0;
 HKEY k;
 if(set<0){
  if(RegOpenKeyExW(HKEY_CURRENT_USER,run46,0,KEY_QUERY_VALUE,&k))return 0;
  LONG rc=RegQueryValueExW(k,L"DimoboxZapretXP46",NULL,&type,(BYTE*)value,&n);
  RegCloseKey(k);if(rc||type!=REG_SZ||n>=sizeof value)return 0;
  swprintf(cmd,MAX_PATH+60,L"\"%ls\" --zap-start",file);
  if(!lstrcmpiW(cmd,value))return 131;
  swprintf(cmd,MAX_PATH+60,L"\"%ls\" --startup ",file);
  size_t l=wcslen(cmd);
  if(_wcsnicmp(cmd,value,l)||wcslen(value)!=l+3)return 0;
  for(int i=0;i<3;i++)if(value[l+i]<'0'||value[l+i]>'9')return 0;
  int flags=_wtoi(value+l);return flags<=255?flags:0;
 }
 if(!(set&127))set=0;
 if(!set&&!startFlags50(-1))return 1;
 swprintf(cmd,MAX_PATH+60,L"\"%ls\" --startup %03d",file,set);
 if(wcslen(cmd)>=260||RegCreateKeyExW(HKEY_CURRENT_USER,run46,0,NULL,0,KEY_SET_VALUE,NULL,&k,NULL))return 0;
 LONG rc=set?RegSetValueExW(k,L"DimoboxZapretXP46",0,REG_SZ,(BYTE*)cmd,(wcslen(cmd)+1)*sizeof(wchar_t)):RegDeleteValueW(k,L"DimoboxZapretXP46");
 RegCloseKey(k);return !rc;
}
static int auto46(int set){
 int f=startFlags50(-1);
 return set<0?!!(f&2):startFlags50(set?(f?f|2:130):f&~2);
}
static void zStop(void){ if(zProc)log512(L"Zapret. Завершение процесса");
 if(zJob){if(legacy50())TerminateJobObject(zJob,0);CloseHandle(zJob);zJob=NULL;}
 if(zProc){WaitForSingleObject(zProc,1200);CloseHandle(zProc);zProc=NULL;}
 zRunning=0;
}
static DWORD zStarted510;
// Keep only fixed labels and numeric errors, never the main status line.
static wchar_t zFailure511[280];
static int zDescribe511(DWORD code,int flow,wchar_t *s){
 unsigned stage=(code>>16)&255,err=code&65535;
 if(flow||(code>>24)!=0x5a||stage<1||stage>ZACCEPT511)return 0;
 const wchar_t*steps[]={L"",L"создание сокета",L"настройка сокета",L"привязка порта",L"ожидание подключений",L"приём подключения"};
 const wchar_t*hint=L"Проверьте состояние сети Windows.";
 switch(err){
 case WSAEADDRINUSE:hint=L"Порт 10809 занят. Проверьте, не запущена ли вторая копия tpws.";break;
 case WSAEACCES:hint=L"Windows запретила доступ к сокету. Порт может быть зарезервирован.";break;
 case WSAEADDRNOTAVAIL:case WSAENETDOWN:case WSANOTINITIALISED:case WSASYSNOTREADY:
 hint=L"Локальная сеть TCP/IP недоступна. Повторите запуск после инициализации сети Windows.";break;
 }
 swprintf(s,280,L"tpws %d, %ls. Ошибка Winsock %u. %ls",zChoice+1,steps[stage],err,hint);
 return 1;
}
static int zError510(const wchar_t*text){
 say(text);MessageBoxW(win,text,L"Dimobox VPN   /   Zapret",MB_OK|MB_ICONWARNING);
 return 0;
}
static const wchar_t*zLoaderHint510(DWORD code,int flow){
 switch(code){
  case 0xc0000135UL:return flow?L"Отсутствует DLL. Нажмите «Проверка» и проверьте cygwin1.dll и WinDivert.dll в папке Flowseal\\bin.":L"Не найдена библиотека клиента. Проверьте комплект установки.";
  case 0xc0000138UL:case 0xc0000139UL:return L"В библиотеке нет требуемой функции. Проверьте совместимость комплекта с вашей версией Windows.";
  case 0xc000007bUL:return L"Неверный формат EXE или DLL. Проверьте, что разрядность всех компонентов совпадает.";
  case 0xc0000142UL:return L"Не удалось инициализировать библиотеку. Проверьте комплект и журнал приложений Windows.";
  case 0xc0000428UL:return L"Windows не смогла проверить цифровую подпись компонента. Проверьте обновления Windows и источник установки.";
  case 0xc000001dUL:return L"Процессор не поддерживает инструкцию этой сборки.";
  case 0xc0000005UL:return L"Ошибка доступа к памяти. Подробности могут быть в журнале приложений Windows.";
 }
 return NULL;
}
// Commit handles only once the suspended child has joined our own job and resumed.
static int zCreate510(const wchar_t*file,wchar_t*cmd,const wchar_t*dir,int flow){
 if(zProc||zJob)return zError510(L"Zapret уже запущен. Сначала остановите его в Dimobox.");
 STARTUPINFOW si={sizeof si};PROCESS_INFORMATION pi={0};
 JOBOBJECT_EXTENDED_LIMIT_INFORMATION lim={0};
 lim.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
 const wchar_t*stage=L"Создание группы процессов";
 const wchar_t*hint=NULL;
 int created=0;
 DWORD err;
 HANDLE jobHandle=CreateJobObjectW(NULL,NULL);
 if(!jobHandle){err=GetLastError();goto failed;}
 stage=L"Настройка группы процессов";
 if(!legacy50()&&!SetInformationJobObject(jobHandle,JobObjectExtendedLimitInformation,&lim,sizeof lim)){err=GetLastError();goto failed;}
 stage=flow?L"Запуск winws2.exe":L"Запуск локального tpws";
 if(!CreateProcessW(file,cmd,NULL,NULL,FALSE,CREATE_NO_WINDOW|CREATE_SUSPENDED,NULL,dir,&si,&pi)){
  err=GetLastError();
  if(err==740&&flow)hint=L"WinDivert требует прав администратора. На вкладке Zapret нажмите «Права UAC» и подтвердите запрос Windows только для доверенной установки. Локальный tpws работает без повышения прав.";
  else if(err==ERROR_FILE_NOT_FOUND||err==ERROR_PATH_NOT_FOUND)hint=L"Не найден исполняемый файл или его папка. Проверьте комплект установки.";
  else if(err==ERROR_MOD_NOT_FOUND)hint=zLoaderHint510(0xc0000135UL,flow);
  else if(err==ERROR_BAD_EXE_FORMAT||err==216)hint=zLoaderHint510(0xc000007bUL,flow);
  else if(err==577)hint=zLoaderHint510(0xc0000428UL,flow);
  goto failed;
 }
 created=1;
 stage=L"Добавление процесса в группу";
 if(!AssignProcessToJobObject(jobHandle,pi.hProcess)){
  err=GetLastError();
  if(err==ERROR_ACCESS_DENIED)hint=L"В Windows 7 процесс может уже входить в группу другой программы. Закройте Dimobox и откройте его обычным ярлыком из меню «Пуск».";
  goto failed;
 }
 stage=L"Возобновление потока запуска";
 if(ResumeThread(pi.hThread)==(DWORD)-1){err=GetLastError();goto failed;}
 CloseHandle(pi.hThread);
 zJob=jobHandle;zProc=pi.hProcess;zStarted510=GetTickCount();zRunning=1;
 return 1;
failed:{
  if(created){
   CloseHandle(pi.hThread);
   TerminateProcess(pi.hProcess,1);
   WaitForSingleObject(pi.hProcess,1200);CloseHandle(pi.hProcess);
  }
  if(jobHandle)CloseHandle(jobHandle);
  wchar_t text[512],systemText[240]={0};
  if(!hint&&FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM|FORMAT_MESSAGE_IGNORE_INSERTS,NULL,err,0,systemText,240,NULL))hint=systemText;
  swprintf(text,512,L"%ls. Ошибка Windows %lu. %ls",stage,err,hint?hint:L"Повторите запуск и проверьте журнал приложений Windows.");
  swprintf(zFailure511,280,L"%ls %d. %ls. Ошибка Windows %lu.",flow?L"Flowseal":L"tpws",flow?zChoice-2:zChoice+1,stage,err); log512(L"%ls",zFailure511);return zError510(text);
 }
}
#include "flow504.h"
static int zLaunch(void){ log512(L"Запуск %ls %d",zChoice>=3?L"Flowseal":L"tpws",zChoice>=3?zChoice-2:zChoice+1); zFailure511[0]=0;
 if(zChoice>=3)return flowLaunch();
 if(tcpLocal(10809,60)){lstrcpyW(zFailure511,L"tpws. Порт 10809 уже занят. Проверьте, не запущена ли другая копия локального tpws.");log512(L"%ls",zFailure511);return zError510(zFailure511);}
 wchar_t file[MAX_PATH],cmd[64];DWORD len=GetModuleFileNameW(NULL,file,MAX_PATH);
 if(!len||len>=MAX_PATH)return zError510(L"Не удалось определить путь к Dimobox. Проверьте длину пути установки.");
 swprintf(cmd,64,L"DimoboxVPNClient.exe --tpws%d",zChoice);
 return zCreate510(file,cmd,base,0);
}
static void zPoll(void){
 if(!zProc)return;
 if(WaitForSingleObject(zProc,0)==WAIT_OBJECT_0){
  DWORD code=0;int flow=zChoice>=3,early=GetTickCount()-zStarted510<5000;
  int known=GetExitCodeProcess(zProc,&code);zStop();
  if(!known){say(L"Zapret завершился. Не удалось прочитать код выхода.");return;}
  if(zDescribe511(code,flow,zFailure511)){
   log512(L"%ls",zFailure511);if(early)zError510(zFailure511);else say(zFailure511);
   return;
  }
  swprintf(zFailure511,280,L"%ls %d. Код выхода %lu (0x%08lX).",flow?L"Flowseal":L"tpws",flow?zChoice-2:zChoice+1,code,code);
  const wchar_t*hint=zLoaderHint510(code,flow);
  if(!hint&&!flow&&code==2)hint=L"Не удалось открыть локальный порт 10809. Возможно, он уже занят.";
  if(!hint&&!flow&&code==3)hint=L"Локальный прокси перестал принимать подключения.";
  if(!hint&&flow&&(code||early))hint=L"Нажмите «Проверка» на вкладке Zapret. Проверьте наличие файлов, права и загрузку драйвера WinDivert.";
  wchar_t s[512];swprintf(s,512,L"%ls завершился. Код %lu (0x%08lX). %ls",flow?L"Flowseal":L"tpws",code,code,hint?hint:L"");
  log512(L"%ls",zFailure511);if(early)zError510(s);else say(s);
  return;
 }
 if(zChoice>=3){if(zRunning==1){zRunning=2;log512(L"Flowseal. Процесс запущен");wchar_t s[140];swprintf(s,140,L"Flowseal запущен • %ls",flowProfiles[zChoice-3].title);say(s);}return;}
 if(zRunning==1&&tcpLocal(10809,80)){zRunning=2;log512(L"tpws. Локальный порт готов");say(L"Локальный tpws готов. SOCKS5 127.0.0.1:10809 для TCP 80 и 443.");}
}
static volatile LONG zCancel;
static int zCodes[3][2];static DWORD zTimes[3];
static unsigned __stdcall zTestWorker(void*arg){
 int multi=arg!=NULL;
 for(int k=0;k<(multi?3:1)&&!zCancel;k++){
  zMode=k;DWORD start=GetTickCount();
  zCodes[k][0]=zProbe("www.youtube.com",1,multi?1:zChoice>=3?2:0);
  if(!zCancel)zCodes[k][1]=zProbe("discord.com",1,multi?1:zChoice>=3?2:0);
  zTimes[k]=GetTickCount()-start;
 }
 PostMessageW(win,WM_APP+46,multi,0);return 0;
}
static void zReport(int multi){
 zTesting=0;if(zCancel){say(L"Тест Zapret остановлен.");return;}
 wchar_t report[720]=L"",line[140];int best=-1,score=0;
 for(int k=0;k<(multi?3:1);k++){
  int a=zCodes[k][0],b=zCodes[k][1],s=(a>=200&&a<400)+(b>=200&&b<400);
  if(s>score||(s&&s==score&&best>=0&&zTimes[k]<zTimes[best])){score=s;best=k;}
  if(!multi&&zChoice>=3)swprintf(line,140,L"%ls   YouTube %d   Discord %d   %lu мс\n",flowProfiles[zChoice-3].title,a,b,zTimes[k]);else swprintf(line,140,L"№ %d     YouTube  %d     Discord  %d     %lu мс\n",multi?k+1:zChoice+1,a,b,zTimes[k]);wcscat(report,line);
 }
 if(multi&&best>=0){swprintf(line,140,L"\nЛучший результат в этом тесте у режима № %d.\n",best+1);wcscat(report,line);}
 wcscat(report,L"\nПоказаны HTTP-коды и общее время двух запросов. 0 означает отсутствие проверенного ответа. Видео и голос этим тестом не проверяются.");
 say(L"Проверка Zapret завершена.");MessageBoxW(win,report,L"Zapret   /   Проверка HTTPS",MB_OK);
}

static HMENU zBuild50(void){
 HMENU m=CreatePopupMenu();int automatic=auto46(-1);
 AppendMenuW(m,MF_STRING|(zTesting?MF_GRAYED:0),1,zRunning?L"Остановить Zapret":zChoice>=3?L"Запустить Flowseal":L"Запустить локальный tpws");
 flowMenu(m);
 if(zChoice>=3)AppendMenuW(m,MF_STRING|MF_GRAYED,0,flowProfiles[zChoice-3].title);
 AppendMenuW(m,MF_STRING|(zTesting||zRunning!=2?MF_GRAYED:0),2,zTesting?L"Тест выполняется…":L"Тест YouTube и Discord…");
 AppendMenuW(m,MF_STRING|(!zTesting&&zRunning&&zChoice>=3?MF_GRAYED:0),5,zTesting?L"Отменить тест":L"Сравнить три режима tpws…");
 AppendMenuW(m,MF_SEPARATOR,0,NULL);
 const wchar_t*names46[]={L"1   TLS  /  начало имени",L"2   TLS  /  начало сообщения",L"3   TLS  /  середина имени"};
 for(int i=0;i<3;i++)AppendMenuW(m,MF_STRING|(zChoice==i?MF_CHECKED:0)|(zTesting?MF_GRAYED:0),10+i,names46[i]);
 AppendMenuW(m,MF_SEPARATOR,0,NULL);
 AppendMenuW(m,MF_STRING|(automatic?MF_CHECKED:0),3,L"Автозапуск при входе в Windows");
 AppendMenuW(m,MF_STRING,4,L"Настройка приложений для tpws…");
 return m;
}
static void zCommand50(int id){
 int automatic=auto46(-1);
 if(!id)return;
 if(id==530){MessageBoxW(win,L"Flowseal 2.0.0 использует winws2 и системный драйвер WinDivert. Нужны Windows 7 или новее и права администратора. На вкладке Zapret нажмите «Проверка», затем при необходимости «Права UAC». Выберите профиль и нажмите «Запустить».\n\nПравила затрагивают все приложения. Смена активного профиля перезапускает процесс. Тест HTTPS не проверяет звонки и видео. Автозапуск не повышает права. Для локального tpws системный драйвер не нужен.",L"Zapret",MB_OK|MB_ICONINFORMATION);return;}
 if(id>=500&&id<500+FLOW_COUNT){
  if(zTesting)return;
  if(!flowAvailable()){log512(L"Flowseal недоступен");zError510(L"Компонент Flowseal недоступен. На вкладке Zapret нажмите «Проверка».");return;}
  id=13+id-500;
 }
 if(id==1){
  if(zTesting)return;
  if(zRunning){zStop();say(L"Zapret остановлен.");return;}
  if(zChoice>=3&&MessageBoxW(win,L"Запустить Flowseal с системным драйвером WinDivert? Он обрабатывает сетевой трафик всех приложений. Не запускайте одновременно другую копию Zapret.",APP,MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES)return;
  if(zLaunch())say(zChoice>=3?L"Запуск Flowseal…":L"Запуск локального tpws…");
  return;
 }
 if(id==5&&zTesting){zCancel=1;say(L"Завершаю текущий запрос…");return;}
 if(((id==5&&!(zRunning&&zChoice>=3))||(id==2&&zRunning==2))&&!zTesting&&MessageBoxW(win,id==5?L"Проверить три режима шестью HTTPS-запросами к www.youtube.com и discord.com? Текущий режим останется без изменений.":L"Отправить HTTPS-запросы к www.youtube.com и discord.com через выбранный режим Zapret?",L"Проверка соединения",MB_YESNO|MB_DEFBUTTON2)==IDYES){
  zCancel=0;zTesting=1;HANDLE h=(HANDLE)_beginthreadex(NULL,0,zTestWorker,(void*)(uintptr_t)(id==5),0,NULL);
  if(h){CloseHandle(h);say(L"Проверяю YouTube и Discord…");}else{zTesting=0;say(L"Не удалось запустить тест.");}
 }
 if(id==3){
  if(!automatic&&MessageBoxW(win,L"Запускать Dimobox и выбранный режим Zapret при каждом входе текущего пользователя? Туннель и VPN автоматически не включаются.",APP,MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES)return;
  say(auto46(!automatic)?(automatic?L"Автозапуск отключён.":L"Автозапуск Zapret включён."):L"Не удалось изменить автозапуск.");
 }
 if(id==4)MessageBoxW(win,L"Локальный tpws работает без системного драйвера и прав администратора. Укажите SOCKS5 127.0.0.1:10809 в приложении. Поддерживаются TCP 80 и 443. Для выбранных доменов YouTube и Discord применяется обработка TLS из tpws. UDP, QUIC и голос Discord через этот порт не идут.\n\nСистемный TAP настраивается отдельно. При включённом полном туннеле исходящие соединения Zapret также пойдут через VPN.",L"Zapret   /   Локальный tpws",MB_OK);
 if(id>=10&&id<13+FLOW_COUNT&&!zTesting){
  int was=zRunning&&!(zChoice<3&&id>=13);zStop();zChoice=id-10;HKEY k;DWORD v=zChoice;int saved=0;
  if(!RegCreateKeyExW(HKEY_CURRENT_USER,pref46,0,NULL,0,KEY_SET_VALUE,NULL,&k,NULL)){
   saved=!RegSetValueExW(k,L"Mode",0,REG_DWORD,(BYTE*)&v,sizeof v);RegCloseKey(k);
  }
  if(was&&!zLaunch())return;
  say(saved?L"Режим Zapret сохранён.":L"Режим выбран до выхода из программы.");
 }
}
static void zMenu(void){
 HMENU m=zBuild50();POINT p;GetCursorPos(&p);SetForegroundWindow(win);
 int id=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,win,NULL);
 DestroyMenu(m);zCommand50(id);
}
