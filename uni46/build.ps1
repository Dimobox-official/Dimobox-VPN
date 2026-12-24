$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$k="$env:USERPROFILE/.gradle/caches/modules-2/files-2.1"
$cp=foreach($name in 'org.jetbrains.kotlin/kotlin-compiler-embeddable/1.9.24','org.jetbrains.kotlin/kotlin-stdlib/1.9.24','org.jetbrains.kotlin/kotlin-reflect/1.6.10','org.jetbrains.kotlin/kotlin-script-runtime/1.9.24','org.jetbrains.intellij.deps/trove4j/1.0.20200330','org.jetbrains/annotations/13.0'){(Get-ChildItem "$k/$name" -Filter *.jar -Recurse|Select-Object -First 1).FullName}
$src=Get-ChildItem src/*.kt|ForEach-Object FullName
Copy-Item $cp[1] kotlin.jar
java.exe -Xmx1g -cp ($cp -join ';') org.jetbrains.kotlin.cli.jvm.K2JVMCompiler -no-stdlib -no-reflect -jvm-target 1.8 -cp kotlin.jar -d engine.jar $src
if($LASTEXITCODE){throw 'Kotlin compiler'}
