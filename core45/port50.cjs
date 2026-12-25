const fs=require('fs')
const map=JSON.parse(fs.readFileSync('overlay.json','utf8').replace(/^\uFEFF/,'')).Replace
const path=require('path')
function patch(name,...pairs){
 const full=path.resolve(process.env.GOROOT,'src',name+'.go')
 let s=fs.readFileSync(full,'utf8').replaceAll('\r\n','\n')
 for(const [a,b] of pairs){if(!s.includes(a))throw Error(a);s=s.replace(a,b)}
 const to=path.resolve('port50',path.basename(full))
 fs.writeFileSync(to,s);map[full]=to
}
fs.mkdirSync('port50',{recursive:true})
patch('runtime/os_windows',
 ['//go:cgo_import_dynamic runtime._AddVectoredExceptionHandler AddVectoredExceptionHandler%2 "kernel32.dll"',''],
 ['//go:cgo_import_dynamic runtime._XPRandom SystemFunction036%2 "advapi32.dll"',`//go:cgo_import_dynamic runtime._acq50 CryptAcquireContextW%5 "advapi32.dll"
//go:cgo_import_dynamic runtime._rng50 CryptGenRandom%3 "advapi32.dll"
//go:cgo_import_dynamic runtime._rel50 CryptReleaseContext%2 "advapi32.dll"
var _acq50,_rng50,_rel50 stdFunction`],
 ['_ProcessPrng = _XPRandom',`k50:=windowsLoadSystemLib([]uint16{'k','e','r','n','e','l','3','2','.','d','l','l',0})
 _AddVectoredExceptionHandler=windowsFindfunc(k50,[]byte("AddVectoredExceptionHandler\\000"))`],
 ['if stdcall2(_ProcessPrng, uintptr(unsafe.Pointer(&r[0])), uintptr(len(r)))&0xff != 0 {',`var h uintptr
 if len(r)==0||stdcall5(_acq50,uintptr(unsafe.Pointer(&h)),0,0,1,0xf0000000)==0{return 0}
 ok:=stdcall3(_rng50,h,uintptr(len(r)),uintptr(unsafe.Pointer(&r[0])))
 stdcall2(_rel50,h,0)
 if ok!=0 {`])
patch('runtime/signal_windows',['stdcall2(_AddVectoredExceptionHandler, 1, abi.FuncPCABI0(exceptiontramp))','if _AddVectoredExceptionHandler!=nil {stdcall2(_AddVectoredExceptionHandler, 1, abi.FuncPCABI0(exceptiontramp))}'])
patch('net/fd_windows',['func canUseConnectEx(net string) bool {','func canUseConnectEx(net string) bool {\n if nt50(){return false}'])
patch('net/lookup_windows',
 ['func (r *Resolver) lookupIP(ctx context.Context, network, name string) ([]IPAddr, error) {',`func nt50()bool{v,_:=syscall.GetVersion();return v&65535==5}
func (r *Resolver) lookupIP(ctx context.Context, network, name string) ([]IPAddr, error) {
 if nt50(){
  if e:=ctx.Err();e!=nil{return nil,e}
  if ipVersion(network)=='6'{return nil,newDNSError(errNoSuchHost,name,"")}
  runtime.LockOSThread()
  defer runtime.UnlockOSThread()
  host,e:=syscall.GetHostByName(name)
  if e!=nil{return nil,newDNSError(e,name,"")}
  if host==nil||host.Length!=4||host.AddrType!=syscall.AF_INET||host.AddrList==nil{return nil,newDNSError(errNoSuchHost,name,"")}
  var out []IPAddr
  for i:=0;i<256;i++{
   p:=*(**[4]byte)(unsafe.Add(unsafe.Pointer(host.AddrList),uintptr(i)*unsafe.Sizeof(uintptr(0))))
   if p==nil{break}
   out=append(out,IPAddr{IP:IPv4(p[0],p[1],p[2],p[3])})
  }
  if len(out)==0{return nil,newDNSError(errNoSuchHost,name,"")}
  return out,nil
 }`],
 ['if systemConf().mustUseGoResolver(r) {','if nt50()||systemConf().mustUseGoResolver(r) {'])
patch('net/interface_windows',
 ['func adapterAddresses() ([]*windows.IpAdapterAddresses, error) {','func adapterAddresses() ([]*windows.IpAdapterAddresses, error) {\n if nt50(){return nil,nil}'],
 ['func interfaceTable(ifindex int) ([]Interface, error) {',`func adapters50()(*syscall.IpAdapterInfo,error){
 var n uint32
 e:=syscall.GetAdaptersInfo(nil,&n)
 if e==syscall.Errno(232){return nil,nil}
 if n==0||n>16777216{return nil,e}
 b:=make([]byte,n);a:=(*syscall.IpAdapterInfo)(unsafe.Pointer(&b[0]))
 return a,syscall.GetAdaptersInfo(a,&n)
}
func text50(b []byte)string{for i,c:=range b{if c==0{return string(b[:i])}};return string(b)}
func interfaceTable(ifindex int) ([]Interface, error) {
 if nt50(){
  a,e:=adapters50();if e!=nil{return nil,e}
  var list []Interface
  for ;a!=nil;a=a.Next{
   if ifindex!=0&&ifindex!=int(a.Index){continue}
   f:=Interface{Index:int(a.Index),Name:text50(a.AdapterName[:]),MTU:1500}
   if a.AddressLength<=8{f.HardwareAddr=append(HardwareAddr(nil),a.Address[:a.AddressLength]...)}
   if text50(a.IpAddressList.IpAddress.String[:])!="0.0.0.0"{f.Flags=FlagUp|FlagRunning|FlagBroadcast}
   list=append(list,f)
  }
  return list,nil
 }`],
 ['func interfaceAddrTable(ifi *Interface) ([]Addr, error) {',`func interfaceAddrTable(ifi *Interface) ([]Addr, error) {
 if nt50(){
  a,e:=adapters50();if e!=nil{return nil,e}
  var list []Addr
  for ;a!=nil;a=a.Next{
   if ifi!=nil&&ifi.Index!=int(a.Index){continue}
   for p:=&a.IpAddressList;p!=nil;p=p.Next{
    ip:=ParseIP(text50(p.IpAddress.String[:])).To4()
    mask:=ParseIP(text50(p.IpMask.String[:])).To4()
    if ip!=nil&&mask!=nil&&!ip.IsUnspecified(){list=append(list,&IPNet{IP:ip,Mask:IPMask(mask)})}
   }
  }
  return list,nil
 }`])
fs.writeFileSync("overlay50.json",JSON.stringify({Replace:map},null,2))


