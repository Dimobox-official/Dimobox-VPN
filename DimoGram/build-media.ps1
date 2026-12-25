$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
# PowerShell 7, w64devkit i686 (GCC 16.2), CMake 4.5 in PATH.
if((Get-FileHash ff716.tar.xz).Hash -ne 'D1406DEA139DBA8B99409D78222272FE25FE30CC5DAD7E11C70874F45E4ED17F'){throw 'ffmpeg archive'}
if((Get-FileHash rltg.tar.gz).Hash -ne 'EDC469495D49856A83304E249177987306FFD1C0AD4FB0847666C3A9214A85B3'){throw 'rlottie archive'}
if((Test-Path ffmpeg-7.1.6) -or (Test-Path rlottie-53c9679069eb6b6513ccc3c892ef4f4a760658da)){throw 'Build in a fresh extracted folder'}
& "$env:SystemRoot/System32/tar.exe" -xf ff716.tar.xz
& "$env:SystemRoot/System32/tar.exe" -xf rltg.tar.gz
Set-Location ffmpeg-7.1.6
Copy-Item ../legacythread.h compat/
$f='compat/w32pthreads.h';$s=Get-Content $f -Raw
$s=$s -replace '(?s)/\* use light weight.*?(?=#define PTHREAD_CANCEL_ENABLE)',('#include "legacythread.h"'+[Environment]::NewLine)
$s=$s -replace '(?s)static inline int pthread_mutex_init.*?(?=static inline int pthread_setcancelstate)',''
Set-Content $f $s -Encoding ascii
sh.exe ./configure --disable-autodetect --disable-network --disable-everything --disable-doc --disable-debug --disable-x86asm --disable-asm --target-os=mingw32 --arch=x86 --enable-w32threads --disable-pthreads --disable-ffprobe --disable-ffplay --disable-avdevice --disable-postproc --disable-shared --enable-static --enable-small --enable-ffmpeg --enable-protocol=file,pipe --enable-demuxer=matroska,mov,ogg,wav,avi,mp3,aac,image2,webp_pipe --enable-parser=h264,hevc,vp8,vp9,opus,vorbis,aac,mpegaudio,mpeg4video,mjpeg --enable-decoder=h264,hevc,vp8,vp9,opus,vorbis,mp3,aac,mpeg4,pcm_s16le,pcm_u8,rawvideo,webp,mjpeg,flac,msvideo1 --enable-encoder=opus,mpeg4,msvideo1,pcm_s16le,rawvideo,aac --enable-muxer=ogg,opus,avi,wav,mp4,rawvideo --enable-filter=scale,pad,crop,fps,aresample,aformat,format,trim,atrim,transpose,vflip,hflip,anull,null,setsar --extra-cflags="-march=i486" --extra-ldflags="-static -Wl,--major-subsystem-version,5,--minor-subsystem-version,0"
if($LASTEXITCODE){throw 'configure'}
$f='libavutil/random_seed.c';$s=Get-Content $f -Raw
$s=$s.Replace('#include <bcrypt.h>','#include <wincrypt.h>')
$s=$s -replace '(?s)BCRYPT_ALG_HANDLE algo_handle;.*?(?=#endif)', 'HCRYPTPROV provider=0;
    if(CryptAcquireContextA(&provider,NULL,NULL,PROV_RSA_FULL,CRYPT_VERIFYCONTEXT|CRYPT_SILENT)){
        BOOL ok=CryptGenRandom(provider,len,buf);
        CryptReleaseContext(provider,0);
        if(ok) return 0;
    }
'
Set-Content $f $s -Encoding ascii
$f='fftools/cmdutils.c'
(Get-Content $f -Raw).Replace('SetDllDirectory("");','BOOL (WINAPI *set_dir)(LPCSTR)=(void*)GetProcAddress(GetModuleHandleA("kernel32.dll"), "SetDllDirectoryA"); if(set_dir) set_dir("");')|Set-Content $f -Encoding ascii
make.exe V=1 -j6 ffmpeg.exe
if($LASTEXITCODE){throw 'ffmpeg'}
Copy-Item ffmpeg.exe ../DimoMedia.exe
Set-Location ../rlottie-53c9679069eb6b6513ccc3c892ef4f4a760658da
cmake.exe -S . "-DCMAKE_POLICY_VERSION_MINIMUM=3.5" -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release -DLOTTIE_MODULE=OFF -DLOTTIE_THREAD=OFF -DLOTTIE_CACHE=OFF -DBUILD_SHARED_LIBS=OFF -DLOTTIE_TEST=OFF
if($LASTEXITCODE){throw 'cmake'}
$f='build/CMakeFiles/rlottie.dir/flags.make';(Get-Content $f -Raw).Replace('-Werror','-DLOT_BUILD -march=i486 -O2')|Set-Content $f -Encoding ascii
$f='src/vector/stb/stb_image.cpp';(Get-Content $f -Raw).Replace('return stbi_load(filename, x, y, comp, req_comp);','return nullptr;').Replace('return stbi_load_from_memory','return nullptr; // disabled: stbi_load_from_memory')|Set-Content $f -Encoding ascii

$f='src/vector/vrle.cpp';("#include <limits>`n"+(Get-Content $f -Raw))|Set-Content $f -Encoding ascii
cmake.exe --build build --target rlottie -j 6
if($LASTEXITCODE){throw 'rlottie'}
g++.exe -std=c++17 -Os -DLOT_BUILD -Iinc -static -s '-Wl,--major-subsystem-version,5,--minor-subsystem-version,0' ../animation.cpp build/librlottie.a -o ../DimoSticker.exe
if($LASTEXITCODE){throw 'sticker helper'}
