$ErrorActionPreference='Stop'
function Update-GoSource($name,$func){
 $f=Join-Path $env:GOROOT "src/$name"
 if(!(Test-Path "$f.orig")){Copy-Item $f "$f.orig"}
 $s=(Get-Content "$f.orig" -Raw).Replace("\r","\r") -replace "\x0d",""
 $s=& $func $s
 [IO.File]::WriteAllText($f,$s)
}
Update-GoSource runtime/os_windows.go {param($s)
 $s=$s -replace '(?m)^//go:cgo_import_dynamic runtime._(AddVectoredContinueHandler|GetErrorMode|GetQueuedCompletionStatusEx|RaiseFailFastException|WerGetFlags|WerSetFlags|RtlVirtualUnwind|RtlLookupFunctionEntry|CreateWaitableTimerExW) .*$', ''
 $s=$s.Replace('type stdFunction unsafe.Pointer','
//go:cgo_import_dynamic runtime._XPQueue GetQueuedCompletionStatus%5 "kernel32.dll"
//go:cgo_import_dynamic runtime._XPSystem GetSystemDirectoryW%2 "kernel32.dll"
//go:cgo_import_dynamic runtime._XPRandom SystemFunction036%2 "advapi32.dll"
var _XPQueue, _XPSystem, _XPRandom stdFunction
type stdFunction unsafe.Pointer')
 $s=$s.Replace('return stdcall3(_LoadLibraryExW, uintptr(unsafe.Pointer(&name[0])), 0, _LOAD_LIBRARY_SEARCH_SYSTEM32)','
 var path [512]uint16
 n:=stdcall2(_XPSystem,uintptr(unsafe.Pointer(&path[0])),260)
 if n==0 || n>=260 || len(name)>250{return 0}
 path[n]=92
 copy(path[n+1:],name)
 return stdcall3(_LoadLibraryExW,uintptr(unsafe.Pointer(&path[0])),0,0)')
 $s=$s -replace '(?s)bcryptPrimitives := windowsLoadSystemLib.*?\n\s*n32 :=','_ProcessPrng = _XPRandom
 n32 :='
 $s.Replace('return stdcall4(_CreateWaitableTimerExW','if _CreateWaitableTimerExW==nil{return 0};return stdcall4(_CreateWaitableTimerExW')
}
Update-GoSource runtime/syscall_windows.go {param($s)
 $s -replace '(?s)handle, _, err = syscall_SyscallN\(uintptr\(unsafe.Pointer\(_LoadLibraryExW\)\).*?_LOAD_LIBRARY_SEARCH_SYSTEM32\)','n:=0
 for *(*uint16)(add(unsafe.Pointer(filename),uintptr(2*n)))!=0{n++;if n>245{return 0,87}}
 handle=windowsLoadSystemLib(unsafe.Slice(filename,n+1))
 if handle==0{err=126}'
}
Update-GoSource runtime/signal_windows.go {param($s)
 $s.Replace('func preventErrorDialogs() {','func preventErrorDialogs() {if _GetErrorMode==nil{stdcall1(_SetErrorMode,_SEM_FAILCRITICALERRORS|_SEM_NOGPFAULTERRORBOX|_SEM_NOOPENFILEERRORBOX);return}').Replace('func enableWER() {','func enableWER() {if _GetErrorMode==nil{return}').Replace('stdcall3(_RaiseFailFastException','if _RaiseFailFastException==nil{exit(2)};stdcall3(_RaiseFailFastException')
}
Update-GoSource runtime/netpoll_windows.go {param($s)
 $s -replace '(?m)if stdcall6\(_GetQueuedCompletionStatusEx,.*?== 0 \{','n=1
 e0:=&entries[0]
 if stdcall5(_XPQueue,iocphandle,uintptr(unsafe.Pointer(&e0.qty)),uintptr(unsafe.Pointer(&e0.key)),uintptr(unsafe.Pointer(&e0.ov)),uintptr(wait))==0 && e0.ov==nil {'
}
Update-GoSource syscall/zsyscall_windows.go {param($s)
 $s -replace '(func CancelIoEx[^\n]+\{)','$1
 if procCancelIoEx.Find()!=nil{return CancelIo(s)}'
}
Update-GoSource internal/poll/fd_windows.go {param($s)
 $s.Replace('"internal/race"','"internal/race";"runtime"').Replace('func execIO(o *operation, submit func(o *operation) error) (int, error) {','func execIO(o *operation, submit func(o *operation) error) (int, error) {
 runtime.LockOSThread()
 defer runtime.UnlockOSThread()')
}
Update-GoSource net/sock_windows.go {param($s)
 $s.Replace('windows.WSA_FLAG_OVERLAPPED|windows.WSA_FLAG_NO_HANDLE_INHERIT','windows.WSA_FLAG_OVERLAPPED')
}
Update-GoSource crypto/internal/sysrand/rand_windows.go {param($s)
 $s.Replace('"internal/syscall/windows"','("syscall";"unsafe")').Replace('return windows.ProcessPrng(b)','if len(b)==0{return nil}
 var h syscall.Handle
 if err:=syscall.CryptAcquireContext(&h,nil,nil,1,0xf0000000);err!=nil{return err}
 defer syscall.CryptReleaseContext(h,0)
 return syscall.CryptGenRandom(h,uint32(len(b)),(*byte)(unsafe.Pointer(&b[0])))')
}
