param(
 [string]$UnityData = "$env:ProgramFiles\Unity\Hub\Editor\2022.3.22f1\Editor\Data",
 [ValidateRange(1,32)][int]$Jobs = 10
)
$ErrorActionPreference='Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$dkp = $env:DEVKITPRO
$bin = "$dkp/devkitA64/bin/aarch64-none-elf"
if (!(Test-Path "$bin-g++.exe")) { throw 'Set DEVKITPRO to the native Windows devkitPro path.' }
$lib = "$UnityData/il2cpp/libil2cpp"
$base = "$UnityData/il2cpp/external/baselib/Include"
$cpu = (Select-String -Path "$dkp/libounce/switch2_cpu.mk" -Pattern '^SWITCH2_CPU\s*:=\s*(.+)').Matches.Groups[1].Value.Trim()
if ($cpu -notmatch '^-mcpu=[a-z0-9+-]+$') { throw "Unsupported Switch 2 CPU flags: $cpu" }
$flags = @(
 $cpu, '-mtp=soft','-ftls-model=local-exec','-fPIE','-Og','-fno-strict-aliasing','-fwrapv',
 '-ffunction-sections','-fdata-sections','-D_DEFAULT_SOURCE','-DNDEBUG','-D__SWITCH__','-D__SWITCH2__',
 '-DIL2CPP_TARGET_CUSTOM=1','-DIL2CPP_TARGET_POSIX=1','-DIL2CPP_ENABLE_STACKTRACE_SENTRIES=1',
 '-DIL2CPP_PLATFORM_SUPPORTS_CUSTOM_SECTIONS=0','-DIL2CPP_MONO_DEBUGGER=0',
 '-DIL2CPP_ENABLE_WRITE_BARRIERS=1','-DIL2CPP_ENABLE_STRICT_WRITE_BARRIERS=0',
 '-DIL2CPP_ENABLE_LAZY_STATIC_CONSTRUCTORS=1','-Iswitch2',
 "-I""$lib""","-I""$lib/pch""","-I""$base""","-I""$dkp/libounce/include""",
 "-I""$base/../Platforms/EmbeddedLinux/Include"""
) -join ' '
$files = @(Get-ChildItem build/cpp -File | Where-Object Extension -in '.c','.cpp' | Sort-Object Name)
if (!$files.Count -or !(Test-Path 'build/cpp/Data/Metadata/global-metadata.dat')) { throw 'Run IL2CPP first' }
$rules = [Collections.Generic.List[string]]::new()
$rules.Add("bin = $bin".Replace('\','/'))
$rules.Add("flags = $flags".Replace('\','/'))
$rules.Add(@'
builddir = build/arm64
rule cxx
  command = "${bin}-g++.exe" $flags -DBASELIB_INLINE_NAMESPACE=il2cpp_baselib -std=gnu++17 -Wno-invalid-offsetof -fno-rtti ${extra}-include switch2/codegen.hpp -MMD -MF $out.d -c $in -o $out
  depfile = $out.d
  deps = gcc
  description = CXX $in
rule cc
  command = "${bin}-gcc.exe" $flags -std=gnu11 -MMD -MF $out.d -c $in -o $out
  depfile = $out.d
  deps = gcc
  description = CC $in
rule archive
  command = "${bin}-ar.exe" rcsD $out @$out.rsp
  rspfile = $out.rsp
  rspfile_content = $in
  description = ARCHIVE $out
'@)
$objects = foreach ($f in $files) {
 $src = $f.Name.Replace(' ', '$ ')
 $out = "build/arm64/$src.o"
 $rule = if ($f.Extension -eq '.c') { 'cc' } else { 'cxx' }
 $rules.Add("build $out"+": $rule build/cpp/$src")
 # Unity emits its runtime registration pointer under this guard in just one unit.
 if ($src -eq 'Il2CppCodeRegistration.cpp') { $rules.Add('  extra = -DRUNTIME_IL2CPP=1 ') }
 if ($src -eq 'Il2CppCCWs.cpp') { $rules.Add('  extra = -include switch2/atomics.hpp ') }
 $out
}
$archive = 'build/arm64/libLethalManaged.a'
$rules.Add("build $archive"+": archive "+($objects -join ' '))
$rules.Add("default $archive")
[IO.File]::WriteAllLines((Join-Path $PWD 'build/arm64.ninja'), $rules, [Text.UTF8Encoding]::new($false))
& ninja -f build/arm64.ninja -j $Jobs -k 8
if ($LASTEXITCODE) { throw 'ARM64 compile failed' }
