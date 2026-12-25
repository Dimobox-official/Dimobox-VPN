// Input: verified Flowseal 2.0.0 ZIP extracted at argv[2], zapret2 x86 1.0.9 at argv[3].
const fs=require('fs'),p=require('path'),crypto=require('crypto'),cp=require('child_process'),assert=require('assert')
const [src,x86,out]=process.argv.slice(2)
const read=f=>fs.readFileSync(p.join(src,f),'utf8')
const svc=read('service.bat')
const pick=re=>svc.match(re)[1]
const ws=pick(/^set "YoutubeWSOptions=(--wf.*)"\s*$/mi)
const profile=pick(/^set "YoutubeWSProfile=(--name=.*)"\s*$/mi).replace('%YoutubeWSActions%',pick(/^call :youtube_ws_mode ws-disorder "(.+)"\s*$/mi))
const files=fs.readdirSync(src).filter(n=>/^general.*\.bat$/i.test(n)).sort((a,b)=>a==='general.bat'?-1:b==='general.bat'?1:a.localeCompare(b,'en',{numeric:true}))
assert.equal(files.length,24)
const profiles=files.map(f=>{
 let a=read(f).split('"%BIN%winws2.exe" ')[1].replace(/\^\s*\r?\n/g,' ').trim()
 for(const [k,v] of Object.entries({BIN:'./',LUA:'../lua/',LISTS:'../lists/',GameFilterTCP:'12',GameFilterUDP:'12',YoutubeWSOptions:ws,YoutubeWSProfile:profile}))a=a.replaceAll('%'+k+'%',v)
 a=a.replaceAll('/','\\').replace(/ +/g,' ')
 assert(!/[%^\r\n]/.test(a)&&a.length<8000&&a.startsWith('--wf-'))
 return [f.slice(0,-4),a]
})
const digests={'winws2.exe':'6228bb49963ff88dbc63711f9c47ab2e5d5089f01fd623951beb6a1753ea16fa','WinDivert32.sys':'2f43f4251be4d72dd56c91bf6cce475d379eb9ba6c4dda2be3022ea633d5e807','cygwin1.dll':'f1f04586da69854a6e00f978dca5edb8318bd585f51aa88c5fd6ba9b0e3fbb65','WinDivert.dll':'b97c356ce2da49944569ade08528a0b538e102b1a60d78f0546cbdded1b1086a'}
for(const [f,h] of Object.entries(digests))assert.equal(crypto.createHash('sha256').update(fs.readFileSync(p.join(x86,f))).digest('hex'),h)
for(const arch of ['x64','x86']){
 const root=p.resolve(out,arch),bin=p.join(root,'bin')
 for(const d of ['bin','lua','lists'])fs.mkdirSync(p.join(root,d),{recursive:true})
 for(const d of ['bin','lua','lists'])for(const f of fs.readdirSync(p.join(src,d))){
 if(d==='bin'&&arch==='x86'&&!f.endsWith('.bin'))continue
 fs.copyFileSync(p.join(src,d,f),p.join(root,d,f))
 }
 if(arch==='x86')for(const f in digests)fs.copyFileSync(p.join(x86,f),p.join(bin,f))
 for(const f of ['ipset-exclude','list-general','list-exclude'])fs.writeFileSync(p.join(root,'lists',f+'-user.txt'),f.startsWith('ipset')?'203.0.113.113/32\n':'domain.example.abc\n')
 for(const [name,args] of profiles){
 const r=cp.spawnSync(p.join(bin,'winws2.exe'),['--dry-run',args],{cwd:bin,windowsVerbatimArguments:true,windowsHide:true,timeout:12000,encoding:'utf8',env:{...process.env,__COMPAT_LAYER:'RunAsInvoker'}})
 if(r.status!==0)throw Error([arch,name,r.error,r.status,r.stdout?.slice(-400),r.stderr?.slice(-400)].join('\n'))
 }
 console.log(arch,profiles.length,'OK')
}
fs.writeFileSync('app47/src/flow_profiles.h','// Generated from Flowseal 2.0.0, see LICENSE-Flowseal.txt\nstatic const struct {const wchar_t *title,*args;} flowProfiles[]={\n'+profiles.map(([n,s])=>'{L'+JSON.stringify(n)+',L'+JSON.stringify(s)+'},').join('\n')+'\n};\n')

