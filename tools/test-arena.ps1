#Requires -Version 7.0
$ErrorActionPreference = 'Stop'
Push-Location (Join-Path $PSScriptRoot '..')
try {
    New-Item -ItemType Directory -Force -Path .\build\tests | Out-Null
    & clang -std=c11 -Wall -Wextra -Werror -O2 -Iswitch2/player/source tests/arena.c -o build/tests/arena.exe
    if ($LASTEXITCODE) { throw 'Could not compile the native arena tests' }
    & .\build\tests\arena.exe
    if ($LASTEXITCODE) { throw 'Arena test failed' }
} finally {
    Pop-Location
}
