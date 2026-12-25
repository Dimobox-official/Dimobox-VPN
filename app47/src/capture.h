#include <shlobj.h>
typedef struct {
 BITMAPINFO bi;
 HDC dc;
 HBITMAP image;
 HGDIOBJ old;
 void *pixels;
} Surface50;
static Surface50 video50;
static HANDLE movie50;
static HWND badge50;
static DWORD frames50,epoch50;
static int keys50[2],held50[2];
static wchar_t dir50[MAX_PATH],path50[MAX_PATH];
static int folder50(void){
 if(!dir50[0]){
  wchar_t doc[MAX_PATH];
  if(FAILED(SHGetFolderPathW(NULL,CSIDL_PERSONAL|CSIDL_FLAG_CREATE,NULL,0,doc))||wcslen(doc)>MAX_PATH-65)return 0;
  swprintf(dir50,MAX_PATH,L"%ls\\Dimobox Capture",doc);
 }
 return CreateDirectoryW(dir50,NULL)||GetLastError()==ERROR_ALREADY_EXISTS;
}
static HANDLE new50(wchar_t *name,int video){
 SYSTEMTIME t;GetLocalTime(&t);
 if(!folder50())return NULL;
 ULARGE_INTEGER avail;
 if(!GetDiskFreeSpaceExW(dir50,&avail,NULL,NULL)||avail.QuadPart<67108864)return NULL;
 for(int i=0;i<100;i++){
  swprintf(name,MAX_PATH,L"%ls\\%04u-%02u-%02u_%02u-%02u-%02u_%02d.%ls",dir50,t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,i,video?L"avi":L"bmp");
  HANDLE h=CreateFileW(name,GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
  if(h!=INVALID_HANDLE_VALUE)return h;
  if(GetLastError()!=ERROR_FILE_EXISTS)break;
 }
 return NULL;
}
static void release50(Surface50*s){
 if(s->old)SelectObject(s->dc,s->old);
 if(s->image)DeleteObject(s->image);
 if(s->dc)DeleteDC(s->dc);
 ZeroMemory(s,sizeof *s);
}
static int surface50(Surface50*s,int w,int h){
 if(w<1||h<1||w>16384||h>16384)return 0;
 BITMAPINFOHEADER *b=&s->bi.bmiHeader;
 b->biSize=40;b->biWidth=w;b->biHeight=h;b->biPlanes=1;b->biBitCount=24;b->biSizeImage=((3*w+3)&~3)*h;
 s->dc=CreateCompatibleDC(NULL);
 if(s->dc)s->image=CreateDIBSection(s->dc,&s->bi,DIB_RGB_COLORS,&s->pixels,NULL,0);
 if(!s->image||!(s->old=SelectObject(s->dc,s->image))){release50(s);return 0;}
 SetStretchBltMode(s->dc,COLORONCOLOR);return 1;
}
static int grab50(Surface50*s){
 HDC screen=GetDC(NULL);if(!screen)return 0;
 int ok=StretchBlt(s->dc,0,0,s->bi.bmiHeader.biWidth,s->bi.bmiHeader.biHeight,screen,0,0,GetSystemMetrics(0),GetSystemMetrics(1),SRCCOPY|CAPTUREBLT);
 GdiFlush();ReleaseDC(NULL,screen);return ok;
}
static int put50(HANDLE h,const void*p,DWORD n){
 DWORD done;return WriteFile(h,p,n,&done,NULL)&&done==n;
}
static int bmp50(HANDLE h,Surface50*s){
 DWORD n=s->bi.bmiHeader.biSizeImage;
 BITMAPFILEHEADER f={0x4d42,54+n,0,0,54};
 return put50(h,&f,14)&&put50(h,&s->bi,40)&&put50(h,s->pixels,n);
}
static void snap50(void){
 Surface50 s={0};wchar_t file[MAX_PATH];int ok=0;
 if(surface50(&s,GetSystemMetrics(0),GetSystemMetrics(1))&&grab50(&s)){
  HANDLE h=new50(file,0);
  if(h){ok=bmp50(h,&s)&&FlushFileBuffers(h);CloseHandle(h);if(!ok)DeleteFileW(file);}
 }
 release50(&s);say(ok?L"Снимок сохранён в «Документы» → Dimobox Capture.":L"Ошибка снимка. Проверьте папку «Документы» и место на диске.");
 MessageBeep(ok?MB_OK:MB_ICONERROR);
}
// Single uncompressed DIB stream. The index offsets are relative to 'movi'.
#define TAG50(a,b,c,d) ((DWORD)(a)|((DWORD)(b)<<8)|((DWORD)(c)<<16)|((DWORD)(d)<<24))
static int header50(DWORD duration){
 BITMAPINFOHEADER *b=&video50.bi.bmiHeader;
 DWORD size=b->biSizeImage,w=b->biWidth,h=b->biHeight,n=frames50;
 DWORD us=n?(DWORD)((ULONGLONG)duration*1000/n):125000;
 if(us<1000)us=1000;
 DWORD head[56]={0};
 memcpy(head,"RIFF",4);head[1]=216+n*(size+24)+8;
 memcpy(head+2,"AVI LIST",8);head[4]=192;memcpy(head+5,"hdrlavih",8);
 head[7]=56;head[8]=us;head[9]=size*8;head[11]=16;head[12]=n;
 head[14]=1;head[15]=size;head[16]=w;head[17]=h;
 memcpy(head+22,"LIST",4);head[23]=116;memcpy(head+24,"strlstrh",8);head[26]=56;
 memcpy(head+27,"vidsDIB ",8);head[32]=us;head[33]=1000000;head[35]=n;
 head[36]=size;head[37]=0xffffffff;head[40]=w|(h<<16);
 memcpy(head+41,"strf",4);head[42]=40;memcpy(head+43,b,40);
 memcpy(head+53,"LIST",4);head[54]=4+n*(size+8);memcpy(head+55,"movi",4);
 return SetFilePointer(movie50,0,NULL,FILE_BEGIN)==0&&put50(movie50,head,sizeof head);
}
static int frame50(void){
 DWORD pair[]={TAG50('0','0','d','b'),video50.bi.bmiHeader.biSizeImage};
 if(!put50(movie50,pair,8)||!put50(movie50,video50.pixels,pair[1]))return 0;
 frames50++;return 1;
}
static int finish50(DWORD elapsed){
 DWORD size=video50.bi.bmiHeader.biSizeImage;
 DWORD index[]={TAG50('i','d','x','1'),frames50*16};
 DWORD entry[]={TAG50('0','0','d','b'),16,4,size};
 DWORD end=224+frames50*(size+8);
 int ok=frames50&&SetFilePointer(movie50,end,NULL,FILE_BEGIN)==end&&put50(movie50,index,8);
 for(DWORD i=0;ok&&i<frames50;i++,entry[2]+=size+8)ok=put50(movie50,entry,16);
 ok=ok&&SetEndOfFile(movie50)&&header50(max(elapsed,125))&&FlushFileBuffers(movie50);
 CloseHandle(movie50);movie50=NULL;
 if(!frames50)DeleteFileW(path50);
 return ok;
}
static void stop50(int error){
 KillTimer(win,50);
 if(movie50&&!finish50(GetTickCount()-epoch50))error=1;
 if(badge50)DestroyWindow(badge50);
 badge50=NULL;release50(&video50);
 say(error?L"Запись прервана. Проверьте место на диске и последний AVI.":L"Видео сохранено в «Документы» → Dimobox Capture.");
 if(error)MessageBeep(MB_ICONERROR);
}
static int segment50(void){
 frames50=0;epoch50=GetTickCount();movie50=new50(path50,1);
 return movie50&&header50(0);
}
static void tick50(void){
 if(!movie50)return;
 DWORD n=video50.bi.bmiHeader.biSizeImage;
 if((frames50+1)*(n+24)>536870912||frames50>=28800){
  if(!finish50(GetTickCount()-epoch50)||!segment50()){stop50(1);return;}
 }
 if(!(frames50%8)){
  ULARGE_INTEGER avail;
  if(!GetDiskFreeSpaceExW(dir50,&avail,NULL,NULL)||avail.QuadPart<50331648){stop50(1);return;}
  wchar_t t[96];DWORD sec=(GetTickCount()-epoch50)/1000;
  swprintf(t,96,L"REC   %02lu:%02lu    Стоп   Ctrl+Alt+F9",sec/60,sec%60);
  SetWindowTextW(badge50,t);
 }
 if(!grab50(&video50)||!frame50())stop50(1);
}
static void toggle50(void){
 if(movie50){stop50(0);return;}
 int w=GetSystemMetrics(0),h=GetSystemMetrics(1),scale=max(640,max(w,h));
 if(!surface50(&video50,w*640/scale,h*640/scale)){stop50(1);return;}
 badge50=CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW,L"STATIC",L"REC   Ctrl+Alt+F9",WS_POPUP|WS_BORDER|SS_CENTER|SS_CENTERIMAGE,8,8,238,28,NULL,NULL,GetModuleHandleW(NULL),NULL);
 if(!badge50||!segment50()||!SetTimer(win,50,125,NULL)){stop50(1);return;}
 SendMessageW(badge50,WM_SETFONT,(WPARAM)font,TRUE);
 ShowWindow(badge50,SW_SHOWNOACTIVATE);UpdateWindow(badge50);
 say(L"Запись экрана без звука. Остановить — Ctrl+Alt+F9 или меню «Экран».");tick50();
}
static void options50(HMENU m){
 AppendMenuW(m,MF_STRING,114,movie50?(keys50[0]?L"Остановить запись\tCtrl+Alt+F9":L"Остановить запись"):keys50[0]?L"Записать экран без звука\tCtrl+Alt+F9":L"Записать экран без звука (клавиши заняты)");
 AppendMenuW(m,MF_STRING,115,keys50[1]?L"Снимок экрана\tCtrl+Alt+F10":L"Снимок экрана (клавиши заняты)");
 AppendMenuW(m,MF_STRING,116,L"Открыть папку снимков и записей");
}
static void capture50(int id){
 if(id==114)toggle50();
 if(id==115)snap50();
 if(id==116&&(!folder50()||(INT_PTR)ShellExecuteW(win,L"open",dir50,NULL,NULL,SW_SHOWNORMAL)<=32))say(L"Не удалось открыть папку записей.");
}
