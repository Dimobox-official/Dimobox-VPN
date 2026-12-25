#include <psapi.h>
static char *pendingLink50;
static int acceptLink50(const char*link,size_t n){
 if(!link||n<5||n>8193||link[n-1]||strlen(link)!=n-1||pendingLink50)return 0;
 for(size_t i=0;i<n-1;i++)if((unsigned char)link[i]<32||link[i]=='"'||link[i]=='\\'||link[i]==127)return 0;
 char *buf=strdup(link);
 if(!buf)return 0;
 char *s=unwrap(buf);
 const char*formats[]={"https://","vless://","vmess://","trojan://","ss://","anytls://","tuic://","hy2://","hysteria2://",NULL};
 int ok=0;
 if(s&&!strpbrk(s,"\r\n\t\"\\"))for(int i=0;formats[i];i++)if(starts(s,formats[i])){ok=1;break;}
 if(!ok){free(buf);return 0;}
 memmove(buf,s,strlen(s)+1);pendingLink50=buf;
 if(PostMessageW(win,WM_APP+51,0,0))return 1;
 free(buf);pendingLink50=NULL;return 0;
}
static void openLink50(void){
 if(!pendingLink50)return;
 reveal();
 if(!idle())say(L"Завершите подключение или проверку и повторите импорт.");
 else if(starts(pendingLink50,"https://"))update(pendingLink50);
 else if(MessageBoxW(win,count?L"Заменить текущий список профилем из внешней ссылки?":L"Добавить профиль из внешней ссылки без подключения?",APP,MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)==IDYES&&idle()){
  char *buf=pendingLink50;pendingLink50=NULL;import(buf);return;
 }
 free(pendingLink50);pendingLink50=NULL;
}
static int sameClient50(HWND other){
 DWORD pid=0;GetWindowThreadProcessId(other,&pid);
 HANDLE p=OpenProcess(PROCESS_QUERY_INFORMATION|PROCESS_VM_READ,FALSE,pid);
 if(!p)return 0;
 wchar_t own[MAX_PATH],remote[MAX_PATH];
 DWORD n=GetModuleFileNameW(NULL,own,MAX_PATH),m=GetModuleFileNameExW(p,NULL,remote,MAX_PATH);
 CloseHandle(p);return n&&m==n&&n<MAX_PATH&&!lstrcmpiW(own,remote);
}
static int forward50(HWND other,char *link){
 if(!other||!sameClient50(other))return 0;
 size_t n=strlen(link)+1;if(n>8193)return 0;
 COPYDATASTRUCT data={0x504d4944,(DWORD)n,link};DWORD_PTR result=0;
 return SendMessageTimeoutW(other,WM_COPYDATA,0,(LPARAM)&data,SMTO_ABORTIFHUNG|SMTO_BLOCK,2500,&result)&&result;
}
