#include "net.h"
#include "profile.h"
#include "relay.h"
int main(void){
 if(!initnet())return 2;
 for(int k=0;k<15;k++){TLS*t=openlink("127.0.0.1",10809,NULL);if(t){
 unsigned char b[2];int ok=put(t->s,(unsigned char*)"\5\1\0",3)&&exact(t->s,b,2)&&b[0]==5&&!b[1];drop(t);
 if(ok){puts("Zapret --zap-start SOCKS5 handshake OK");return 0;}
 }Sleep(500);}
 puts("Zapret --zap-start FAIL");return 1;
}
