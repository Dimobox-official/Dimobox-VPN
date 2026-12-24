#include "net.h"
#include "profile.h"
#include "relay.h"
#include "engine.h"
int main(int argc,char**argv){
 if(argc==2&&!strcmp(argv[1],"--route-owner"))return guardMain();
 tapMode=2;vpnHost=inet_addr("127.0.0.1");
 if(!initnet())return 2;
 Profile p;char s[]="ss://aes-128-gcm:pass44@127.0.0.1:18827";
 if(!parse(s,&p)||!subnet45("198.18.2.1/32",&tapRoute.dwForwardDest,&tapRoute.dwForwardMask)||!boxstart(&p,18347,2)){puts("TAP startup FAIL");return 2;}
 DWORD rc=ERROR_RETRY;
 for(int k=0;k<60&&rc==ERROR_RETRY;k++){Sleep(1000);rc=routeInstall();}
 printf("TAP CreateIpForwardEntry result %lu\n",rc);fflush(stdout);
 if(rc){boxstop();return 3;}
 int success=1;for(int z=0;z<2;z++){
 TLS*t=openlink(z?"198.18.2.1":"64.0.2.1",18348,NULL);unsigned char b[7];
 int ok=t&&put(t->s,(unsigned char*)"hello44",7)&&exact(t->s,b,7)&&!memcmp(b,"reply44",7);
 if(t)drop(t);
 success&=ok;printf("%s ",z?"128/1":"0/1");puts(ok?"XP TAP -> gVisor -> Shadowsocks -> echo OK":"TAP roundtrip FAILED");
 }
 tapOff();MIB_IPFORWARDROW row;
 int removed=1;for(int i=0;i<2;i++)if(!GetBestRoute(inet_addr(i?"198.18.2.1":"64.0.2.1"),0,&row)&&row.dwForwardMask==htonl(0x80000000u))removed=0;
 printf("Route cleanup %s\n",removed?"OK":"FAILED");
 boxstop();return !(success&&removed);
}

