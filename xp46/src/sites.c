#include "net.h"
static const char*hosts[]={"discord.com","gateway.discord.gg","cdn.discordapp.com","updates.discord.com","www.youtube.com","youtu.be","i.ytimg.com","redirector.googlevideo.com","www.google.com","www.gstatic.com","www.cloudflare.com","cdnjs.cloudflare.com"};
static volatile LONG seq=-1;
static int offline;
static unsigned __stdcall task(void*x){
 int i;
 while((i=InterlockedIncrement(&seq))<12){
  const char*h=hosts[i];DWORD t0=GetTickCount();int code=0;
  TLS*t=offline?NULL:dial(h,443,h);
  if(t){
   char data[320]={0};int n=snprintf(data,sizeof data,"HEAD / HTTP/1.1\r\nHost: %s\r\nConnection: close\r\n\r\n",h);
   if(tlswrite(t,data,n)){int got=0;while(got<12){int r=tlsread(t,data+got,12-got);if(r<1)break;got+=r;}
    if(got==12&&memcmp(data,"HTTP/1.",7)==0){data[12]=0;code=atoi(data+9);}}
   drop(t);
  }
  printf("%-31s %s  %03d   %lu ms\n",h,offline?"TEST":code?"HTTP":"FAIL",code,GetTickCount()-t0);
 }
 return 0;
}
int main(int argc,char**argv){
 offline=argc==2&&EQ(argv[1],"--test");
 if(!initnet())return 2;
 if(!offline&&MessageBoxW(NULL,L"Проверить текущий маршрут к 12 сайтам Discord, YouTube, Google и Cloudflare по HTTPS?\n\nИспользуется прямое соединение через сеть Windows. Прокси клиента не выбирается.",L"Dimobox • HTTPS",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES)return 0;
 HANDLE threads[4];int k=0;
 for(int i=0;i<4;i++){HANDLE h=(HANDLE)_beginthreadex(NULL,0,task,NULL,0,NULL);if(h)threads[k++]=h;}
 if(!k)return 3;WaitForMultipleObjects(k,threads,TRUE,INFINITE);for(int i=0;i<k;i++)CloseHandle(threads[i]);
 if(!offline){puts("\nHTTP = server replied. FAIL = no verified HTTP response.\nPress Enter to close.");getchar();}
 return 0;
}
