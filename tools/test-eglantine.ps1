#Requires -Version 7.0
[CmdletBinding()]
param(
    [string]$Cli = "$env:USERPROFILE\Downloads\eglantine-windows-x86_64\eden-cli.exe",
    [ValidateRange(5,300)][int]$Seconds = 30,
    [switch]$Graphics
)
# The portable profile is private to these tests. The real emulator's SD,
# config, keys, NAND and saves are never copied or modified.
$ErrorActionPreference='Stop'
Push-Location (Join-Path $PSScriptRoot '..')
try {
    $iso = Join-Path $PWD 'build\eglantine'
    $dest = Join-Path $iso 'user\sdmc\switch\LethalCompany'
    $src = Join-Path $PWD 'build\sd\switch\LethalCompany'
    $emu = Join-Path $iso 'eden-cli.exe'
    $report = Join-Path $iso ('runs\'+(Get-Date -Format 'yyyyMMdd-HHmmss-fff'))
    New-Item -ItemType Directory -Force -Path $dest,$report | Out-Null
    if ((Get-Item -LiteralPath $Cli).FullName -ne $emu) {
        Copy-Item -LiteralPath $Cli -Destination $emu
        Get-ChildItem -LiteralPath (Split-Path -Parent $Cli) -Filter '*.dll' -File |
            Copy-Item -Destination $iso
    }
    $manifest = Join-Path $src 'SHA256SUMS'
    $entries = Get-Content -LiteralPath $manifest
    $hash = (Get-FileHash -LiteralPath "$src\LethalCompany.nro").Hash
    if ($entries -notcontains "$hash  LethalCompany.nro") { throw 'Run build-switch2.ps1 -CheckOnly first' }
    foreach ($entry in $entries) {
        if ($entry -notmatch '^([a-f0-9]{64})  ([\w ./-]+)$' -or $entry.Contains('..')) {
            throw 'Unexpected SD manifest entry'
        }
        $key,$path = $entry -split '  ',2
        if ([IO.Path]::IsPathRooted($path)) { throw 'Expected relative SD path' }
        $out = Join-Path $dest $path
        if (!(Test-Path -LiteralPath $out) -or (Get-FileHash -LiteralPath $out).Hash -ne $key) {
            New-Item -ItemType Directory -Path (Split-Path -Parent $out) -Force | Out-Null
            Copy-Item -LiteralPath (Join-Path $src $path) -Destination $out
            if ((Get-FileHash -LiteralPath $out).Hash -ne $key) { throw "Bad SD copy $path" }
        }
    }
    Copy-Item -LiteralPath $manifest -Destination $dest
    $cases = @('game')
    if ($Graphics) {
        & "$PSScriptRoot\build-egl-smoke.ps1"
        $cases += 'plain','loader'
    }
    $results = foreach ($mode in $cases) {
        $run = Join-Path $report $mode
        New-Item -ItemType Directory -Path $run | Out-Null
        $logs = 'debug.log','egl-smoke.log','egl-driver.log','graphics.log'
        foreach ($n in ($logs + 'test-loader')) {
            $p = Join-Path $dest $n
            if (Test-Path -LiteralPath $p) { Move-Item -LiteralPath $p -Destination "$run\prior-$n" }
        }
        $game = $mode -eq 'game'
        if ($mode -eq 'loader') { New-Item -ItemType File -Path "$dest\test-loader" | Out-Null }
        $nro = if ($game) { 'user\sdmc\switch\LethalCompany\LethalCompany.nro' } else { 'egl-smoke.nro' }
        $limit = if ($game) { $Seconds } else { [Math]::Min(15,$Seconds) }
        Write-Host "Eglantine $mode ($limit seconds)"
        $exe = Start-Process -FilePath $emu -WorkingDirectory $iso -ArgumentList "-g $nro" -WindowStyle Hidden -PassThru -RedirectStandardOutput "$run\stdout.txt" -RedirectStandardError "$run\stderr.txt"
        $timedOut = !$exe.WaitForExit(1000*$limit)
        if ($timedOut) {
            if (!$exe.CloseMainWindow() -or !$exe.WaitForExit(2500)) {
                if (!$exe.HasExited) { Stop-Process -InputObject $exe }
                if (!$exe.WaitForExit(4000)) { throw "Could not stop test process $($exe.Id)" }
            }
        }
        foreach ($p in (@("$iso\user\log\eden_log.txt") + @($logs | ForEach-Object { Join-Path $dest $_ }))) {
            if (Test-Path -LiteralPath $p) { Copy-Item -LiteralPath $p -Destination $run }
        }
        $path = Join-Path $run $(if ($game) { 'debug.log' } else { 'egl-smoke.log' })
        $log = if (Test-Path -LiteralPath $path) { [IO.File]::ReadAllText($path) } else { '' }
        $state = 'NO_RESULT'
        if ($log -match 'Switch 2 code mapping unavailable') { $state = 'MISSING_KAIHEN' }
        elseif ($log -match '(?m)^\[fatal\]|^FAIL |EGL initialization failed|EGL surface creation failed') { $state = 'FAILED' }
        elseif (!$game -and $log.Contains('PASS EGL GLES3 readback and swap')) { $state = 'PIXEL_AND_SWAP' }
        elseif ($game -and $log.Contains('first successful EGL swap') -and $log.Contains('first render returned')) { $state = 'FRAME_AND_SWAP' }
        [pscustomobject]@{case=$mode; state=$state; timedOut=$timedOut; exitCode=$exe.ExitCode; sha256=(Get-FileHash -LiteralPath (Join-Path $iso $nro)).Hash}
    }
    $summary = [ordered]@{emulator=(Get-FileHash -LiteralPath $emu).Hash; manifest=(Get-FileHash -LiteralPath $manifest).Hash; results=@($results)}
    $summary | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath "$report\report.json" -Encoding utf8
    $results | Format-Table case,state,timedOut,exitCode | Out-Host
    Write-Host "Evidence in $report"
    if (@($results | Where-Object { $_.state -notin 'FRAME_AND_SWAP','PIXEL_AND_SWAP' }).Count) {
        throw 'Eglantine did not complete the requested startup checks. See report.json and guest logs.'
    }
} finally { Pop-Location }
