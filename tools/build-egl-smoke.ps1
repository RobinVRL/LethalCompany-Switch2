#Requires -Version 7.0
# Run from test-eglantine.ps1 after building the host and its icon.
$ErrorActionPreference='Stop'
$dev='C:\devkitPro'
$env:DEVKITPRO='C:/devkitPro'
$cross="$dev\devkitA64\bin\aarch64-none-elf"
$src="switch2/player/source"
$libs=@("$dev/portlibs/switch2","$dev/libounce","$dev/portlibs/switch")
$arch=@('-mcpu=cortex-a78c+crypto','-mtp=soft','-fPIE','-ftls-model=local-exec')
$includes=@("-I$src","-Ibuild/loader")+@($libs | ForEach-Object {"-I$_/include"})
$link=@($libs | ForEach-Object {"-L$_/lib"})
$out="build/eglantine"
$objs=@()
foreach ($f in @("tests/egl_smoke.c","$src/loading.c","$src/loading_view.c","$src/egl_startup.c")) {
  $o="$out/$([IO.Path]::GetFileNameWithoutExtension($f)).o"
  & "$cross-gcc.exe" @arch -O2 -std=gnu11 -Wall -Wextra -D__SWITCH__ -D__SWITCH2__ @includes -c $f -o $o
  if ($LASTEXITCODE) {throw "Compile $f failed"}
  $objs+=$o
}
& "$cross-g++.exe" '-specs=C:/devkitPro/libounce/switch.specs' @arch @objs @link '-Wl,--start-group' -lEGL -lpng -lz -lnx -lm '-Wl,--end-group' -o "$out/egl-smoke.elf"
if($LASTEXITCODE){throw "Link failed"}
& "$dev\tools\bin\elf2nro.exe" "$out/egl-smoke.elf" "$out/egl-smoke.nro"
if($LASTEXITCODE){throw "NRO failed"}
