#Requires -Version 7.0
[CmdletBinding()]
param(
    [string]$Game = 'C:\Program Files (x86)\Steam\steamapps\common\Lethal Company',
    [string]$Unity = "$env:ProgramFiles\Unity\Hub\Editor\2022.3.22f1\Editor\Data",
    [string]$Csc = 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\Roslyn\csc.exe',
    [ValidateSet('Managed','Cpp','Arm64')][string]$Target = 'Arm64',
    [ValidateRange(1,32)][int]$Jobs = 10,
    [switch]$Decompile,
    [switch]$Switch2Player
)
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
$data = Join-Path $Game 'Lethal Company_Data'
$managed = Join-Path $data 'Managed'
$il = Join-Path $Unity 'il2cpp/build/deploy/il2cpp.exe'
$compilerArgs = @()
$python = './.venv/Scripts/python.exe'
if ($IsLinux) {
    $python = './.venv/bin/python'
    $sdk = dotnet --list-sdks | Where-Object { $_ -match '^8[.]' } | Select-Object -Last 1
    if (!$sdk -or $sdk -notmatch '^([^ ]+) \[(.+)\]$') { throw 'Install the .NET 8 SDK' }
    $compilerArgs = @("$($Matches[2])/$($Matches[1])/Roslyn/bincore/csc.dll")
    $Csc = 'dotnet'
}
$names = @('Assembly-CSharp-firstpass','Assembly-CSharp')
if ($Decompile) {
    if (Test-Path 'src') { throw 'Refusing to overwrite the existing src directory. Omit -Decompile to rebuild edits.' }
    $spy = '.tools/ilspy/tools/net8.0/any/ilspycmd.dll'
    if (!(Test-Path $spy)) {
        New-Item -ItemType Directory -Force -Path .tools | Out-Null
        $uri = 'https://api.nuget.org/v3-flatcontainer/ilspycmd/9.1.0.7988/ilspycmd.9.1.0.7988.nupkg'
        Invoke-WebRequest -Uri $uri -OutFile '.tools/ilspycmd.zip'
        if ((Get-FileHash '.tools/ilspycmd.zip').Hash -ne '2B5058F5CCC164C33B7AABF1A5EB0CF3D3A6AF6C145AAF58EFD3ED891443AF7C') {
            throw 'Unexpected ILSpy package hash'
        }
        [IO.Compression.ZipFile]::ExtractToDirectory((Resolve-Path '.tools/ilspycmd.zip').Path, (Join-Path $PWD '.tools/ilspy'))
    }
    foreach ($name in $names) {
        & dotnet $spy --disable-updatecheck --languageversion CSharp10_0 -r $managed -p -o "src/$name" "$managed/$name.dll"
        if ($LASTEXITCODE) { throw "ILSpy failed for $name" }
    }
    & $python tools/apply-port.py
    if ($LASTEXITCODE) { throw 'Cannot apply Switch 2 edits to this game version.' }
}
foreach ($name in $names) {
    if (!(Test-Path "$managed/$name.dll")) { throw "Missing $managed/$name.dll" }
    if (!(Test-Path "src/$name/$name.csproj")) { throw "Missing $name project. Run with -Decompile in a fresh checkout." }
}

# Netcode's Unity postprocessor normally emits IL with internal access.
# Provide that access only to Roslyn. The IL2CPP step reads the real dependency.

New-Item -ItemType Directory -Path build/refs -Force | Out-Null
Add-Type -Path "$unity/il2cpp/build/deploy/Mono.Cecil.dll"
$resolver = [Mono.Cecil.DefaultAssemblyResolver]::new()
$resolver.AddSearchDirectory("$data/Managed")
$read = [Mono.Cecil.ReaderParameters]::new()
$read.AssemblyResolver = $resolver
$netcode = [Mono.Cecil.AssemblyDefinition]::ReadAssembly("$data/Managed/Unity.Netcode.Runtime.dll",$read)
try {
 $attribute = $netcode.CustomAttributes | Where-Object { $_.AttributeType.Name -eq 'InternalsVisibleToAttribute' } | Select-Object -First 1
 if (-not $attribute) { throw 'Cannot find Netcode friend assembly attribute' }
 $copy = [Mono.Cecil.CustomAttribute]::new($attribute.Constructor)
 $copy.ConstructorArguments.Add([Mono.Cecil.CustomAttributeArgument]::new($netcode.MainModule.TypeSystem.String, 'Assembly-CSharp'))
 $netcode.CustomAttributes.Add($copy)
 $netcode.Write((Join-Path $PWD 'build/refs/Unity.Netcode.Runtime.dll'))
} finally { $netcode.Dispose(); $resolver.Dispose() }

