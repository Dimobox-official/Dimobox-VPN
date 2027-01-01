/* Offline tests with synthetic payloads and an isolated in-memory registry. */
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>
#include <stdio.h>
#include <string.h>
static BYTE saved511[32];
static int stores511,broken511;
static LONG WINAPI testOpen511(HKEY key,LPCWSTR name,DWORD spare,LPWSTR cls,DWORD opt,REGSAM access,LPSECURITY_ATTRIBUTES sa,PHKEY dest,LPDWORD action){
 if(key!=HKEY_CURRENT_USER||wcscmp(name,L"Software\\Dimobox\\VPNClient"))return ERROR_ACCESS_DENIED;
 *dest=(HKEY)(ULONG_PTR)123;return 0;
}
static LONG WINAPI testRead511(HKEY key,LPCWSTR name,LPDWORD spare,LPDWORD type,LPBYTE data,LPDWORD n){
 if(wcscmp(name,L"SubscriptionSeedV1")||*n!=32)return ERROR_INVALID_PARAMETER;
 if(!stores511)return ERROR_FILE_NOT_FOUND;
 *type=broken511?REG_SZ:REG_BINARY;
 memcpy(data,saved511,32);return 0;
}
static LONG WINAPI testSave511(HKEY key,LPCWSTR name,DWORD spare,DWORD type,const BYTE *data,DWORD n){
 if(wcscmp(name,L"SubscriptionSeedV1")||type!=REG_BINARY||n!=32)return ERROR_INVALID_PARAMETER;
 stores511++;memcpy(saved511,data,32);return 0;
}
static LONG WINAPI testClose511(HKEY key){return 0;}
#define RegCreateKeyExW testOpen511
#define RegQueryValueExW testRead511
#define RegSetValueExW testSave511
#define RegCloseKey testClose511
#define WinMain DisabledMain
#include "client.c"
#undef WinMain
static int assertions;
#define CHECK(x) do {assertions++;if(!(x)){printf("Failed at line %d\n",__LINE__);return 1;}}while(0)
static int response511(char *raw,int result,const char *body){
 Subscription511 s={0};
 char *buf=strdup(raw);
 int rc=readReply511(&s,buf,strlen(buf));
 int ok=rc==result&&(!body||!strcmp(buf,body));
 free(buf);return ok;
}
static Subscription511 *synthetic511(const char *url,const char *raw,int send){
 Subscription511 *s=calloc(1,sizeof *s);
 char*buf=calloc(1,CAP+HEADROOM511+6);
 strcpy(buf,raw);s->url=strdup(url);s->withID=send;
 s->result=readReply511(s,buf,strlen(buf));
 if(s->result==SUB_OK)s->body=buf;else free(buf);
 return s;
}
int main(void){
 mbedtls_threading_set_alt(mi,mf,ml,mu);
 CHECK(psa_crypto_init()==PSA_SUCCESS);
 Subscription511 s={0};
 char request[8900],a[33],b[33],c[33];unsigned char key[32],again[32];
 s.url="https://Demo.Example.invalid:443/secret?token=sample#fragment";
 CHECK(subscriptionServer511(s.url,&s.server));
 CHECK(!strcmp(s.server.origin,"demo.example.invalid")&&s.server.port==443);
 CHECK(makeRequest511(&s,NULL,request,sizeof request));
 CHECK(!strstr(request,"X-HWID")&&!strstr(request,"fragment")&&!stores511);
 CHECK(strstr(request,"GET /secret?token=sample HTTP/1.1\r\nHost: demo.example.invalid\r\n"));
 CHECK(!subscriptionServer511("https://a.example:bad/list",&s.server));
 CHECK(!subscriptionServer511("http://demo.example.invalid/list",&s.server));
 CHECK(!subscriptionServer511("https://user:pass@example.invalid/list",&s.server));
 CHECK(!subscriptionServer511("https://demo.example.invalid/\r\nHeader: x",&s.server));
 CHECK(!subscriptionServer511("https://demo.example.invalid?url=//other/",&s.server));
 CHECK(subscriptionServer511(s.url,&s.server));
 CHECK(loadSeed511(key)&&loadSeed511(again)&&!memcmp(key,again,32)&&stores511==1);
 broken511=1;CHECK(!loadSeed511(again)&&stores511==1);broken511=0;
 CHECK(originID511(key,s.server.origin,a));
 CHECK(strlen(a)==32&&strspn(a,"0123456789abcdef")==32);
 s.withID=1;CHECK(!makeRequest511(&s,NULL,request,sizeof request));
 CHECK(makeRequest511(&s,a,request,sizeof request)&&strstr(request,"X-HWID: ")&&strstr(request,a));
 CHECK(!makeRequest511(&s,a,request,18));
 CHECK(subscriptionServer511("https://demo.example.invalid/new/path",&s.server)&&originID511(key,s.server.origin,b)&&!strcmp(a,b));
 CHECK(subscriptionServer511("https://demo.example.invalid:8443/path",&s.server)&&originID511(key,s.server.origin,c)&&strcmp(a,c));
 CHECK(subscriptionServer511("https://other.invalid/path",&s.server)&&originID511(key,s.server.origin,c)&&strcmp(a,c));
 CHECK(response511("HTTP/1.1 404 Not Found\r\nX-HWID-NOT-SUPPORTED: True\r\n\r\n",SUB_NO_ID,NULL));
 CHECK(response511("HTTP/1.1 200 OK\r\nx-hwid-not-supported:\ttrue  \r\n\r\nexample",SUB_NO_ID,NULL));
 CHECK(response511("HTTP/1.1 200 OK\r\nX-Hwid-Limit: true\r\n\r\nexample",SUB_LIMIT,NULL));
 CHECK(response511("HTTP/1.1 403 Forbidden\r\nX-Hwid-Not-Supported: true\r\nX-HWID-Max-Devices-Reached: true\r\n\r\n",SUB_LIMIT,NULL));
 CHECK(response511("HTTP/1.1 404 Not Found\r\nx-hwid-limit: false\r\n\r\n",SUB_HTTP,NULL));
 CHECK(response511("HTTP/1.1 301 Moved\r\nLocation: https://other.invalid/\r\n\r\n",SUB_REDIRECT,NULL));
 CHECK(response511("HTTP/1.1 200 OK\r\nContent-Encoding: gzip\r\n\r\n",SUB_COMPRESSED,NULL));
 CHECK(response511("HTTP/1.1 200 OK\r\nContent-Length: 3\r\n\r\nab",SUB_MALFORMED,NULL));
 CHECK(response511("HTTP/1.1 200 OK\r\nContent-Length: 1048577\r\n\r\n",SUB_TOO_LARGE,NULL));
 CHECK(response511("HTTP/1.1 200 OK\r\nTransfer-Encoding: Chunked\r\n\r\n3\r\nabc\r\n1\r\nd\r\n0\r\n\r\n",SUB_OK,"abcd"));
 CHECK(response511("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n1g\r\na\r\n0\r\n\r\n",SUB_MALFORMED,NULL));
 CHECK(response511("HTTP/1.0 200 OK\r\n\r\n",SUB_OK,""));
 CHECK(response511("HTTP/1.1 200 OK\r\nx-hwid-active: true\r\nX-Hwid-Limit: false\r\nContent-Length:4\r\n\r\ntext",SUB_OK,"text"));
 char *short64=strdup("YQ");CHECK(unpack(short64)&&!strcmp(short64,"a"));free(short64);
 char invalid[]="=???";CHECK(!unpack(invalid)&&!strcmp(invalid,"=???"));
 win=CreateWindowW(L"STATIC",L"",0,0,0,0,0,NULL,NULL,GetModuleHandleW(NULL),NULL);
 size510(940,606);fonts510();
 portbox=control(L"EDIT",L"10808",11,0,0,0,0,ES_NUMBER);
 profiles=control(L"LISTBOX",L"",0,0,0,0,0,LBS_NOTIFY);
 s.withID=0;
 HWND d=CreateDialogParamW(GetModuleHandleW(NULL),MAKEINTRESOURCEW(820),win,confirmSubscription511,(LPARAM)&s);
 CHECK(d&&GetDlgItem(d,821)&&GetDlgItem(d,822)&&GetDlgItem(d,823));
 char domain[264]={0};GetDlgItemTextA(d,821,domain,sizeof domain);
 CHECK(!strcmp(domain,"other.invalid")&&IsDlgButtonChecked(d,822)==BST_UNCHECKED);
 DestroyWindow(d);s.requested=1;
 d=CreateDialogParamW(GetModuleHandleW(NULL),MAKEINTRESOURCEW(820),win,confirmSubscription511,(LPARAM)&s);
 CHECK(d&&!IsWindowEnabled(GetDlgItem(d,IDOK)));
 SendDlgItemMessageW(d,822,BM_CLICK,0,0);
 CHECK(IsWindowEnabled(GetDlgItem(d,IDOK)));
 DestroyWindow(d);
 const char *profile="trojan://demo@example.invalid:443?security=tls&type=ws&path=%2Fdemo";
 unsigned char raw[512]={0};size_t n=0;
 CHECK(!mbedtls_base64_encode(raw,sizeof raw,&n,(const unsigned char*)profile,strlen(profile)));
 while(n&&raw[n-1]=='=')raw[--n]=0;
 char resp[900];snprintf(resp,sizeof resp,"HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\n\r\n\xef\xbb\xbf#profile-title: Example\r\n#support-url: https://help.invalid/\r\n%s",raw);
 finishSubscription511(synthetic511(s.url,resp,1));
 CHECK(count==1&&arr[0].proto==TR&&sourceWithID511&&source&&!strcmp(source,s.url)&&!activeUI);
 char *original=source;
 finishSubscription511(synthetic511("https://other.invalid/test","HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n\r\n<!DOCTYPE html>",0));
 CHECK(count==1&&source==original&&sourceWithID511&&wcsstr(note,L"веб-страница"));
 finishSubscription511(synthetic511("https://other.invalid/test","HTTP/1.1 200 OK\r\nx-hwid-limit: true\r\n\r\n",0));
 CHECK(count==1&&source==original&&wcsstr(note,L"лимите устройств"));
 finishSubscription511(synthetic511(s.url,"HTTP/1.1 404 Error\r\nx-hwid-not-supported: true\r\n\r\n",1));
 CHECK(count==1&&source==original&&wcsstr(note,L"не принял X-HWID"));
 finishSubscription511(synthetic511(s.url,"HTTP/1.1 200 OK\r\n\r\n{\"outbounds\":[]}",0));
 CHECK(count==1&&source==original&&wcsstr(note,L"JSON"));
 finishSubscription511(synthetic511(s.url,"HTTP/1.1 200 OK\r\n\r\nproxies:\n",0));
 CHECK(count==1&&source==original&&wcsstr(note,L"YAML"));
 import(strdup(profile));CHECK(count==1&&!source&&!sourceWithID511);
 const char*vl="vless://11111111-2222-4333-8444-555555555555@192.0.2.1:443?security=tls&sni=example.invalid";
 char payload[4096];wchar_t label[400],fallback[280];
 snprintf(payload,sizeof payload,"%s#%%D0%%9C%%D0%%B8%%D1%%80%%20A%%26B\n%s#%s",vl,vl,"Paris");
 import(strdup(payload));CHECK(count==2&&!wcscmp(arr[0].title,L"Мир A&B")&&!wcscmp(arr[1].title,L"Paris"));
 CHECK(!strcmp(arr[0].host,"192.0.2.1")&&!strcmp(arr[0].sni,"example.invalid"));
 SendMessageW(profiles,LB_GETTEXT,0,(LPARAM)label);CHECK(wcsstr(label,L"Мир A&B"));
 snprintf(payload,sizeof payload,"{\"servers\":[{\"remarks\":\"\\ud83c\\uddeb\\ud83c\\uddf7 Париж\",\"uri\":\"%s#old\"},{\"name\":\"Берлин\",\"link\":\"%s\"}]}",vl,vl);
 CHECK(!mbedtls_base64_encode(raw,sizeof raw,&n,(const unsigned char*)payload,strlen(payload)));
 import(strdup(payload));CHECK(count==2&&!wcscmp(arr[0].title,L"🇫🇷 Париж")&&!wcscmp(arr[1].title,L"Берлин"));
 import(strdup((char*)raw));CHECK(count==2&&!wcscmp(arr[0].title,L"🇫🇷 Париж"));
 snprintf(payload,sizeof payload,"%s&remarks=Test%%20City",vl);
 import(strdup(payload));CHECK(count==1&&!wcscmp(arr[0].title,L"Test City"));
 snprintf(payload,sizeof payload,"%s#%%FF",vl);import(strdup(payload));
 CHECK(count==1&&!*arr[0].title&&!wcscmp(display513(arr,fallback),L"192.0.2.1:443"));
 import(strdup("{\"uri\":\"bad\"}"));CHECK(count==1&&wcsstr(note,L"JSON"));
 printf("OK: %d offline subscription assertions. No network or user registry access.\n",assertions);
 return 0;
}
