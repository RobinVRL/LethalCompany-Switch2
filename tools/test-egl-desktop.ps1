#Requires -Version 7.0
param([string]$Angle = 'C:\Program Files\Mozilla Firefox')
$ErrorActionPreference='Stop'
Push-Location (Join-Path $PSScriptRoot '..')
try {
    New-Item -ItemType Directory -Force .\build\tests | Out-Null
    & .\.venv\Scripts\python.exe .\tools\inspect-gles.py
    if ($LASTEXITCODE) { throw 'Could not extract GLES stages' }
    & clang -std=c11 -municode -O2 -Wall -Wextra -Werror -Itests/loader-stubs -Iswitch2/player/source -IC:/devkitPro/portlibs/switch2/include tests/egl_desktop.c -o build/tests/egl-desktop.exe
    if ($LASTEXITCODE) {throw 'Could not compile EGL test'}
    & .\build\tests\egl-desktop.exe "$Angle\libGLESv2.dll" "$Angle\libEGL.dll"
    if ($LASTEXITCODE) {throw "Desktop EGL test failed with $LASTEXITCODE"}
} finally { Pop-Location }
