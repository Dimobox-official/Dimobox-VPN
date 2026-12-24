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
 if(put(t->s,(unsigned char*)"\5\1\0",3)&&exact(t->s,b,2)&&b[0]==5&&!b[1]&&put(t->s,req,sizeof req)&&exact(t->s,b,4)&&!b[1]&&exact(t->s,b,b[3]==4?18:6)){
 ok=put(t->s,(unsigned char*)"hello44",7)&&exact(t->s,b,7)&&!memcmp(b,"reply44",7);}
 drop(t);}
 if(external(&p))boxstop();else halt();
 }
 printf("%d %ls %s\n",p.port,labeltype(&p),ok?"OK":"FAIL");fflush(stdout);bad+=!ok;
 }
 return bad;
}


