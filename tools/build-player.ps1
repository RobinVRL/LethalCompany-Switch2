#Requires -Version 7.0
param(
 [string]$Game='C:\Program Files (x86)\Steam\steamapps\common\Lethal Company',
 [string]$Unity="$env:ProgramFiles\Unity\Hub\Editor\2022.3.22f1\Editor\Data",
 [string]$Ndk="$env:USERPROFILE\AppData\Local\Android\Sdk\ndk\28.2.13676358"
)
$ErrorActionPreference='Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$il=Join-Path $Unity 'il2cpp/build/deploy/il2cpp.exe'
$data=Join-Path $Game 'Lethal Company_Data'
$player=Join-Path $Unity 'PlaybackEngines/AndroidPlayer/Variations/il2cpp'
$base=Join-Path $player 'Release/StaticLibs/arm64-v8a'
& ./build.ps1 -Target Managed -Switch2Player -Game $Game -Unity $Unity
$out=(New-Item -ItemType Directory -Force -Path build/mobile).FullName
$cpp=(New-Item -ItemType Directory -Force -Path "$out/cpp").FullName
$cache=(New-Item -ItemType Directory -Force -Path "$out/cache").FullName
$env:ANDROID_NDK_ROOT=$ndk
$env:ANDROID_NDK_HOME=$ndk
$env:ANDROID_HOME=(Split-Path (Split-Path $ndk))
if ($IsLinux) {
 $il=Join-Path $Unity 'il2cpp/build/deploy/il2cpp'
} else {
 $env:JAVA_HOME='C:\Program Files\Android\Android Studio\jbr'
}
$bcl="$unity/MonoBleedingEdge/lib/mono/unityaot-linux"
$deps = Get-ChildItem -LiteralPath "$data/Managed" -Filter '*.dll' | Where-Object { $_.Name -notlike "Assembly-CSharp*" }
$rebuilt = Get-ChildItem -LiteralPath 'build/mobile/managed' -Filter 'Assembly-CSharp*.dll'
$inputs=@($rebuilt+$deps | ForEach-Object {
 $name=$_.Name
 if (Test-Path -LiteralPath "$bcl/$name") { "--assembly=$bcl/$name" }
 elseif (Test-Path -LiteralPath "$bcl/Facades/$name") { "--assembly=$bcl/Facades/$name" }
 elseif (Test-Path -LiteralPath "$player/Managed/$name") { "--assembly=$player/Managed/$name" }
 else { "--assembly=$($_.FullName)" }
})
$flags = @('--dotnetprofile=unityaot-linux','--platform=Android','--architecture=ARM64','--configuration=Release', "--outputpath=$out/libil2cpp.so", "--baselib-directory=$base", "--tool-chain-path=$ndk", "--generatedcppdir=$cpp","--cachedirectory=$cache",'--generics-option=EnableFullSharing','--emit-null-checks','--enable-array-bounds-check')

& $il --convert-to-cpp --compile-cpp @flags @inputs *> "$out/player.log"
if ($LASTEXITCODE -or !(Test-Path "$out/libil2cpp.so")) {
 Get-Content "$out/player.log" -Tail 25
 throw 'IL2CPP player build failed'
}
Get-Content "$out/player.log" -Tail 3
