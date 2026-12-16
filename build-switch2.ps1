#Requires -Version 7.0
[CmdletBinding()]
param(
    [string]$Game = 'C:\Program Files (x86)\Steam\steamapps\common\Lethal Company',
    [string]$Unity = "$env:ProgramFiles\Unity\Hub\Editor\2022.3.22f1\Editor\Data",
    [string]$Ndk = "$env:USERPROFILE\AppData\Local\Android\Sdk\ndk\28.2.13676358",
    [string]$Python = "$PSScriptRoot\.venv\Scripts\python.exe",
    [string]$Eglantine = "$env:USERPROFILE\Downloads\eglantine-windows-x86_64\eden-cli.exe",
    [switch]$RebuildShaders,
    [switch]$CheckOnly
)
$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    if ($CheckOnly) {
        & $Python -u tools/package.py --check-only
        if ($LASTEXITCODE) { throw 'SD verification failed' }
        return
    }
    New-Item -ItemType Directory -Force build | Out-Null
    $bundle = Get-Item -LiteralPath build/shaders/portable -ErrorAction SilentlyContinue
    $updated = Get-ChildItem switch2/render/Assets -File -Recurse |
        Where-Object { $_.Extension -in '.shader','.cginc','.cs' -and (!$bundle -or $_.LastWriteTimeUtc -gt $bundle.LastWriteTimeUtc) }
    if ($RebuildShaders -or !$bundle -or $updated) {
        $editor = Join-Path $Unity '../Unity.exe'
        if ($IsLinux) { $editor = Join-Path $Unity '../Unity' }
        & $editor -batchmode -nographics -quit -buildTarget Android -projectPath "$PWD/switch2/render" -executeMethod CompilePortShaders.Build -logFile "$PWD/build/shader.log" | Out-Null
        if ($LASTEXITCODE -or !(Test-Path build/shaders/portable)) {
            throw 'Shader build failed. See build/shader.log locally.'
        }
    }
    & ./tools/build-player.ps1 -Game $Game -Unity $Unity -Ndk $Ndk
    if ($LASTEXITCODE) { throw 'Player build failed' }
    & $Python -u tools/stage.py --game $Game --unity $Unity --ndk $Ndk
    if ($LASTEXITCODE) { throw 'Content staging failed' }
    & $Python -u tools/build-nro.py
    if ($LASTEXITCODE) { throw 'NRO build failed' }
    if (Test-Path -LiteralPath $Eglantine -PathType Leaf) {
        & $Python -u tools/package.py --check-only
        if ($LASTEXITCODE) { throw 'SD verification failed' }
        try {
            & ./tools/test-eglantine.ps1 -Cli $Eglantine -Graphics
        } catch {
            Write-Warning "Eglantine check incomplete. Treat this local package as unverified. $_"
        }
        & ./tools/test-mic.ps1
        & ./tools/test-audio.ps1
        # The save test has no kaiHEN or GPU dependencies. Run it even
        # when the full Unity host cannot launch in this emulator.
        try {
            & ./tools/test-saves.ps1
        } catch {
            Write-Warning "Eglantine save check failed. Treat the save path as unverified. $_"
        }
    } else {
        Write-Warning 'Eglantine CLI unavailable. Emulator startup was not checked.'
    }
    & $Python -u tools/package.py
    if ($LASTEXITCODE) { throw 'SD verification or packaging failed' }
} finally {
    Pop-Location
}