# Use Unity's NET Standard reference surface, not the desktop implementation DLLs.
$managedOutput = if ($Switch2Player) { 'build/mobile/managed' } else { 'build/managed' }
if ($Switch2Player -and $Target -ne 'Managed') { throw 'Use tools/build-player.ps1 for the Switch 2 player.' }
$dest=New-Item -ItemType Directory -Path $managedOutput -Force
foreach($name in $names) {
 $rsp=Join-Path $PWD "build/$name.rsp"
 $log=Join-Path $PWD "build/$name.log"
 $refs = @('/reference:"' + $unity + '/NetStandard/ref/2.1.0/netstandard.dll"')
 $refs += Get-ChildItem -LiteralPath "$unity/NetStandard/compat/2.1.0/shims/netfx" -Filter '*.dll' | ForEach-Object { '/reference:"'+$_.FullName+'"' }
 $refs += Get-ChildItem -LiteralPath $managed -Filter '*.dll' | Where-Object { $_.Name -notmatch '^(Assembly-CSharp.*|mscorlib|netstandard|System(\..*)?|Mono\..*|Unity\.Netcode\.Runtime)\.dll$' } | ForEach-Object { '/reference:"'+$_.FullName+'"' }
 $refs+='/reference:"build/refs/Unity.Netcode.Runtime.dll"'
 if ($name -eq "Assembly-CSharp") { $refs+= '/reference:"'+(Join-Path $dest.FullName "Assembly-CSharp-firstpass.dll")+'"' }
 $sources=Get-ChildItem -LiteralPath "src/$name" -Recurse -Filter '*.cs' | Where-Object {$_.FullName -notmatch '[\\/](obj|bin)[\\/]'} | ForEach-Object { '"'+$_.FullName+'"' }
 if ($Switch2Player -and $name -eq "Assembly-CSharp") {
    if (!(Select-String -Path 'src/Assembly-CSharp/PreInitSceneScript.cs' -SimpleMatch 'Switch2Player.Install();')) { throw 'Port edits missing from decompiled source tree' }
    $sources += @('/define:LC_SWITCH2','"switch2/Switch2Player.cs"','"switch2/Atmosphere.cs"','"switch2/SwitchAudio.cs"')
 }
 [IO.File]::WriteAllLines($rsp, [string[]]($refs+$sources))
 & $csc @compilerArgs /noconfig /nostdlib+ /nologo /langversion:10 /unsafe+ /target:library /optimize+ /deterministic+ /utf8output "/out:$dest/$name.dll" "@$rsp" > $log
 if ($LASTEXITCODE) {
  $err=Get-Content $log | Where-Object {$_ -match 'error CS'}
  $err | Group-Object { [regex]::Match($_,'CS\d+').Value } | Sort-Object Count -Descending | Format-Table Count,Name
  $err | Select-Object -First 14; if (!$err) { Get-Content $log -Tail 10 }; throw "Roslyn failed for $name"
 }
 Get-Item "$dest/$name.dll" | Format-Table Name,Length
}
if ($Target -eq 'Managed') { return }
# This sets the BCL profile for conversion only. All object code is built with devkitA64.

$deps = Get-ChildItem -LiteralPath "$data/Managed" -Filter '*.dll' | Where-Object { $_.Name -notlike "Assembly-CSharp*" }
$rebuilt = Get-ChildItem -LiteralPath 'build/managed' -Filter 'Assembly-CSharp*.dll'
if ($rebuilt.Count -ne 2) { throw 'Rebuild both managed assemblies first' }
$cpp = New-Item -Force -ItemType Directory -Path 'build/cpp'
$bcl = Join-Path $unity 'MonoBleedingEdge/lib/mono/unityaot-linux'
$inputs = @($rebuilt+$deps | ForEach-Object {
    $name = $_.Name
    if (Test-Path -LiteralPath "$bcl/$name") { "--assembly=$bcl/$name" }
    elseif (Test-Path -LiteralPath "$bcl/Facades/$name") { "--assembly=$bcl/Facades/$name" }
    else { "--assembly=$($_.FullName)" }
})
& $il --convert-to-cpp --dotnetprofile=unityaot-linux --configuration=Release --enable-stacktrace --emit-null-checks --enable-array-bounds-check --generics-option=EnableFullSharing "--generatedcppdir=$($cpp.FullName)" @inputs *> build/il2cpp.log
$result = $LASTEXITCODE
Get-Content build/il2cpp.log -Tail 24 | ForEach-Object {$_.Substring(0,[Math]::Min(340,$_.Length))}
if ($result) {throw "IL2CPP failed with $result"}
Write-Host "Generated $(@(Get-ChildItem -LiteralPath $cpp.FullName -File).Count) IL2CPP source files"

if ($Target -eq 'Cpp') { return }
& ./tools/build-arm64.ps1 -UnityData $Unity -Jobs $Jobs
