#include "net.h"
#include "profile.h"
#include "relay.h"
#include "engine.h"
int main(void){
 if(!initnet())return 2;
 char input[8193];int bad=0;
 while(fgets(input,sizeof input,stdin)){
 input[strcspn(input,"\r\n")]=0;Profile p;
 if(!parse(input,&p)){puts("parse error");bad++;continue;}
 int ok=0;TLS*t=NULL;
 int run=external(&p)?boxstart(&p,(p.port+100),0):launch(&p,(p.port+100));
 if(run){
 for(int i=0;i<30&&!t;i++){t=openlink("127.0.0.1",(p.port+100),NULL);if(!t)Sleep(100);}
 if(t){
 unsigned char b[80],req[]={5,1,0,1,127,0,0,1,0x47,0xac};
 DWORD time=6500;setsockopt(t->s,SOL_SOCKET,SO_RCVTIMEO,(char*)&time,sizeof time);

 const char*q="CONNECT 127.0.0.1:18348 HTTP/1.1\r\nHost: 127.0.0.1:18348\r\n\r\n";
 char reply[2048]={0};int k=0;
 if(put(t->s,(const unsigned char*)q,strlen(q))){
 while(k<sizeof(reply)-1&&exact(t->s,(unsigned char*)reply+k,1)){k++;if(strstr(reply,"\r\n\r\n"))break;}
 }
 if(!strncmp(reply,"HTTP/1.1 200",12)){
 ok=put(t->s,(unsigned char*)"hello44",7)&&exact(t->s,b,7)&&!memcmp(b,"reply44",7);}
 drop(t);}
 if(external(&p))boxstop();else halt();
 }
 printf("%d %ls %s\n",p.port,labeltype(&p),ok?"OK":"FAIL");fflush(stdout);bad+=!ok;
 }
 return bad;
}



