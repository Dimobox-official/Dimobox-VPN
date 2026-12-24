#include "net.h"
#include "profile.h"
#include "relay.h"
int main(void){
 if(!initnet())return 2;
 SOCKET s=socket(AF_INET,SOCK_STREAM,6);
 struct sockaddr_in a={0};a.sin_family=AF_INET;a.sin_addr.s_addr=htonl(INADDR_LOOPBACK);a.sin_port=htons(18348);
 if(bind(s,(void*)&a,sizeof a)||listen(s,20))return 3;
 for(;;){SOCKET c=accept(s,NULL,NULL);if(c==INVALID_SOCKET)return 4;
 DWORD ms=8000;setsockopt(c,SOL_SOCKET,SO_RCVTIMEO,(char*)&ms,sizeof ms);unsigned char b[7];
 if(exact(c,b,7)&&!memcmp(b,"hello44",7))put(c,(unsigned char*)"reply44",7);closesocket(c);}
}
