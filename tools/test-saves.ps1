#Requires -Version 7.0
param([string]$Unity="$env:ProgramFiles\Unity\Hub\Editor\2022.3.22f1\Editor\Data")
# Requires the private CLI profile from test-eglantine.ps1. The guest only
# writes synthetic data under its own test-saves-v2 directory and test logs.
$ErrorActionPreference='Stop'
Push-Location (Join-Path $PSScriptRoot '..')
try {
    if (!(Test-Path -LiteralPath 'build/eglantine/eden-cli.exe')) {
        throw 'Run test-eglantine.ps1 first to prepare the private CLI profile'
    }
    $dev='C:\devkitPro'
    $env:DEVKITPRO='C:/devkitPro'
    $cross="$dev\devkitA64\bin\aarch64-none-elf"
    $src="switch2/player/source"
    $libs=@("$dev/portlibs/switch2","$dev/libounce","$dev/portlibs/switch")
    $arch=@('-mcpu=cortex-a78c+crypto','-mtp=soft','-fPIE','-ftls-model=local-exec')
    $includes=@("-I$src","-Ibuild/loader")+@($libs | ForEach-Object {"-I$_/include"})
    $link=@($libs | ForEach-Object {"-L$_/lib"})
    $out="build/eglantine"
    # Compile the installed player's sendfile loop and fallback with the guest
    # ABI against our actual shims. Keep the Unity code in ignored build output.
    $pal = Get-Content -Raw -LiteralPath "$Unity\il2cpp\libil2cpp\os\ClassLibraryPAL\pal_io.cpp"
    $manual = $pal.IndexOf('static int32_t CopyFile_ReadWrite(')
    $endManual = $pal.IndexOf('#endif // !IL2CPP_HAVE_FCOPYFILE',$manual)
    $start = $pal.IndexOf('#if IL2CPP_HAVE_SENDFILE_4',$endManual)
    $end = $pal.IndexOf('// Now that the data from the file has been copied',$start)
    if ($manual -lt 0 -or $endManual -lt $manual -or $start -lt $endManual -or $end -lt $start) {
        throw 'Could not identify the Unity file-copy code'
    }
    $pal.Substring($manual,$endManual-$manual) | Set-Content -LiteralPath build/copy-manual.inc -Encoding utf8
    $pal.Substring($start,$end-$start) | Set-Content -LiteralPath build/copy-transfer.inc -Encoding utf8
    $objs=@()
    foreach ($f in @("tests/save_probe.c","$src/util.c","$src/fakefd.c","$src/asset_pack.c")) {
      $o="$out/$([IO.Path]::GetFileNameWithoutExtension($f)).o"
      & "$cross-gcc.exe" @arch -O2 -std=gnu11 -Ibuild -ffunction-sections -fdata-sections -D__SWITCH__ -D__SWITCH2__ @includes -c $f -o $o
      if ($LASTEXITCODE) {throw "Compile $f failed"}
      $objs+=$o
    }
    & "$cross-g++.exe" '-specs=C:/devkitPro/libounce/switch.specs' @arch @objs @link '-Wl,--start-group' -lnx -lm '-Wl,--end-group' -o "$out/save-probe.elf"
    if($LASTEXITCODE){throw "Link failed"}
    & "$dev\tools\bin\elf2nro.exe" "$out/save-probe.elf" "$out/save-probe.nro"
    if($LASTEXITCODE){throw "NRO failed"}
    
    $iso=Join-Path $PWD 'build\eglantine'
    $dest=Join-Path $iso 'user\sdmc\switch\LethalCompany'
    $emu=Join-Path $iso 'eden-cli.exe'
    $results=Join-Path $iso ('runs\'+(Get-Date -Format 'yyyyMMdd-HHmmss-fff')+'-save')
    New-Item -ItemType Directory -Path $results -Force | Out-Null
    "Evidence $results"
    $probe="$dest\save-probe.log"
    if (Test-Path -LiteralPath $probe){Move-Item -LiteralPath $probe -Destination "$results\prior.log"}
    foreach($n in 1..2){
     $exe=Start-Process -FilePath $emu -WorkingDirectory $iso -ArgumentList '-g save-probe.nro' -RedirectStandardOutput "$results\stdout-$n.txt" -RedirectStandardError "$results\stderr-$n.txt" -PassThru -WindowStyle Hidden
     # Allow a cold emulator start after the full game. Finish early as soon
     # as the guest has flushed a terminal result and had time to exit.
     $timer=[Diagnostics.Stopwatch]::StartNew()
     while (!$exe.WaitForExit(250) -and $timer.Elapsed.TotalSeconds -lt 35) {
       if ((Test-Path -LiteralPath $probe) -and
           (Select-String -LiteralPath $probe -Pattern '^(PASS|FAIL) ' -Quiet)) {
         [void]$exe.WaitForExit(2000)
         break
       }
     }
     if (!$exe.HasExited) {
      if(!$exe.CloseMainWindow() -or !$exe.WaitForExit(2500)){
        if(!$exe.HasExited){Stop-Process -InputObject $exe}
        if(!$exe.WaitForExit(4000)){throw 'Test process still running'}
      }
     }
     Copy-Item -LiteralPath "$iso\user\log\eden_log.txt" -Destination "$results\eden-$n.log"
     if(!(Test-Path -LiteralPath $probe)){throw "Missing save-probe.log, CLI exit code $($exe.ExitCode)"}
     Move-Item -LiteralPath $probe -Destination "$results\result-$n.log"
     $lines=Get-Content -LiteralPath "$results\result-$n.log"
     $lines
     if(!($lines -match '^PASS ')){throw "Save and backup test failed, run $n"}
     if($n -eq 2 -and !($lines -contains "reload generation $prior")) {throw 'Failed cold restart'}
     $prior=($lines[-1] -split 'generation=')[-1]
    }
} finally { Pop-Location }
