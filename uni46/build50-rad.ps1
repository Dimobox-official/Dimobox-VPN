$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$deps=@{
'kotlin-compiler-embeddable'='E39811A9E4C102E779C659EEFE90B041C66CE87578C1BFDAC07CF504D1551745'
'kotlin-stdlib'='4800CEACB2EC0BB9959A087154B8E35318EAD1EA4EBA32D4BB1B9734222A7E68'
'kotlin-reflect'='6E0F5490E6B9649DDD2670534E4D3A03BD283C3358B8EEF5D1304FD5F8A5A4FB'
'kotlin-script-runtime'='24E450FEE7645ED3590981DDDCCF397C0D9EBB725815C94C4F555CC3DB2F9F96'
}
New-Item kotlin50 -ItemType Directory -Force|Out-Null
foreach($a in $deps.Keys){
 $p="kotlin50/$a.jar"
 if(!(Test-Path $p)){Invoke-WebRequest "https://repo.maven.apache.org/maven2/org/jetbrains/kotlin/$a/1.5.31/$a-1.5.31.jar" -OutFile $p}
 if((Get-FileHash $p).Hash -ne $deps[$a]){throw "Verify Kotlin dependency $a"}
}
New-Item rad50 -ItemType Directory -Force|Out-Null
foreach($file in Get-ChildItem src/*.kt){
 $s=Get-Content $file.FullName -Raw
 $s=$s.Replace('import java.nio.file.Files','').Replace('import java.nio.file.StandardCopyOption.*','')
 $s=$s.Replace('Files.move(tmp.toPath(),file.toPath(),ATOMIC_MOVE,REPLACE_EXISTING)','check(ProcessBuilder(File("RadTap.exe").absolutePath,"commit",tmp.name).start().waitFor()==0)')
 $s=$s.Replace('Files.deleteIfExists(file.toPath())','check(!file.exists() || file.delete())')
 $s=$s.Replace('data object Drop','object Drop').Replace('= entries.firstOrNull { it.wire','= values().firstOrNull { it.wire')
 $s=$s.Replace('channel.bind(InetSocketAddress(0))','channel.socket().bind(InetSocketAddress(0))').Replace('(channel.localAddress as InetSocketAddress).port','channel.socket().localPort')
 $s=$s.Replace('ordered.putIfAbsent(start, count to data)','if (!ordered.containsKey(start)) ordered[start] = count to data')
 $s=$s.Replace('(rid * GOLDEN).rotateLeft(Math.floorMod(failures, 64))','java.lang.Long.rotateLeft(rid * GOLDEN, failures and 63)')
 $s=$s.Replace('java.lang.Long.remainderUnsigned(mixed, baseMs * 2000 + 1)','(((mixed ushr 1) % (baseMs * 2000 + 1) * 2 + (mixed and 1L)) % (baseMs * 2000 + 1))')
 Set-Content "rad50/$($file.Name)" $s -Encoding utf8
}
$k="$env:USERPROFILE/.gradle/caches/modules-2/files-2.1"
$cp=@($deps.Keys |ForEach-Object {"$PWD/kotlin50/$_.jar"})
foreach($name in 'org.jetbrains.intellij.deps/trove4j/1.0.20200330','org.jetbrains/annotations/13.0'){$cp+=(Get-ChildItem "$k/$name" -Filter *.jar -Recurse|Select-Object -First 1).FullName}
$src=Get-ChildItem rad50/*.kt|ForEach-Object FullName
Copy-Item kotlin50/kotlin-stdlib.jar rad50/kotlin.jar
java.exe -Xmx1g -cp ($cp -join ';') org.jetbrains.kotlin.cli.jvm.K2JVMCompiler -no-stdlib -no-reflect -jvm-target 1.6 -cp rad50/kotlin.jar -d rad50/engine.jar $src
if($LASTEXITCODE){throw 'Kotlin compiler'}


$packages=Join-Path $PWD 'tap50'
$archive=Join-Path $PWD '../tap-legacy.exe'
if((Get-FileHash $archive).Hash -ne '02E1013EE8D548EDC3FBAFAB672977EA8C677CF1F0B57018652FCF2A2411CBFB'){throw 'Unexpected TAP distribution'}
$extract=Join-Path ([IO.Path]::GetTempPath()) ([Guid]::NewGuid().ToString())
$zip=Join-Path $env:ProgramFiles '7-Zip\7z.exe'
& $zip e $archive "-o$extract" -aou 'driver\*' 'license.txt'
if($LASTEXITCODE){throw 'TAP extract'}
New-Item $packages -ItemType Directory -Force | Out-Null
$wanted=@{
 'OemWin2k.inf'='8892D224AE879CC35FFE216691FC6BA3266D88B6239838F7D38B3A4FF4AD74B6'
 'tap0901.cat'='AA83670A92681A19B6AED64CF0509C2B53B56C11352A88764FC25C7BF6F5C5F9'
 'tap0901.sys'='741B41F7467D312AF4CC733EA31F647FBCD06985CBB6A14117E8A87A6F7B06F5'
 'license.txt'='7423B37197A8FDB1450C0AB34634B505D51B6FE7E6C99EEBE6252637097BB615'
}
foreach($entry in $wanted.GetEnumerator()){
 $f=Get-ChildItem $extract -File |Where-Object {(Get-FileHash $_.FullName).Hash -eq $entry.Value}
 if(@($f).Count -ne 1){throw "Missing TAP file $($entry.Key)"}
 Copy-Item $f.FullName (Join-Path $packages $entry.Key)
}
if((Get-AuthenticodeSignature "$packages/tap0901.cat").Status -ne 'Valid'){throw 'Invalid TAP catalog'}

