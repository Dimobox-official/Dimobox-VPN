static const wchar_t*run46=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const wchar_t*pref46=L"Software\\Dimobox\\ZapretXP";
static DWORD prefRead46(void){
 HKEY key;DWORD value=0,type=0,n=sizeof value;
 if(RegOpenKeyExW(HKEY_CURRENT_USER,pref46,0,KEY_QUERY_VALUE,&key)==0){
  if(RegQueryValueExW(key,L"Mode",NULL,&type,(BYTE*)&value,&n)||type!=REG_DWORD||value>2)value=0;
  RegCloseKey(key);
 }
 return value;
}
static int auto46(int set){
 wchar_t cmd[MAX_PATH+60],file[MAX_PATH],value[MAX_PATH+60]={0};
 DWORD n=sizeof value,type=0,len=GetModuleFileNameW(NULL,file,MAX_PATH);
 if(!len||len>=MAX_PATH)return 0;
 swprintf(cmd,MAX_PATH+60,L"\"%ls\" --zap-start",file);
 HKEY k;
 if(set<0){
  if(RegOpenKeyExW(HKEY_CURRENT_USER,run46,0,KEY_QUERY_VALUE,&k))return 0;
  int ok=!RegQueryValueExW(k,L"DimoboxZapretXP46",NULL,&type,(BYTE*)value,&n)&&type==REG_SZ&&n<sizeof value&&!lstrcmpiW(cmd,value);
  RegCloseKey(k);return ok;
 }
 if(RegCreateKeyExW(HKEY_CURRENT_USER,run46,0,NULL,0,KEY_SET_VALUE,NULL,&k,NULL))return 0;
 LONG rc=set?RegSetValueExW(k,L"DimoboxZapretXP46",0,REG_SZ,(BYTE*)cmd,(wcslen(cmd)+1)*sizeof(wchar_t)):RegDeleteValueW(k,L"DimoboxZapretXP46");
 RegCloseKey(k);return !rc;
}

