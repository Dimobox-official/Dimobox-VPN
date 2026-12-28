#define WinMain LinkMain
#include "Link.c"
#undef WinMain
#define CHECK(expr) if(!(expr)){printf("FAILED line %d\n",__LINE__);return 1;}
int main(void){
 WSADATA w;CHECK(!WSAStartup(MAKEWORD(2,2),&w));
 InitializeCriticalSection(&guard);testing=1;month=period();
 window=CreateWindowW(L"STATIC",L"",0,0,0,1,1,NULL,NULL,GetModuleHandleW(NULL),NULL);
 SOCKET proxy=socket(AF_INET,SOCK_STREAM,0);
 CHECK(endpoint(proxy,0,1)&&!listen(proxy,4));
 struct sockaddr_in addr;int n=sizeof addr;
 CHECK(!getsockname(proxy,(struct sockaddr*)&addr,&n));
 CHECK(start(ntohs(addr.sin_port))&&up!=local);
 SOCKET client=socket(AF_INET,SOCK_STREAM,0);
 CHECK(endpoint(client,local,0));acceptOne();timeout(client,4000);
 CHECK(hello(client));
 char request[]="\5\1\0\3\11test.test\0\120",resp[]="\5\0\0\1\0\0\0\0\0\0",buf[200];
 CHECK(exact(client,request,sizeof(request)-1,1));
 SOCKET server=accept(proxy,NULL,NULL);timeout(server,4000);
 CHECK(exact(server,buf,3,0)&&!memcmp(buf,"\5\1\0",3));
 CHECK(exact(server,"\5\0",2,1));
 CHECK(exact(server,buf,sizeof(request)-1,0)&&!memcmp(buf,request,sizeof(request)-1));
 CHECK(exact(server,resp,10,1)&&exact(client,buf,10,0)&&!memcmp(buf,resp,10));
 CHECK(exact(client,"hello",5,1)&&exact(server,buf,5,0)&&!memcmp(buf,"hello",5));
 CHECK(exact(server,"world",5,1)&&exact(client,buf,5,0)&&!memcmp(buf,"world",5));
 CHECK(used==10);
 EnterCriticalSection(&guard);limit=13;LeaveCriticalSection(&guard);
 CHECK(exact(server,"abcdefgh",8,1)&&exact(client,buf,3,0)&&!memcmp(buf,"abc",3));
 CHECK(recv(client,buf,1,0)<=0&&used==13);
 stop();closesocket(client);closesocket(server);closesocket(proxy);
 wchar_t folder[MAX_PATH],f[MAX_PATH];
 CHECK(GetTempPathW(MAX_PATH,folder)&&GetTempFileNameW(folder,L"DLK",0,f));
 lstrcpyW(file,f);wsprintfW(temp,L"%s.new",file);testing=0;limit=45*GB;
 CHECK(save(12345678901ULL));
 FILE *in=_wfopen(file,L"rb");CHECK(in);
 int len=fread(buf,1,199,in);buf[len]=0;fclose(in);DeleteFileW(file);
 char expected[128];sprintf(expected,"%d|12345678901|45000000000|True",month);
 CHECK(!strcmp(buf,expected));
 puts("PASS SOCKS5 handshake, remote DNS, upload, download, cap, 64-bit counter on disk");
 return 0;
}
