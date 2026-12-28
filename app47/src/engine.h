#include "warp.h"
#include "route45.h"
#include "tapcfg.h"
static HANDLE box,job,peerRead;
static void peerReset(void);
static int tsOnline;
static DWORD tsSince,boxPid;
static int tsRunning(void){
 wchar_t name[64];swprintf(name,64,L"Local\\DimoboxTS-%lu",boxPid);
 HANDLE h=OpenEventW(SYNCHRONIZE,FALSE,name);if(!h)return 0;
 int ok=WaitForSingleObject(h,0)==WAIT_OBJECT_0;CloseHandle(h);return ok;
}
static void boxstop(void){if(peerRead){CloseHandle(peerRead);peerRead=NULL;peerReset();}tsOnline=0;tapOff();
 if(job){if(legacy50())TerminateJobObject(job,0);CloseHandle(job);job=NULL;}
 if(box){if(WaitForSingleObject(box,500)==WAIT_TIMEOUT)TerminateProcess(box,1);WaitForSingleObject(box,1000);CloseHandle(box);box=NULL;}
}
static int external(Profile*p){return !(legacy50()&&p->proto<=SS&&!p->grpc&&!p->vision&&!p->reality);}
static int jsonstr(char*d,const char*s){
 while(*s){if((unsigned char)*s<32)return 0;if(*s=='"'||*s=='\\')*d++='\\';*d++=*s++;}*d=0;return 1;
}
#include "extra_config.h"
static int config(Profile*p,int port,char*out,size_t cap){
 if(p->proto==SS){
  char pass[1026];if(!jsonstr(pass,p->password)||p->method<1||p->method>3)return 0;
  int len=snprintf(out,cap,"{\"log\":{\"disabled\":true},\"inbounds\":[{\"type\":\"mixed\",\"listen\":\"127.0.0.1\",\"listen_port\":%d}],\"outbounds\":[{\"type\":\"shadowsocks\",\"server\":\"%s\",\"server_port\":%d,\"method\":\"%s\",\"password\":\"%s\"}]}",port,p->host,p->port,p->method==1?"aes-128-gcm":p->method==2?"aes-256-gcm":"chacha20-ietf-poly1305",pass);
  SecureZeroMemory(pass,sizeof pass);return len>0&&(size_t)len<cap?len:0;
 } if(p->proto>=VM)return extraConfig(p,port,out,cap);
 if(p->proto==WG)return wgconfig(p,port,out,cap);
 char pw[1025],ob[1025],svc[513],extra[1300]={0},path[2050],trans[2450]={0},real[350]={0};
 if(!jsonstr(pw,p->password)||!jsonstr(ob,p->obfs)||!jsonstr(svc,p->service))return 0;
 if(p->salamander)snprintf(extra,sizeof extra,",\"obfs\":{\"type\":\"salamander\",\"password\":\"%s\"}",ob);
 if(p->vision)strcpy(extra,",\"flow\":\"xtls-rprx-vision\"");
 if(p->grpc)snprintf(trans,sizeof trans,",\"transport\":{\"type\":\"grpc\",\"service_name\":\"%s\"}",svc);
 if(p->ws){if(!jsonstr(path,p->path))return 0;snprintf(trans,sizeof trans,",\"transport\":{\"type\":\"ws\",\"path\":\"%s\",\"headers\":{\"Host\":\"%s\"}}",path,*p->wsHost?p->wsHost:p->sni);}
 if(p->reality)snprintf(real,sizeof real,",\"utls\":{\"enabled\":true,\"fingerprint\":\"%s\"},\"reality\":{\"enabled\":true,\"public_key\":\"%s\",\"short_id\":\"%s\"}",p->fp,p->pbk,p->sid);
 int n=snprintf(out,cap,"{\"log\":{\"disabled\":true},\"inbounds\":[{\"type\":\"mixed\",\"listen\":\"127.0.0.1\",\"listen_port\":%d}],\"outbounds\":[{\"type\":\"%s\",\"server\":\"%s\",\"server_port\":%d,\"%s\":\"%s\"%s%s,\"tls\":{\"enabled\":true,\"server_name\":\"%s\"%s%s}}]}",
 port,p->proto==HY?"hysteria2":p->proto==TR?"trojan":"vless",p->host,p->port,p->proto==VL?"uuid":"password",p->proto==VL?p->uuid:pw,extra,trans,p->sni,p->reality?"":",\"certificate_path\":\"cacert.pem\"",real);
 SecureZeroMemory(pw,sizeof pw);SecureZeroMemory(ob,sizeof ob);SecureZeroMemory(extra,sizeof extra);
 return n>0&&(size_t)n<cap?n:0;
}
typedef struct{HANDLE process,group;} Side507;
static Side507 sideWarp,sideTail;
static void close507(Side507*s){
 if(s->group){TerminateJobObject(s->group,0);CloseHandle(s->group);s->group=NULL;}
 if(s->process){if(WaitForSingleObject(s->process,500)==WAIT_TIMEOUT)TerminateProcess(s->process,1);CloseHandle(s->process);s->process=NULL;}
}
static int start507(Profile*p,int port,int check,Side507*side){
 HANDLE child=NULL,group=NULL;
 char data[8192]={0};int n=config(p,port,data,sizeof data);if(check>=2)n=withTap(data,n,sizeof data);check&=1;DWORD wr=0,rc=1;
 wchar_t dir[MAX_PATH+24],file[MAX_PATH+24],cmd[80];
 SECURITY_ATTRIBUTES sa={sizeof sa,NULL,TRUE};HANDLE peerWrite=NULL,rd=NULL,writeEnd=NULL,nul=INVALID_HANDLE_VALUE;
 STARTUPINFOW si={0};PROCESS_INFORMATION pi={0};JOBOBJECT_EXTENDED_LIMIT_INFORMATION lim={0};
 int ok=0;
 DWORD len=GetModuleFileNameW(NULL,dir,MAX_PATH);
 if(!n||!len||len>=MAX_PATH||(side?side->process:box))goto done;
 *wcsrchr(dir,L'\\')=0;swprintf(file,MAX_PATH+24,L"%ls\\%ls",dir,L"box.exe");
 wcscpy(cmd,check?L"box.exe check -c stdin":L"box.exe run -c stdin");
 if(!CreatePipe(&rd,&writeEnd,&sa,16384)||!SetHandleInformation(writeEnd,HANDLE_FLAG_INHERIT,0))goto done;
 nul=CreateFileW(L"NUL",GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,NULL);
 if(nul==INVALID_HANDLE_VALUE)goto done;
 si.cb=sizeof si;si.dwFlags=STARTF_USESTDHANDLES;si.hStdInput=rd;si.hStdOutput=si.hStdError=nul;
 if(!side&&!check&&p->proto==TS){
  if(!CreatePipe(&peerRead,&peerWrite,&sa,65536)||!SetHandleInformation(peerRead,HANDLE_FLAG_INHERIT,0))goto done;
  si.hStdOutput=peerWrite;
 }
 group=CreateJobObjectW(NULL,NULL);lim.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
 if(!group||(!legacy50()&&!SetInformationJobObject(group,JobObjectExtendedLimitInformation,&lim,sizeof lim)))goto done;
 if(peerWrite&&!SetEnvironmentVariableW(L"DIMOBOX_TS_PEERS",L"1"))goto done;
 BOOL launched=CreateProcessW(file,cmd,NULL,NULL,TRUE,CREATE_NO_WINDOW|CREATE_SUSPENDED,NULL,dir,&si,&pi);
 if(peerWrite)SetEnvironmentVariableW(L"DIMOBOX_TS_PEERS",NULL);
 if(!launched)goto done;
 child=pi.hProcess;
 if(!AssignProcessToJobObject(group,child)||ResumeThread(pi.hThread)==(DWORD)-1)goto done;
 if(!WriteFile(writeEnd,data,n,&wr,NULL)||wr!=(DWORD)n)goto done;
 CloseHandle(writeEnd);writeEnd=NULL;
 if(check){ok=WaitForSingleObject(child,15000)==WAIT_OBJECT_0&&GetExitCodeProcess(child,&rc)&&!rc;}
 else ok=WaitForSingleObject(child,500)==WAIT_TIMEOUT;
done:
 SecureZeroMemory(data,sizeof data);if(rd)CloseHandle(rd);if(writeEnd)CloseHandle(writeEnd);
 if(peerWrite)CloseHandle(peerWrite);if(nul!=INVALID_HANDLE_VALUE)CloseHandle(nul);if(pi.hThread)CloseHandle(pi.hThread);
 if(side){
  if(!ok){Side507 failed={child,group};close507(&failed);}
  else{side->process=child;side->group=group;}
 }else{
  box=child;job=group;boxPid=pi.dwProcessId;
  if(!ok||check)boxstop();
 }
 return ok;
}
static int boxstart(Profile*p,int port,int check){
 if(box)return 0;
 return start507(p,port,check,NULL);

}






