#include "net.h"
#include "profile.h"
#include "relay.h"
#define ZAP_LOOP_TEST
#include "zap46.h"
static unsigned __stdcall runz(void*ignored){return zServe(0);}
int main(void){
 if(!initnet()||!target46("cdn.discordapp.com")||target46("notyoutube.com")||target46("youtube.com.invalid"))return 2;
 HANDLE th=(HANDLE)_beginthreadex(NULL,0,runz,NULL,0,NULL);if(!th)return 3;
 Sleep(900);int all=1;
 for(int i=0;i<3;i++){
 zMode=i;int before=zRecords;int ok=zProbe("test.invalid",0,0)&&zProbe("test.invalid",0,1)&&zRecords==before+2;all&=ok;
 printf("Zapret XP mode %d SOCKS5 + TLS verified + record split %s\n",i+1,ok?"OK":"FAIL");fflush(stdout);}
 return !all;
}

