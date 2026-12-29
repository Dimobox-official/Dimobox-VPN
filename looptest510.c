/* Run only in the isolated Windows 7 guest from the test CD.
   The test contacts no outside hosts. It checks all three local modes,
   the SOCKS5 greeting on loopback, and process cleanup on job close. */
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>
#include <stdio.h>
static int greeting(void){
 SOCKET s=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
 if(s==INVALID_SOCKET)return 0;
 struct sockaddr_in a={0};DWORD ms=2000;
 a.sin_family=AF_INET;a.sin_port=htons(10809);a.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
 setsockopt(s,SOL_SOCKET,SO_RCVTIMEO,(char*)&ms,sizeof ms);
 unsigned char b[2]={0};
 int ok=!connect(s,(struct sockaddr*)&a,sizeof a)&&send(s,"\5\1\0",3,0)==3&&recv(s,(char*)b,2,MSG_WAITALL)==2&&b[0]==5&&!b[1];
 closesocket(s);return ok;
}
static int check(int mode){
 HANDLE job=CreateJobObjectW(NULL,NULL);
 JOBOBJECT_EXTENDED_LIMIT_INFORMATION lim={0};
 lim.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
 if(!job||!SetInformationJobObject(job,JobObjectExtendedLimitInformation,&lim,sizeof lim))return 2;
 char cmd[80];sprintf(cmd,"Client.exe --tpws%d",mode);
 STARTUPINFOA si={sizeof si};PROCESS_INFORMATION pi={0};int ok=0;
 if(!CreateProcessA("D:\\CLIENT.EXE",cmd,NULL,NULL,FALSE,CREATE_NO_WINDOW|CREATE_SUSPENDED,NULL,"D:\\",&si,&pi)){
  printf("CreateProcess error %lu\n",GetLastError());CloseHandle(job);return 3;
 }
 if(!AssignProcessToJobObject(job,pi.hProcess)||ResumeThread(pi.hThread)==(DWORD)-1){
  printf("Job or thread error %lu\n",GetLastError());TerminateProcess(pi.hProcess,1);
 }else{
  for(int n=0;n<8&&WaitForSingleObject(pi.hProcess,500)==WAIT_TIMEOUT;n++){
   if(greeting()){ok=1;break;}
  }
 }
 CloseHandle(pi.hThread);CloseHandle(job);
 if(WaitForSingleObject(pi.hProcess,5000)!=WAIT_OBJECT_0)ok=0;
 DWORD code=0;GetExitCodeProcess(pi.hProcess,&code);CloseHandle(pi.hProcess);
 printf("tpws %d  SOCKS5 127.0.0.1:10809  %s  exit %lu\n",mode+1,ok?"OK":"FAIL",code);
 return ok?0:4;
}
int main(void){
 WSADATA wsa;OSVERSIONINFOA os={sizeof os};
 if(!GetVersionExA(&os)||os.dwMajorVersion!=6||os.dwMinorVersion!=1||GetDriveTypeA("D:\\")!=DRIVE_CDROM||WSAStartup(MAKEWORD(2,2),&wsa))return 1;
 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX|SEM_NOOPENFILEERRORBOX);
 if(greeting()){puts("SKIP: occupied port");return 5;}
 for(int i=0;i<3;i++){int e=check(i);if(e)return e;}
 WSACleanup();return 0;
}
