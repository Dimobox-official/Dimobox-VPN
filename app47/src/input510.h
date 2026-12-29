// Included after import(). Hand ownership over only after the modal edit closes.
static const wchar_t *encodeInput510(HWND edit,char **result){
 int n=GetWindowTextLengthW(edit);
 const wchar_t *empty=L"Введите ссылку или хотя бы один профиль.";
 const wchar_t *large=L"Текст больше 1 МиБ в UTF-8. Сократите его и повторите импорт.";
 const wchar_t *invalid=L"Не удалось прочитать текст. Проверьте символы и повторите ввод.";
 const wchar_t *memory=L"Недостаточно памяти для импорта.";
 if(n<=0)return empty;
 if(n>CAP)return large;
 size_t size=((size_t)n+1)*sizeof(wchar_t);
 wchar_t *text=calloc(1,size);
 if(!text)return memory;
 const wchar_t *error=NULL;
 int content=0;
 if(GetWindowTextW(edit,text,n+1)!=n){error=invalid;goto done;}
 // Older Windows releases do not support WC_ERR_INVALID_CHARS for UTF-8.
 for(int i=0;i<n;i++){
  unsigned ch=text[i];
  if(ch>=0xd800&&ch<=0xdbff){
   if(++i>=n||text[i]<0xdc00||text[i]>0xdfff){error=invalid;goto done;}
  }else if(ch>=0xdc00&&ch<=0xdfff){error=invalid;goto done;}
  if(ch>32&&ch!=0xfeff&&ch!=0xa0)content=1;
 }
 if(!content){error=empty;goto done;}
 int bytes=WideCharToMultiByte(CP_UTF8,0,text,n,NULL,0,NULL,NULL);
 if(bytes<=0){error=invalid;goto done;}
 if(bytes>CAP){error=large;goto done;}
 char *buf=calloc(1,(size_t)bytes+8);
 if(!buf){error=memory;goto done;}
 if(WideCharToMultiByte(CP_UTF8,0,text,n,buf,bytes,NULL,NULL)!=bytes){
  SecureZeroMemory(buf,(size_t)bytes+8);free(buf);error=invalid;
 }else *result=buf;
done:
 SecureZeroMemory(text,size);free(text);
 return error;
}

static INT_PTR CALLBACK inputDialog510(HWND dlg,UINT msg,WPARAM wp,LPARAM lp){
 if(msg==WM_INITDIALOG){
  SetWindowLongPtrW(dlg,DWLP_USER,(LONG_PTR)lp);
  // An extra character makes oversized pastes fail instead of importing a prefix.
  SendDlgItemMessageW(dlg,811,EM_SETLIMITTEXT,CAP+1,0);
  if(count>0)SetDlgItemTextW(dlg,812,L"При успешном импорте новый список заменит текущий.");
  return TRUE;
 }
 if(msg==WM_CLOSE||(msg==WM_COMMAND&&LOWORD(wp)==IDCANCEL)){
  EndDialog(dlg,IDCANCEL);return TRUE;
 }
 if(msg==WM_COMMAND&&LOWORD(wp)==IDOK){
  if(!idle()){
   MessageBoxW(dlg,L"Сначала завершите текущее подключение или проверку.",APP,MB_OK|MB_ICONINFORMATION);
   return TRUE;
  }
  HWND edit=GetDlgItem(dlg,811);
  char **result=(char **)GetWindowLongPtrW(dlg,DWLP_USER);
  if(!result){EndDialog(dlg,-1);return TRUE;}
  const wchar_t *error=encodeInput510(edit,result);
  if(error){
   MessageBoxW(dlg,error,APP,MB_OK|MB_ICONWARNING);
   SetFocus(edit);return TRUE;
  }
  EndDialog(dlg,IDOK);return TRUE;
 }
 return FALSE;
}

static void manualInput510(void){
 if(!idle()){say(L"Завершите подключение или проверку перед импортом.");return;}
 char *buf=NULL;
 INT_PTR rc=DialogBoxParamW(GetModuleHandleW(NULL),MAKEINTRESOURCEW(810),win,inputDialog510,(LPARAM)&buf);
 if(rc==IDOK&&buf&&idle()){import(buf);return;}
 if(buf){
  SecureZeroMemory(buf,strlen(buf));free(buf);
  say(L"Состояние клиента изменилось. Повторите импорт.");
 }else if(rc==-1)say(L"Не удалось открыть окно ввода профилей.");
}
