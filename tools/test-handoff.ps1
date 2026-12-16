#Requires -Version 7.0
$ErrorActionPreference='Stop'
Push-Location (Join-Path $PSScriptRoot '..')
try {
    New-Item -ItemType Directory -Force .\build\tests | Out-Null
    & clang -std=c11 -O2 -Wall -Wextra -Werror -Itests/loader-stubs -Iswitch2/player/source tests/handoff.c -o build/tests/handoff.exe
    if ($LASTEXITCODE) {throw 'Could not compile display handoff test'}
    foreach ($case in 0..4) {
        & .\build\tests\handoff.exe $case
        if ($LASTEXITCODE) {throw "Display handoff $case failed"}
    }
} finally { Pop-Location }
