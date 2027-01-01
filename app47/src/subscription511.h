// HTTPS subscription imports. No hardware identifiers, client impersonation or redirects.
#include "mbedtls/md.h"
#define SUBSCR_VERSION511 "5.1.3"
#define HEADROOM511 32768
typedef enum {
 SUB_OK, SUB_INVALID, SUB_LOCAL_ID, SUB_NETWORK, SUB_MALFORMED, SUB_TOO_LARGE,
 SUB_COMPRESSED, SUB_REDIRECT, SUB_HTTP, SUB_NO_ID, SUB_LIMIT, SUB_MEMORY
} SubResult511;
typedef struct {
 char host[254],origin[264];
 int port;
} SubServer511;
typedef struct {
 char *url,*body;
 SubServer511 server;
 SubResult511 result;
 int code,withID,active,html,requested;
} Subscription511;

static int subscriptionServer511(const char *url,SubServer511 *server){
 if(!url||!starts(url,"https://")||strlen(url)>8192)return 0;
 for(const unsigned char *p=(const unsigned char*)url;*p;p++)if(*p<=32||*p==127||*p=='\\')return 0;
 const char *begin=url+8,*end=strpbrk(begin,"/?#");
 if(!end||*end!='/'||end==begin||end-begin>259)return 0;
 const char *sep=memchr(begin,':',end-begin);
 size_t len=(sep?sep:end)-begin;
 if(!len||len>=sizeof server->host)return 0;
 for(size_t i=0;i<len;i++){
  unsigned char ch=begin[i];
  if(ch>=128)return 0;
  server->host[i]=(char)tolower(ch);
 }
 server->host[len]=0;
 if(!validhost(server->host)||server->host[0]=='.'||server->host[len-1]=='.'||strstr(server->host,".."))return 0;
 server->port=443;
 if(sep){
  if(end-sep==1||end-sep>6)return 0;
  int port=0;
  while(++sep<end){if(!isdigit((unsigned char)*sep))return 0;port=port*10+(*sep-'0');}
  if(!port||port>65535)return 0;
  server->port=port;
 }
 if(server->port==443)strcpy(server->origin,server->host);
 else snprintf(server->origin,sizeof server->origin,"%s:%d",server->host,server->port);
 return 1;
}

