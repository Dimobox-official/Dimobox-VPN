// Full IPv4 route owner. Only routes added by this instance are removed.
typedef struct {DWORD index,server;} FullPlan;
static HANDLE guardProcess,guardPipe;
static DWORD vpnHost;
static MIB_IPFORWARDROW owned46[3];
static int ownedCount;
static DWORD release46(void){
 DWORD result=0;
 while(ownedCount){
  DWORD rc=DeleteIpForwardEntry(&owned46[--ownedCount]);
  if(rc&&rc!=ERROR_NOT_FOUND&&rc!=ERROR_FILE_NOT_FOUND)result=rc;
 }
 return result;
}
static DWORD add46(DWORD net,DWORD mask,DWORD gateway,DWORD index,DWORD type,DWORD cost){
 MIB_IPFORWARDROW row={0};
 row.dwForwardDest=net;row.dwForwardMask=mask;row.dwForwardNextHop=gateway;
 row.dwForwardIfIndex=index;row.dwForwardType=type;row.dwForwardProto=3;
 row.dwForwardMetric1=cost;row.dwForwardMetric2=row.dwForwardMetric3=row.dwForwardMetric4=row.dwForwardMetric5=0xffffffff;
 DWORD rc=CreateIpForwardEntry(&row);
 if(!rc)owned46[ownedCount++]=row;
 return rc;
}
static DWORD apply46(FullPlan p){
 MIB_IPFORWARDROW before,after;DWORD rc;
 if(!p.index||!p.server||p.server==INADDR_NONE)return ERROR_INVALID_PARAMETER;
 rc=GetBestRoute(p.server,0,&before);
 if(rc||before.dwForwardIfIndex==p.index)return rc?rc:ERROR_BAD_NETPATH;
 ULONG size=0;GetIpForwardTable(NULL,&size,FALSE);
 if(!size||size>16777216)return ERROR_INVALID_DATA;
 MIB_IPFORWARDTABLE*t=malloc(size);if(!t)return ERROR_OUTOFMEMORY;
 rc=GetIpForwardTable(t,&size,FALSE);
 if(!rc)for(DWORD i=0;i<t->dwNumEntries;i++)if(t->table[i].dwForwardMask==htonl(0x80000000u)){rc=ERROR_ALREADY_EXISTS;break;}
 free(t);if(rc)return rc;
 if(before.dwForwardMask!=0xffffffffu&&before.dwForwardType==4){
  rc=add46(p.server,0xffffffffu,before.dwForwardNextHop,before.dwForwardIfIndex,4,before.dwForwardMetric1);
  if(rc)return rc;
 }
 for(int i=0;i<2;i++){
  rc=add46(htonl(i?0x80000000u:0),htonl(0x80000000u),inet_addr("10.245.0.1"),p.index,4,1);
  if(rc)return rc;
 }
 rc=GetBestRoute(p.server,0,&after);
 if(rc||after.dwForwardIfIndex!=before.dwForwardIfIndex||after.dwForwardNextHop!=before.dwForwardNextHop)return ERROR_BAD_NETPATH;
 return 0;
}
static DWORD guardMain(void){
 HANDLE rd=GetStdHandle(STD_INPUT_HANDLE),wr=GetStdHandle(STD_OUTPUT_HANDLE);
 FullPlan p;DWORD n;char end;
 if(GetFileType(rd)!=FILE_TYPE_PIPE||GetFileType(wr)!=FILE_TYPE_PIPE||
 !ReadFile(rd,&p,sizeof p,&n,NULL)||n!=sizeof p)return 1;
 DWORD status=apply46(p);
 if(WriteFile(wr,&status,sizeof status,&n,NULL)&&n==sizeof status&&!status)ReadFile(rd,&end,1,&n,NULL);
 return release46();
}
static DWORD guardStop(void){
 DWORD rc=0;
 if(guardPipe){CloseHandle(guardPipe);guardPipe=NULL;}
 if(guardProcess){
  if(WaitForSingleObject(guardProcess,6000)!=WAIT_OBJECT_0||!GetExitCodeProcess(guardProcess,&rc))rc=ERROR_TIMEOUT;
  CloseHandle(guardProcess);guardProcess=NULL;
 }
 return rc;
}
static DWORD guardStart(DWORD index){
 if(guardProcess)return ERROR_BUSY;
 wchar_t file[MAX_PATH],cmd[]=L"DimoboxVPNClient.exe --route-owner";
 SECURITY_ATTRIBUTES sa={sizeof sa,NULL,TRUE};STARTUPINFOW si={0};PROCESS_INFORMATION pi={0};
 HANDLE rd=NULL,wr=NULL,reply=NULL;DWORD len=GetModuleFileNameW(NULL,file,MAX_PATH),rc=ERROR_GEN_FAILURE,n;
 FullPlan p={index,vpnHost};
 if(!len||len>=MAX_PATH||!CreatePipe(&rd,&guardPipe,&sa,0)||!SetHandleInformation(guardPipe,HANDLE_FLAG_INHERIT,0)||
 !CreatePipe(&reply,&wr,&sa,0)||!SetHandleInformation(reply,HANDLE_FLAG_INHERIT,0))goto done;
 si.cb=sizeof si;si.dwFlags=STARTF_USESTDHANDLES;si.hStdInput=rd;si.hStdOutput=si.hStdError=wr;
 if(!CreateProcessW(file,cmd,NULL,NULL,TRUE,CREATE_NO_WINDOW,NULL,NULL,&si,&pi))goto done;
 guardProcess=pi.hProcess;CloseHandle(pi.hThread);CloseHandle(wr);wr=NULL;
 if(!WriteFile(guardPipe,&p,sizeof p,&n,NULL)||n!=sizeof p)goto done;
 for(int k=0;k<200;k++){
  if(!PeekNamedPipe(reply,NULL,0,NULL,&n,NULL))break;
  if(n>=sizeof rc){if(!ReadFile(reply,&rc,sizeof rc,&n,NULL)||n!=sizeof rc)rc=ERROR_GEN_FAILURE;break;}
  if(WaitForSingleObject(guardProcess,25)==WAIT_OBJECT_0)break;
 }
done:
 if(rd)CloseHandle(rd);if(wr)CloseHandle(wr);if(reply)CloseHandle(reply);
 if(rc)guardStop();return rc;
}
