#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>
#include <iphlpapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
static MIB_IPFORWARDROW rows[4];
static int existing,failure,nrows,afterfail;
static DWORD table(MIB_IPFORWARDTABLE*t,ULONG*n,BOOL order){
 if(!t){*n=sizeof *t;return ERROR_INSUFFICIENT_BUFFER;}
 t->dwNumEntries=existing;
 t->table[0].dwForwardMask=htonl(0x80000000u);return 0;
}
static DWORD best(DWORD dest,DWORD src,MIB_IPFORWARDROW*out){
 *out=(MIB_IPFORWARDROW){0};out->dwForwardType=4;out->dwForwardIfIndex=(afterfail&&nrows==3)?8:1;
 out->dwForwardMetric1=7;out->dwForwardNextHop=inet_addr("192.168.11.1");return 0;
}
static DWORD add(MIB_IPFORWARDROW*row){
 if(nrows+1==failure)return ERROR_ACCESS_DENIED;
 rows[nrows++]=*row;return 0;
}
static DWORD del(MIB_IPFORWARDROW*row){
 if(!nrows||memcmp(&rows[nrows-1],row,sizeof *row))return ERROR_INVALID_DATA;
 nrows--;return 0;
}
#define GetIpForwardTable table
#define GetBestRoute best
#define CreateIpForwardEntry add
#define DeleteIpForwardEntry del
#include "full46.h"
int main(void){
 FullPlan p={8,inet_addr("203.0.113.17")};
 if(apply46(p)||nrows!=3||rows[0].dwForwardDest!=p.server||rows[0].dwForwardMask!=0xffffffff||rows[0].dwForwardIfIndex!=1||rows[0].dwForwardNextHop!=inet_addr("192.168.11.1")||rows[1].dwForwardIfIndex!=8||rows[1].dwForwardDest||rows[2].dwForwardDest!=htonl(0x80000000u)||release46()||nrows)return 1;
 puts("server /32 then both /1 then reverse cleanup OK");
 existing=1;if(apply46(p)!=ERROR_ALREADY_EXISTS||nrows)return 2;existing=0;
 puts("existing /1 conflict OK");
 for(failure=1;failure<=3;failure++)if(apply46(p)!=ERROR_ACCESS_DENIED||release46()||nrows)return 3;
 puts("rollback at all three failure points OK");
 failure=0;afterfail=1;if(apply46(p)!=ERROR_BAD_NETPATH||release46()||nrows)return 4;
 puts("recursive gateway rejected OK");return 0;
}
