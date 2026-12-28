#define WinMain DisabledMain
#include "client.c"
#undef WinMain
static int ready507(int p){
 for(int i=0;i<60;i++){if(tcpLocal(p,80))return 1;Sleep(100);}
 return 0;
}
int main(void){
 int bad,ok=0;
 char sample[512]="incy://import/vless://11111111-2222-4333-8444-555555555555@192.0.2.1:443?security=tls&type=tcp&sni=example.invalid";
 if(!initnet()||getprofiles(sample,arr,&bad)!=1)return 2;
 if(tcpLocal(20808,80)||tcpLocal(20810,80)||tcpLocal(20811,80))return 3;
 if(boxstart(arr,20808,0)&&start507(arr,20810,0,&sideWarp)&&start507(arr,20811,0,&sideTail)){
  ok=ready507(20808)&&ready507(20810)&&ready507(20811);
  close507(&sideWarp);Sleep(300);
  ok=ok&&!tcpLocal(20810,100)&&tcpLocal(20808,100)&&tcpLocal(20811,100);
 }
 close507(&sideWarp);close507(&sideTail);boxstop();
 Sleep(300);
 return !(ok&&!tcpLocal(20808,80)&&!tcpLocal(20811,80));
}
