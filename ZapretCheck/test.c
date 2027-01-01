#define CHECK_TEST
#include "check.c"
#define EXPECT(c) do{if(!(c)){printf("Failed line %d\n",__LINE__);return 1;}}while(0)
int main(void){
 wchar_t path[MAX_PATH];
 EXPECT(GetCurrentDirectoryW(MAX_PATH,path)>0);
 wchar_t x86[MAX_PATH+16],x64[MAX_PATH+16],mixed[MAX_PATH+16];
 swprintf(x86,MAX_PATH+16,L"%ls\\test86",path);
 swprintf(x64,MAX_PATH+16,L"%ls\\test64",path);
 swprintf(mixed,MAX_PATH+16,L"%ls\\mixed",path);
 Environment e={OS_X86,6,1,7601,1,3};
 Report r;makeReport(x86,507,e,&r);
 EXPECT(r.checks==4&&!r.missing&&!r.mismatch&&!r.changed&&!r.unknown);
 EXPECT(wcsstr(r.text,L"5.0.7")&&wcsstr(r.text,L"WinDivert32.sys")&&!wcsstr(r.text,L"WinDivert64.sys"));
 EXPECT(!wcsstr(r.text,path)&&!wcsstr(r.text,L":\\")&&!wcsstr(r.text,L"@"));
 EXPECT(wcsstr(r.summary,L"сбрасываться"));
 e.native=OS_X64;e.mode=1;makeReport(x64,0,e,&r);
 EXPECT(r.checks==4&&!r.missing&&!r.mismatch&&!r.changed&&!r.unknown&&wcsstr(r.text,L"Клиент 5.1.1, x86"));
 EXPECT(wcsstr(r.text,L"WinDivert64.sys")&&!wcsstr(r.text,L"WinDivert32.sys"));
 EXPECT(wcsstr(r.text,L"tpws 2"));
 makeReport(x86,507,e,&r);EXPECT(r.mismatch==3&&r.missing==1);
 e.native=OS_X86;makeReport(mixed,0,e,&r);
 EXPECT(r.mismatch==1&&r.missing==2&&r.changed==1&&r.checks==1);
 e.bfe=2;makeReport(x86,507,e,&r);EXPECT(wcsstr(r.summary,L"BFE"));
 e.major=5;e.minor=1;makeReport(x86,507,e,&r);EXPECT(wcsstr(r.summary,L"Windows 7")&&r.checks==0);
 e.major=10;e.minor=0;e.native=OS_ARM;makeReport(x86,507,e,&r);EXPECT(r.checks==0&&wcsstr(r.text,L"ARM"));
 e.native=OS_X86;makeReport(NULL,0,e,&r);EXPECT(wcsstr(r.summary,L"Папка Dimobox"));
 EXPECT(!localDirectory(L"\\\\server\\share")&&!localDirectory(L"C:\\foo\\..\\bar"));
 HWND dlg=CreateDialogW(GetModuleHandleW(NULL),MAKEINTRESOURCEW(100),NULL,procedure);
 EXPECT(dlg&&GetDlgItem(dlg,102)&&GetDlgItem(dlg,105));
 int index=addFolder(dlg,x86,507);EXPECT(index>=0);
 SendDlgItemMessageW(dlg,101,CB_SETCURSEL,index,0);refresh(dlg);
 wchar_t buf[4096];GetDlgItemTextW(dlg,102,buf,4096);EXPECT(!wcscmp(buf,report.text)&&!wcsstr(buf,path));
 EXPECT(environment().native==OS_X64||environment().native==OS_X86);DestroyWindow(dlg);
 puts("OK: 5.0.7 x86, 5.1.1 x64, mixed/wrong/missing/modified files, pre-7, BFE, UI, private paths excluded");
 return 0;
}
