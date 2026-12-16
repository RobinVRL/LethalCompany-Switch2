#Requires -Version 7.0
$ErrorActionPreference='Stop'
Push-Location (Join-Path $PSScriptRoot '..')
try {
    New-Item -ItemType Directory -Force .\build\tests | Out-Null
    & clang -std=c11 -O2 -Wall -Wextra -Werror -Iswitch2/player/source tests/microphone.c -o build/tests/microphone.exe
    if ($LASTEXITCODE) {throw 'Mic test compilation failed'}
    & .\build\tests\microphone.exe
    if ($LASTEXITCODE) {throw 'Mic test failed'}
} finally { Pop-Location }
