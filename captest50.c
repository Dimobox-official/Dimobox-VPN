#include <windows.h>
#include <stdio.h>
#include <vfw.h>
static HWND win;static HFONT font;
static void say(const wchar_t*t){}
#include "capture.h"
int main(void){
 if(!surface50(&video50,317,180))return 1;
 movie50=CreateFileW(L"sample50.avi",GENERIC_WRITE,0,NULL,CREATE_ALWAYS,0,NULL);
 if(movie50==INVALID_HANDLE_VALUE||!header50(0))return 2;
 for(int i=0;i<16;i++){
  memset(video50.pixels,i*12,video50.bi.bmiHeader.biSizeImage);
  if(!frame50())return 3;
 }
 if(!finish50(2000))return 4;
 HANDLE f=CreateFileW(L"sample50.bmp",GENERIC_WRITE,0,NULL,CREATE_ALWAYS,0,NULL);
 if(f==INVALID_HANDLE_VALUE||!bmp50(f,&video50))return 5;
 CloseHandle(f);release50(&video50);
 HBITMAP image=LoadImageW(NULL,L"sample50.bmp",IMAGE_BITMAP,0,0,LR_LOADFROMFILE);
 if(!image)return 6;DeleteObject(image);
 AVIFileInit();PAVIFILE a=NULL;PAVISTREAM s=NULL;
 if(AVIFileOpenW(&a,L"sample50.avi",OF_READ,NULL)||AVIFileGetStream(a,&s,streamtypeVIDEO,0))return 7;
 AVISTREAMINFOW info;
 if(AVIStreamInfoW(s,&info,sizeof info)||info.dwLength!=16||info.dwRate!=info.dwScale*8||info.rcFrame.right!=317)return 8;
 unsigned char b[200000];LONG bytes=0,n=0;
 if(AVIStreamRead(s,15,1,b,sizeof b,&bytes,&n)||n!=1||b[1]!=180)return 9;
 printf("AVI 16 frames 317x180 8fps last frame read, BMP loaded\n");
 AVIStreamRelease(s);AVIFileRelease(a);AVIFileExit();return 0;
}
