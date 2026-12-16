#Requires -Version 7.0
$ErrorActionPreference='Stop'
Push-Location (Join-Path $PSScriptRoot '..')
try {
    New-Item -ItemType Directory -Force .\build\tests | Out-Null
    & clang -std=c11 -pthread -O2 -Wall -Wextra -Werror -Iswitch2/player/source tests/verify_stream.c switch2/player/source/verify_stream.c -o build/tests/verify-stream.exe
    if ($LASTEXITCODE) {throw 'Could not compile streaming tests'}
    & .\build\tests\verify-stream.exe
    if ($LASTEXITCODE) {throw 'Verification stream test failed'}
} finally { Pop-Location }
