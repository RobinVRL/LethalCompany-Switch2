#Requires -Version 7.0
$ErrorActionPreference='Stop'
Push-Location (Join-Path $PSScriptRoot '..')
try {
    New-Item -ItemType Directory -Force .\build\tests | Out-Null
    & ffmpeg -v error -nostdin -y -i switch2/icon.png -f rawvideo -pix_fmt rgba build/tests/icon.rgba
    if ($LASTEXITCODE) {throw 'Could not decode test icon'}
    & clang -std=c11 -O2 -Wall -Wextra -Werror -Iswitch2/player/source tests/loading.c switch2/player/source/loading_view.c -o build/tests/loading.exe
    if ($LASTEXITCODE) {throw 'Could not compile loading screen test'}
    & .\build\tests\loading.exe build/tests/icon.rgba build/tests/loading.rgba
    if ($LASTEXITCODE) {throw 'Loading screen test failed'}
    & ffmpeg -v error -nostdin -y -f rawvideo -pixel_format rgba -video_size 1280x720 -i build/tests/loading.rgba -frames:v 1 -update 1 build/tests/loading.png
    if ($LASTEXITCODE) {throw 'Could not encode test screenshot'}
} finally { Pop-Location }
