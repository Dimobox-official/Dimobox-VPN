//go:build ignore

#include <rlottie.h>
#include <cstdio>
#include <algorithm>
#include <cmath>
#include <fcntl.h>
#include <io.h>
#include <vector>
int main(int argc,char**argv){
 if(argc!=2||std::string(argv[1])!="--render")return 5;
 if(!freopen("input.json","rb",stdin)||!freopen("frames.bin","wb",stdout))return 6;
 _setmode(_fileno(stdin),_O_BINARY);
 _setmode(_fileno(stdout),_O_BINARY);
 std::vector<char> in(1024*1024+1);
 auto n=fread(in.data(),1,in.size(),stdin);
 if(!n||n>=in.size())return 1;
 auto a=rlottie::Animation::loadFromData(std::string(in.data(),n),"tg","",false);
 if(!a||!a->totalFrame()||a->totalFrame()>1200)return 2;
 double fps=a->frameRate();if(!(fps>=1&&fps<=120))return 3;
 std::vector<uint32_t> b(160*160);
 rlottie::Surface surface(b.data(),160,160,640);
 for(unsigned i=0;i<60;i++){
  unsigned f=unsigned(i*fps/15);if(f>=a->totalFrame())break;
  std::fill(b.begin(),b.end(),0);
  a->renderSync(f,surface);
  if(fwrite(b.data(),4,b.size(),stdout)!=b.size())return 4;
 }
 return 0;
}
