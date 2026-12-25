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
static void zStop(void){
 if(zJob){if(legacy50())TerminateJobObject(zJob,0);CloseHandle(zJob);zJob=NULL;}
 if(zProc){WaitForSingleObject(zProc,1200);CloseHandle(zProc);zProc=NULL;}
 zRunning=0;
}
#include "flow504.h"
static int zLaunch(void){
 if(zChoice>=3)return flowLaunch();
 if(zProc||tcpLocal(10809,60))return 0;
 wchar_t file[MAX_PATH],cmd[64];DWORD len=GetModuleFileNameW(NULL,file,MAX_PATH);if(!len||len>=MAX_PATH)return 0;
 swprintf(cmd,64,L"DimoboxVPNClient.exe --tpws%d",zChoice);
 STARTUPINFOW si={0};PROCESS_INFORMATION pi={0};si.cb=sizeof si;
 JOBOBJECT_EXTENDED_LIMIT_INFORMATION lim={0};lim.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
 zJob=CreateJobObjectW(NULL,NULL);
 if(!zJob||(!legacy50()&&!SetInformationJobObject(zJob,JobObjectExtendedLimitInformation,&lim,sizeof lim))||
 !CreateProcessW(file,cmd,NULL,NULL,FALSE,CREATE_NO_WINDOW|CREATE_SUSPENDED,NULL,base,&si,&pi)){zStop();return 0;}
 zProc=pi.hProcess;
 int ok=AssignProcessToJobObject(zJob,zProc)&&ResumeThread(pi.hThread)!=(DWORD)-1;
 CloseHandle(pi.hThread);
 if(!ok){TerminateProcess(zProc,1);zStop();return 0;}
 zRunning=1;return 1;
}
static void zPoll(void){
 if(!zProc)return;
 if(WaitForSingleObject(zProc,0)==WAIT_OBJECT_0){
 if(zChoice>=3){DWORD code=0;GetExitCodeProcess(zProc,&code);zStop();wchar_t s[200];swprintf(s,200,L"Flowseal завершился (код %lu). Проверьте драйвер, права и списки.",code);say(s);return;}
 zStop();say(L"Zapret XP остановлен. Проверьте порт 10809.");return;}
 if(zChoice>=3){if(zRunning==1){zRunning=2;wchar_t s[140];swprintf(s,140,L"Flowseal запущен • %ls",flowProfiles[zChoice-3].title);say(s);}return;}
 if(zRunning==1&&tcpLocal(10809,80)){zRunning=2;say(L"Zapret XP готов. SOCKS5 127.0.0.1:10809 для TCP 80 и 443.");}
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
 AppendMenuW(m,MF_STRING|(zTesting?MF_GRAYED:0),1,zRunning?L"Остановить Zapret":zChoice>=3?L"Запустить Flowseal":L"Запустить Zapret XP");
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
 if(id==530){MessageBoxW(win,L"Flowseal 2.0.0 • winws2 и WinDivert. Выберите стратегию и нажмите «Запустить Flowseal». Нужны Windows 7 или новее и запуск от администратора. Правила применяются к системному трафику. На старых системах доступен локальный tpws.\n\nПри смене активной стратегии процесс перезапускается. Тест проверяет только HTTPS, без проверки звонков и видео. Автозапуск не повышает права.",L"Zapret",MB_OK);return;}
 if(id>=500&&id<500+FLOW_COUNT&&flowAvailable()&&!zTesting)id=13+id-500;
 if(id==1&&zChoice>=3&&!zRunning){
 if(MessageBoxW(win,L"Запустить Flowseal с системным драйвером WinDivert? Он обрабатывает сетевой трафик всех приложений. Не запускайте одновременно другую копию Zapret.",APP,MB_YESNO|MB_DEFBUTTON2)==IDYES)say(zLaunch()?L"Запуск Flowseal…":L"Не удалось запустить Flowseal.");return;
 }
 if(id==1){if(zRunning){zStop();say(L"Zapret остановлен.");}else say(zLaunch()?L"Запуск Zapret XP…":L"Не удалось запустить Zapret XP. Проверьте порт 10809.");}
 if(id==5&&zTesting){zCancel=1;say(L"Завершаю текущий запрос…");return;}
 if(((id==5&&!(zRunning&&zChoice>=3))||(id==2&&zRunning==2))&&!zTesting&&MessageBoxW(win,id==5?L"Проверить три режима шестью HTTPS-запросами к www.youtube.com и discord.com? Текущий режим останется без изменений.":L"Отправить HTTPS-запросы к www.youtube.com и discord.com через выбранный режим Zapret?",L"Проверка соединения",MB_YESNO|MB_DEFBUTTON2)==IDYES){
  zCancel=0;zTesting=1;HANDLE h=(HANDLE)_beginthreadex(NULL,0,zTestWorker,(void*)(uintptr_t)(id==5),0,NULL);
  if(h){CloseHandle(h);say(L"Проверяю YouTube и Discord…");}else{zTesting=0;say(L"Не удалось запустить тест.");}
 }
 if(id==3){
  if(!automatic&&MessageBoxW(win,L"Запускать Dimobox и выбранный режим Zapret при каждом входе текущего пользователя? Туннель и VPN автоматически не включаются.",APP,MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES)return;
  say(auto46(!automatic)?(automatic?L"Автозапуск отключён.":L"Автозапуск Zapret включён."):L"Не удалось изменить автозапуск.");
 }
 if(id==4)MessageBoxW(win,L"Укажите SOCKS5 127.0.0.1:10809 в приложении. Поддерживаются TCP 80 и 443. Для выбранных доменов YouTube и Discord применяется обработка TLS из tpws. UDP, QUIC и голос Discord через этот порт не идут.\n\nСистемный TAP настраивается отдельно. При включённом полном туннеле исходящие соединения Zapret также пойдут через VPN.",L"Zapret XP  /  tpws",MB_OK);
 if(id>=10&&id<13+FLOW_COUNT&&!zTesting){
  int was=zRunning&&!(zChoice<3&&id>=13);zStop();zChoice=id-10;HKEY k;DWORD v=zChoice;int saved=0;
  if(!RegCreateKeyExW(HKEY_CURRENT_USER,pref46,0,NULL,0,KEY_SET_VALUE,NULL,&k,NULL)){
   saved=!RegSetValueExW(k,L"Mode",0,REG_DWORD,(BYTE*)&v,sizeof v);RegCloseKey(k);
  }
  if(was&&!zLaunch())say(L"Ошибка перезапуска Zapret.");else say(saved?L"Режим Zapret сохранён.":L"Режим выбран до выхода из программы.");
 }
}
static void zMenu(void){
 HMENU m=zBuild50();POINT p;GetCursorPos(&p);SetForegroundWindow(win);
 int id=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,win,NULL);
 DestroyMenu(m);zCommand50(id);
}
