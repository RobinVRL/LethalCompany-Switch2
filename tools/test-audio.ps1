#Requires -Version 7.0
param([switch]$BuildOnly)
$ErrorActionPreference='Stop'
Push-Location (Join-Path $PSScriptRoot '..')
try {
    $dev='C:/devkitPro'
    $env:DEVKITPRO=$dev
    $cross="$dev/devkitA64/bin/aarch64-none-elf"
    $src="switch2/player/source"
    $out="build/eglantine"
    $iso=Join-Path $PWD $out
    $emu=Join-Path $iso 'eden-cli.exe'
    if(!(Test-Path -LiteralPath $emu)){throw 'Run test-eglantine.ps1 to prepare the isolated emulator first'}
    $libs=@("$dev/portlibs/switch2","$dev/libounce","$dev/portlibs/switch")
    $arch=@('-mcpu=cortex-a78c+crypto','-mtp=soft','-fPIE','-ftls-model=local-exec')
    $includes=@("-I$src","-Ibuild/loader","-I$dev/portlibs/switch/include/SDL2")+@($libs | ForEach-Object {"-I$_/include"})
    $link=@($libs | ForEach-Object {"-L$_/lib"})
    $objs=@()
    foreach ($f in @("tests/audio_probe.c","$src/util.c")) {
        $o="$out/audio-$([IO.Path]::GetFileNameWithoutExtension($f)).o"
        & "$cross-gcc.exe" @arch -O2 -std=gnu11 -Ibuild -ffunction-sections -fdata-sections -D__SWITCH__ -D__SWITCH2__ @includes -c $f -o $o
        if ($LASTEXITCODE) {throw "Compile $f failed"}
        $objs+=$o
    }
    & "$cross-g++.exe" '-specs=C:/devkitPro/libounce/switch.specs' @arch @objs @link '-Wl,--start-group' -lSDL2 -lEGL -lnx -lm '-Wl,--end-group' -o "$out/audio-probe.elf"
    if($LASTEXITCODE){throw "Link failed"}
    & "$dev/tools/bin/elf2nro.exe" "$out/audio-probe.elf" "$out/audio-probe.nro"
    if($LASTEXITCODE){throw "NRO failed"}
    if($BuildOnly){return}
    $results=Join-Path $iso ('runs\'+(Get-Date -Format 'yyyyMMdd-HHmmss-fff')+'-audio')
    New-Item -ItemType Directory -Path $results -Force | Out-Null
    "Evidence $results"
    $probe=Join-Path $iso 'user\sdmc\switch\LethalCompany\audio-probe.log'
    if (Test-Path -LiteralPath $probe){Move-Item -LiteralPath $probe -Destination "$results\prior.log"}
    $exe=Start-Process -FilePath $emu -WorkingDirectory $iso -ArgumentList '-g audio-probe.nro' -RedirectStandardOutput "$results\stdout.txt" -RedirectStandardError "$results\stderr.txt" -PassThru -WindowStyle Hidden
    $timer=[Diagnostics.Stopwatch]::StartNew()
    while (!$exe.WaitForExit(250) -and $timer.Elapsed.TotalSeconds -lt 30) {
        if ((Test-Path -LiteralPath $probe) -and (Select-String -LiteralPath $probe -Pattern '^(PASS|FAIL) ' -Quiet)) {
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
    Copy-Item -LiteralPath "$iso\user\log\eden_log.txt" -Destination "$results\eden.log"
    if(!(Test-Path -LiteralPath $probe)){throw "Missing audio log, CLI exit $($exe.ExitCode)"}
    Move-Item -LiteralPath $probe -Destination "$results\result.log"
    $lines=Get-Content -LiteralPath "$results\result.log"
    $lines
    if(!($lines -match '^PASS ')){throw "Audio test failed"}
} finally { Pop-Location }