// A per-user application secret is created only after consent. Never overwrite an
// unreadable value: silently rotating it could consume another device slot.
static int loadSeed511(unsigned char seed[32]){
 int ok=0;
 HANDLE mutex=CreateMutexW(NULL,FALSE,L"Local\\DimoboxVPN-SubscriptionSeedV1");
 if(!mutex)return 0;
 DWORD wait=WaitForSingleObject(mutex,3000);
 if(wait==WAIT_OBJECT_0||wait==WAIT_ABANDONED){
  HKEY key;
  if(RegCreateKeyExW(HKEY_CURRENT_USER,L"Software\\Dimobox\\VPNClient",0,NULL,0,
       KEY_QUERY_VALUE|KEY_SET_VALUE,NULL,&key,NULL)==ERROR_SUCCESS){
   DWORD type=0,n=32;
   LONG rc=RegQueryValueExW(key,L"SubscriptionSeedV1",NULL,&type,seed,&n);
   if(!rc)ok=type==REG_BINARY&&n==32;
   else if(rc==ERROR_FILE_NOT_FOUND&&!random_os(NULL,seed,32))
    ok=!RegSetValueExW(key,L"SubscriptionSeedV1",0,REG_BINARY,seed,32);
   RegCloseKey(key);
  }
  ReleaseMutex(mutex);
 }
 CloseHandle(mutex);return ok;
}
static int originID511(const unsigned char seed[32],const char *origin,char id[33]){
 unsigned char digest[32]={0};
 const mbedtls_md_info_t*md=mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
 int ok=md&&mbedtls_md_hmac(md,seed,32,(const unsigned char*)origin,strlen(origin),digest)==0;
 if(ok){
  static const char digits[]="0123456789abcdef";
  for(int j=0;j<16;j++){id[2*j]=digits[digest[j]>>4];id[2*j+1]=digits[digest[j]&15];}
  id[32]=0;
 }
 SecureZeroMemory(digest,sizeof digest);return ok;
}
static int makeRequest511(const Subscription511*s,const char *id,char *req,size_t cap){
 const char *path=strchr(s->url+8,'/');
 if(!path||(s->withID&&(!id||strlen(id)!=32||strspn(id,"0123456789abcdef")!=32)))return 0;
 int n=snprintf(req,cap,"GET %.*s HTTP/1.1\r\nHost: %s\r\nUser-Agent: DimoboxVPNClient/" SUBSCR_VERSION511 "\r\n"
   "%s%s%sAccept: */*\r\nAccept-Encoding: identity\r\nConnection: close\r\n\r\n",
   (int)strcspn(path,"#"),path,s->server.origin,s->withID?"X-HWID: ":"",s->withID?id:"",s->withID?"\r\n":"");
 return n>0&&(size_t)n<cap;
}
static int flag511(const char *v){return EQ(v,"true")||EQ(v,"1");}
static SubResult511 readReply511(Subscription511 *s,char *buf,size_t n){
 // The buffer has one spare byte. Header hints take precedence over a 200
 // placeholder profile, or a generic 404, but never override device limits.
 buf[n]=0;
 char *end=buf+n,*boundary=strstr(buf,"\r\n\r\n");
 if(!boundary||boundary-buf>HEADROOM511)return SUB_MALFORMED;
 char *data=boundary+4;
 if(boundary-buf<12||(!starts(buf,"HTTP/1.1 ")&&!starts(buf,"HTTP/1.0 "))||
    strspn(buf+9,"0123456789")!=3||(buf[12]!=' '&&buf[12]!='\r'))return SUB_MALFORMED;
 s->code=(buf[9]-'0')*100+(buf[10]-'0')*10+(buf[11]-'0');
 int len=-1,chunked=0,compressed=0,limit=0,missing=0;
 char *line=strstr(buf,"\r\n");
 while(line&&line<boundary){
  char *key=line+2;line=strstr(key,"\r\n");
  if(!line||line>boundary)return SUB_MALFORMED;
  *line=0;
  char *value=strchr(key,':');if(!value)return SUB_MALFORMED;
  *value++=0;value=strip(value);
  if(EQ(key,"x-hwid-not-supported"))missing|=flag511(value);
  else if(EQ(key,"x-hwid-max-devices-reached")||EQ(key,"x-hwid-limit"))limit|=flag511(value);
  else if(EQ(key,"x-hwid-active"))s->active|=flag511(value);
  else if(EQ(key,"Content-Type"))s->html|=starts(value,"text/html")||starts(value,"application/xhtml+xml");
  else if(EQ(key,"Content-Encoding"))compressed|=!EQ(value,"identity");
  else if(EQ(key,"Transfer-Encoding")){
   if(chunked||!EQ(value,"chunked"))return SUB_MALFORMED;
   chunked=1;
  }else if(EQ(key,"Content-Length")){
   if(len>=0||!*value||strspn(value,"0123456789")!=strlen(value))return SUB_MALFORMED;
   unsigned long z=strtoul(value,NULL,10);
   len=z>CAP?CAP+1:(int)z;
  }
 }
 if(limit)return SUB_LIMIT;
 if(missing)return SUB_NO_ID;
 if(s->code>=300&&s->code<400)return SUB_REDIRECT;
 if(s->code!=200)return SUB_HTTP;
 if(compressed)return SUB_COMPRESSED;
 if(memchr(data,0,end-data))return SUB_MALFORMED;
 if(chunked){
  if(len!=-1)return SUB_MALFORMED;
  char *src=data,*dest=data;
  for(;;){
   char *e=strstr(src,"\r\n"),*stop;
   if(!e||!isxdigit((unsigned char)*src))return SUB_MALFORMED;
   unsigned long z=strtoul(src,&stop,16);
   if(stop!=e&&*stop!=';')return SUB_MALFORMED;
   src=e+2;
   if(z>CAP-(size_t)(dest-data))return SUB_TOO_LARGE;
   if(end-src<(int)z+2||src[z]!='\r'||src[z+1]!='\n')return SUB_MALFORMED;
   if(!z){if(src+2!=end)return SUB_MALFORMED;break;}
   memmove(dest,src,z);dest+=z;src+=z+2;
  }
  *dest=0;
 }else{
  if(len>CAP||end-data>CAP)return SUB_TOO_LARGE;
  if(len!=-1&&len!=end-data)return SUB_MALFORMED;
 }
 memmove(buf,data,strlen(data)+1);
 return SUB_OK;
}
static SubResult511 fetch511(Subscription511 *s){
 char req[8900]={0},id[33]={0};
 unsigned char seed[32]={0};
 SubResult511 status=SUB_INVALID;
 TLS*t=NULL;char *buf=NULL;
 if(!subscriptionServer511(s->url,&s->server))goto done;
 if(s->withID&&(!loadSeed511(seed)||!originID511(seed,s->server.origin,id))){status=SUB_LOCAL_ID;goto done;}
 if(!makeRequest511(s,id,req,sizeof req))goto done;
 status=SUB_NETWORK;
 t=dial(s->server.host,s->server.port,s->server.host);
 if(!t||!tlswrite(t,req,(int)strlen(req)))goto done;
 const int maxReply=CAP+HEADROOM511+4;
 buf=calloc(1,maxReply+2);if(!buf){status=SUB_MEMORY;goto done;}
 int n=0,r;
 while(n<=maxReply&&(r=tlsread(t,buf+n,maxReply+1-n))>0)n+=r;
 if(n>maxReply){status=SUB_TOO_LARGE;goto done;}
 if(r<0&&r!=MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY)goto done;
 status=readReply511(s,buf,n);
 if(status==SUB_OK){s->body=buf;buf=NULL;}
done:
 if(buf){SecureZeroMemory(buf,CAP+HEADROOM511+6);free(buf);}
 drop(t);SecureZeroMemory(req,sizeof req);SecureZeroMemory(id,sizeof id);SecureZeroMemory(seed,sizeof seed);
 return status;
}
static int sourceWithID511;
static void forgetURL511(char*url){
 if(url){SecureZeroMemory(url,strlen(url));free(url);}
}
static void freeSubscription511(Subscription511*s){
 if(!s)return;
 forgetURL511(s->url);
 if(s->body){SecureZeroMemory(s->body,CAP+HEADROOM511+6);free(s->body);}
 free(s);
}
static const wchar_t* subscriptionProblem511(const Subscription511*s){
 switch(s->result){
  case SUB_LIMIT:return L"Сервер сообщил о лимите устройств. Проверьте зарегистрированные устройства у провайдера.";
  case SUB_NO_ID:return s->withID?L"Сервер не принял X-HWID. Уточните у провайдера, поддерживается ли Dimobox.":L"Сервер требует ID устройства. Разрешите X-HWID при импорте, если доверяете провайдеру.";
  case SUB_NETWORK:return L"Ошибка HTTPS. Проверьте адрес, дату, сертификат и доступ к сети.";
  case SUB_REDIRECT:return L"Сервер перенаправляет запрос. Нужна прямая HTTPS-ссылка на подписку. ID на другой адрес не передан.";
  case SUB_TOO_LARGE:return L"Размер подписки или ответа слишком велик. Максимальный размер списка — 1 МиБ.";
  case SUB_COMPRESSED:return L"Сервер прислал сжатый ответ. Нужна подписка без HTTP-сжатия.";
  case SUB_MALFORMED:return L"Некорректный или неполный ответ сервера. Прежний список сохранён.";
  case SUB_MEMORY:return L"Не хватает памяти для загрузки подписки.";
  case SUB_LOCAL_ID:return L"Не удалось получить постоянный ID Dimobox для этого сервера. Запрос не отправлен.";
  case SUB_HTTP:
   if(s->code==401||s->code==403)return L"Сервер отказал в доступе. Проверьте ссылку и срок действия подписки.";
   if(s->code==404)return L"Подписка не найдена. Проверьте ссылку у провайдера и уточните, нужен ли X-HWID.";
   if(s->code==410)return L"Ссылка на подписку больше не действует. Запросите актуальную у провайдера.";
   if(s->code==429)return L"Сервер ограничил частоту запросов. Повторите попытку позднее.";
   return L"Сервер не выдал подписку. Прежний список сохранён.";
  default:return L"Не удалось проверить адрес подписки. Нужна прямая HTTPS-ссылка.";
 }
}
// Only accept JSON carrying explicit profile links, never executable configuration.
static int jsonLinks513(char*text,Profile*dst,int*bad){
 if(strlen(text)>CAP||strstr(text,"\\u0000"))return 0;
 cJSON*root=cJSON_ParseWithOpts(text,NULL,1),*items=root;
 if(!root)return 0;
 const char*lists[]={"servers","profiles","links","data","proxies",NULL};
 for(int i=0;lists[i]&&cJSON_IsObject(root);i++){
  cJSON*x=cJSON_GetObjectItemCaseSensitive(root,lists[i]);
  if(cJSON_IsArray(x)){items=x;break;}
 }
 int count=0,array=cJSON_IsArray(items);
 for(cJSON*it=array?items->child:items;it;it=array?it->next:NULL){
  const char*keys[]={"uri","link","url","vless",NULL};
  cJSON*value=it;
  if(cJSON_IsObject(it))for(int j=0;keys[j];j++){
   cJSON*x=cJSON_GetObjectItemCaseSensitive(it,keys[j]);if(cJSON_IsString(x)){value=x;break;}
  }
  if(count==512||!cJSON_IsString(value)||!parse(value->valuestring,dst+count)){(*bad)++;continue;}
  if(cJSON_IsObject(it))jsonTitle513(it,dst+count);
  count++;
 }
 cJSON_Delete(root);return count;
}
static const wchar_t* formatIssue511(const char *text){
 if(!*text)return L"Список профилей пуст.";
 if(*text=='<')return L"Получена веб-страница вместо списка профилей. Нужна прямая ссылка для VPN-клиента.";
 if(starts(text,"[Interface]"))return NULL;

 if(starts(text,"proxies:")||starts(text,"proxy-groups:")||starts(text,"proxy-providers:")||
    strstr(text,"\nproxies:")||strstr(text,"\nproxy-groups:")||strstr(text,"\nproxy-providers:"))
  return L"Получена конфигурация Clash / YAML. Запросите у провайдера список ссылок VPN или Base64.";
 if(starts(text,"https://")&&!strpbrk(text,"\r\n"))return L"В ответе другая ссылка. Проверьте у провайдера прямой адрес подписки.";
 return NULL;
}
static int apply511(char*buf,const Subscription511 *sub){
 char *text=strip(buf);
 if(!strncmp(text,"\xef\xbb\xbf",3))text=strip(text+3);
 const wchar_t*issue=formatIssue511(text);
 int wg=starts(text,"[Interface]");
 if(!issue&&!wg&&*text!='{'&&*text!='['){
  if(unpack(text)){
   text=strip(text);
   issue=formatIssue511(text);
   wg=starts(text,"[Interface]");
  }else if(sub&&sub->html)issue=L"Сервер прислал веб-страницу. Нужна прямая ссылка на подписку.";
  else issue=L"Не удалось прочитать список. Нужны ссылки VPN, Base64 или файл WireGuard.";
 }
 if(issue){say(issue);return 0;}
 Profile *tmp=calloc(512,sizeof(Profile));if(!tmp){say(L"Недостаточно памяти.");return 0;}
 int json=!wg&&(*text=='{'||*text=='[');
 int bad=0,n=wg?wgparse(text,tmp):json?jsonLinks513(text,tmp,&bad):getprofilelines511(text,tmp,&bad);
 if(n){
  SendMessageW(profiles,LB_RESETCONTENT,0,0);count=n;memcpy(arr,tmp,sizeof arr);
  switch505(0);for(int i=0;i<n;i++){ms[i]=-3;wchar_t label[380],fallback[280];swprintf(label,380,L"%d.  %ls    /    %ls",i+1,display513(arr+i,fallback),labeltype(&arr[i]));SendMessageW(profiles,LB_ADDSTRING,0,(LPARAM)label);}
  SendMessageW(profiles,LB_SETCURSEL,0,0);
  wchar_t noteText[220];swprintf(noteText,220,L"Загружено профилей: %d. Пропущено: %d. %ls",n,bad,sub&&sub->withID?L"X-HWID отправлен.":L"Список хранится в памяти.");say(noteText);
 }else if(json)say(L"В JSON нет совместимых ссылок. Нужны записи с полем uri, link или url. Прежний список сохранён.");
 else if(wg)say(L"Не удалось прочитать профиль WireGuard. Проверьте файл .conf.");
 else if(sub&&sub->active&&!sub->withID)say(L"Нет совместимых профилей. На сервере включён учёт устройств. Проверьте настройку X-HWID.");
 else if(sub&&sub->html)say(L"Сервер вернул HTML без профилей. Нужна прямая ссылка для VPN-клиента.");
 else if(sub&&!sub->withID)say(L"Нет совместимых профилей. Проверьте формат и параметры ссылок. Если провайдер требует X-HWID, повторите импорт с ID.");
 else say(L"Нет совместимых профилей. Проверьте протокол и параметры ссылок. Прежний список сохранён.");
 SecureZeroMemory(tmp,sizeof arr);free(tmp);return n!=0;
}
static INT_PTR CALLBACK confirmSubscription511(HWND h,UINT msg,WPARAM wp,LPARAM lp){
 Subscription511 *s=(Subscription511*)GetWindowLongPtrW(h,DWLP_USER);
 if(msg==WM_INITDIALOG){
  s=(Subscription511*)lp;
  SetWindowLongPtrW(h,DWLP_USER,lp);
  SetDlgItemTextA(h,821,s->server.origin);
  CheckDlgButton(h,822,s->withID?BST_CHECKED:BST_UNCHECKED);
  if(s->requested)SetDlgItemTextW(h,823,L"Сервер запросил X-HWID. Для повтора разрешите отправку ID.");
  SetDlgItemTextW(h,IDOK,s->withID?L"Загрузить с ID":L"Загрузить");
  if(s->requested)EnableWindow(GetDlgItem(h,IDOK),FALSE);
  SetFocus(GetDlgItem(h,IDCANCEL));return FALSE;
 }
 if(msg==WM_CLOSE||(msg==WM_COMMAND&&LOWORD(wp)==IDCANCEL)){EndDialog(h,IDCANCEL);return TRUE;}
 if(msg!=WM_COMMAND||!s)return FALSE;
 int enabled=IsDlgButtonChecked(h,822)==BST_CHECKED;
 if(LOWORD(wp)==822){
  SetDlgItemTextW(h,IDOK,enabled?L"Загрузить с ID":L"Загрузить");
  EnableWindow(GetDlgItem(h,IDOK),!s->requested||enabled);return TRUE;
 }
 if(LOWORD(wp)==IDOK){
  if(s->requested&&!enabled)return TRUE;
  s->withID=enabled;EndDialog(h,IDOK);return TRUE;
 }
 return FALSE;
}
static unsigned __stdcall loadurl(void*p){
 Subscription511 *s=p;s->result=fetch511(s);
 if(!PostMessageW(win,WM_APP+1,0,(LPARAM)s))freeSubscription511(s);
 return 0;
}
static void beginSubscription511(Subscription511 *s){
 INT_PTR answer=DialogBoxParamW(GetModuleHandleW(NULL),MAKEINTRESOURCEW(820),win,confirmSubscription511,(LPARAM)s);
 if(answer!=IDOK||!idle()){
  if(answer==-1)say(L"Не удалось открыть окно подтверждения подписки.");
  freeSubscription511(s);return;
 }
 s->code=s->active=s->html=0;
 fetching=1;say(s->withID?L"Загрузка подписки по HTTPS с X-HWID…":L"Загрузка подписки по HTTPS…");
 HANDLE h=(HANDLE)_beginthreadex(NULL,0,loadurl,s,0,NULL);
 if(h)CloseHandle(h);else{freeSubscription511(s);fetching=0;say(L"Не удалось начать загрузку.");}
}
static void update(char*url){
 if(!idle())return;
 Subscription511 *s=calloc(1,sizeof *s);
 if(!s){say(L"Недостаточно памяти.");return;}
 if(!subscriptionServer511(url,&s->server)){free(s);say(L"Нужна корректная прямая HTTPS-ссылка на подписку.");return;}
 s->url=strdup(url);
 if(!s->url){free(s);say(L"Недостаточно памяти.");return;}
 s->withID=url==source&&sourceWithID511;
 beginSubscription511(s);
}
static void finishSubscription511(Subscription511 *s){
 fetching=0;
 log512(L"Ответ подписки. HTTP %d, результат %d",s->code,(int)s->result);
 if(s->result==SUB_OK){
  if(apply511(s->body,s)){log512(L"Импорт выполнен");
   forgetURL511(source);source=s->url;s->url=NULL;sourceWithID511=s->withID;
  }else log512(L"Импорт не выполнен");
 }else{
  wchar_t msg[512];
  if(s->code)swprintf(msg,512,L"HTTP %d. %ls",s->code,subscriptionProblem511(s));
  else lstrcpynW(msg,subscriptionProblem511(s),512);
  say(msg);
  if(s->result==SUB_NO_ID&&!s->withID&&!s->requested){
   s->requested=1;beginSubscription511(s);return;
  }
 }
 freeSubscription511(s);enable();
}
