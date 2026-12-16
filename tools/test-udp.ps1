#Requires -Version 7.0
param(
    [string]$Unity="$env:ProgramFiles\Unity\Hub\Editor\2022.3.22f1\Editor\Data",
    [string]$Ndk="$env:USERPROFILE\AppData\Local\Android\Sdk\ndk\28.2.13676358",
    [switch]$BuildOnly
)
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
    $bin="$Ndk/toolchains/llvm/prebuilt/windows-x86_64/bin"
    $baselib="$Unity/PlaybackEngines/AndroidPlayer/Variations/il2cpp/Release/StaticLibs/arm64-v8a/baselib.a"
    $libs=@("$dev/portlibs/switch2","$dev/libounce","$dev/portlibs/switch")
    $arch=@('-mcpu=cortex-a78c+crypto','-mtp=soft','-fPIE','-ftls-model=local-exec')
    $includes=@("-I$src","-Ibuild/loader","-I$Unity/il2cpp/external/baselib/Include/C","-I$Unity/il2cpp/external/baselib/Include")+@($libs | ForEach-Object {"-I$_/include"})
    $link=@($libs | ForEach-Object {"-L$_/lib"})
    $includes+="-I$Unity/il2cpp/external/baselib/Platforms/Android/Include"
    # Resolve the C++ namespace used by the player, keeping the original library intact.
    $symbols=& "$bin/llvm-nm.exe" "$baselib"
    if($LASTEXITCODE){throw "Cannot inspect Baselib"}
    $map=foreach($l in $symbols) {
        if ($l -match ' T (_ZN14il2cpp_baselib\d+(Baselib_(?:NetworkAddress_Encode|RegisteredNetwork_Socket_UDP_(?:Create|GetNetworkAddress|Close)))E\S*)$') {
            "$($Matches[1]) $($Matches[2])"
        }
    }
    if($map.Count -ne 4){throw 'Expected four Baselib entry points'}
    $map+=@('socket socket_fake','bind bind_fake','getsockname getsockname_fake','getsockopt getsockopt_fake',
            'setsockopt setsockopt_fake','recvfrom recvfrom_fake','sendto sendto_fake','close close_fake',
            'poll poll_fake','fcntl probe_fcntl')
    $map | Set-Content -LiteralPath "$out/udp-map.txt" -Encoding ascii
    & "$bin/llvm-objcopy.exe" "--redefine-syms=$out/udp-map.txt" $baselib "$out/udp-baselib.a"
    if($LASTEXITCODE){throw "Cannot prepare Baselib"}
    $objs=@()
    foreach ($f in @("tests/udp_probe.c","$src/local_udp.c","$src/util.c","$src/fakefd.c","$src/asset_pack.c")) {
        $o="$out/udp-$([IO.Path]::GetFileNameWithoutExtension($f)).o"
        & "$cross-gcc.exe" @arch -O2 -std=gnu11 -Ibuild -ffunction-sections -fdata-sections -D__SWITCH__ -D__SWITCH2__ @includes -c $f -o $o
        if ($LASTEXITCODE) {throw "Compile $f failed"}
        $objs+=$o
    }
    & "$cross-g++.exe" '-specs=C:/devkitPro/libounce/switch.specs' @arch @objs @link '-Wl,--start-group' "$out/udp-baselib.a" -lnx -lm '-Wl,--end-group' -o "$out/udp-probe.elf"
    if($LASTEXITCODE){throw "Link failed"}
    & "$dev/tools/bin/elf2nro.exe" "$out/udp-probe.elf" "$out/udp-probe.nro"
    if($LASTEXITCODE){throw "NRO failed"}
    if($BuildOnly){return}
    $results=Join-Path $iso ('runs\'+(Get-Date -Format 'yyyyMMdd-HHmmss-fff')+'-udp')
    New-Item -ItemType Directory -Path $results -Force | Out-Null
    "Evidence $results"
    $probe=Join-Path $iso 'user\sdmc\switch\LethalCompany\udp-probe.log'
    if (Test-Path -LiteralPath $probe){Move-Item -LiteralPath $probe -Destination "$results\prior.log"}
    $exe=Start-Process -FilePath $emu -WorkingDirectory $iso -ArgumentList '-g udp-probe.nro' -RedirectStandardOutput "$results\stdout.txt" -RedirectStandardError "$results\stderr.txt" -PassThru -WindowStyle Hidden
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
    if(!(Test-Path -LiteralPath $probe)){throw "Missing UDP log, CLI exit $($exe.ExitCode)"}
    Move-Item -LiteralPath $probe -Destination "$results\result.log"
    $lines=Get-Content -LiteralPath "$results\result.log"
    $lines
    if(!($lines -match '^PASS ')){throw "Local host test failed"}
} finally { Pop-Location }
