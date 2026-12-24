#include <iphlpapi.h>
#include "full46.h"
static int tsRoute,tapMode,tapPending,tapAdded;
static DWORD tapStart;
static MIB_IPFORWARDROW tapRoute;
static char tapText[32]="";
static int subnet45(const char*line,DWORD*dest,DWORD*mask){
 unsigned a,b,c,d,p;char extra;
 if(strspn(line,"0123456789./")!=strlen(line)||strlen(line)>18||
 sscanf(line,"%3u.%3u.%3u.%3u/%2u%c",&a,&b,&c,&d,&p,&extra)!=5||
 a==0||a>=224||a==127||b>255||c>255||d>255||p<8||p>32)return 0;
 DWORD ip=(a<<24)|(b<<16)|(c<<8)|d,m=0xffffffffu<<(32-p);
 if((ip&m)!=ip||ip==(0x0af50002u&m)||ip==(0xa9fe0000u&m))return 0;
 *dest=htonl(ip);*mask=htonl(m);return 1;
}
static void tapOff(void){
 tsRoute=0;tapPending=0;
 if(guardStop())MessageBoxW(NULL,L"Ошибка удаления маршрутов. Проверьте route print.",L"Dimobox",MB_ICONWARNING);
 if(tapAdded){
  DWORD rc=DeleteIpForwardEntry(&tapRoute);
  if(rc&&rc!=ERROR_NOT_FOUND&&rc!=ERROR_FILE_NOT_FOUND){
   MessageBoxW(NULL,L"Не удалось убрать маршрут Dimobox. Проверьте таблицу маршрутов Windows.",L"Dimobox",MB_ICONWARNING);
  }
  tapAdded=0;
 }
}
static DWORD routeInstall(void){
 ULONG len=0;GetAdaptersInfo(NULL,&len);
 if(!len||len>1048576)return ERROR_RETRY;
 IP_ADAPTER_INFO*list=malloc(len);if(!list)return ERROR_OUTOFMEMORY;
 DWORD index=0;
 if(!GetAdaptersInfo(list,&len))for(IP_ADAPTER_INFO*a=list;a;a=a->Next){
  if(strcmp(a->IpAddressList.IpAddress.String,"10.245.0.2"))continue;
  if(strcmp(a->IpAddressList.IpMask.String,"255.255.255.252"))continue;
  char path[300],name[64]={0};HKEY key;DWORD size=sizeof name,type;
  snprintf(path,sizeof path,"SYSTEM\\CurrentControlSet\\Control\\Network\\{4D36E972-E325-11CE-BFC1-08002BE10318}\\%s\\Connection",a->AdapterName);
  if(!RegOpenKeyExA(HKEY_LOCAL_MACHINE,path,0,KEY_QUERY_VALUE,&key)){
   if(!RegQueryValueExA(key,"Name",NULL,&type,(BYTE*)name,&size)&&type==REG_SZ&&size<sizeof name&&EQ(name,"Dimobox"))index=a->Index;
   RegCloseKey(key);
  }
 }
 free(list);if(!index)return ERROR_RETRY;
 if(tapMode==2&&!tsRoute)return guardStart(index);
 tapRoute.dwForwardIfIndex=index;tapRoute.dwForwardNextHop=inet_addr("10.245.0.1");
 tapRoute.dwForwardType=4;tapRoute.dwForwardProto=3;
 tapRoute.dwForwardMetric1=1;tapRoute.dwForwardMetric2=tapRoute.dwForwardMetric3=tapRoute.dwForwardMetric4=tapRoute.dwForwardMetric5=0xffffffff;
 DWORD rc=CreateIpForwardEntry(&tapRoute);if(!rc)tapAdded=1;return rc;
}



