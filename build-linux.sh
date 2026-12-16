#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
if [[ $# -ne 1 || ! -d $1 ]]; then
    echo 'Usage: bash build-linux.sh "/path/to/Lethal Company"' >&2
    exit 2
fi
game=$(realpath "$1")
unity=${UNITY_DATA:-"$HOME/Unity/Hub/Editor/2022.3.22f1/Editor/Data"}
ndk=${ANDROID_NDK_ROOT:-"$HOME/Android/Sdk/ndk/28.2.13676358"}
export DEVKITPRO=${DEVKITPRO:-/opt/devkitpro}
export JAVA_HOME=${JAVA_HOME:-"$unity/PlaybackEngines/AndroidPlayer/OpenJDK"}
export PATH="$DEVKITPRO/tools/bin:$DEVKITPRO/devkitA64/bin:$PATH"
missing=0
for tool in pwsh dotnet .venv/bin/python "$unity/../Unity" "$unity/il2cpp/build/deploy/il2cpp" \
    "$ndk/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-nm" "$JAVA_HOME/bin/java" \
    "$DEVKITPRO/devkitA64/bin/aarch64-none-elf-gcc" "$DEVKITPRO/devkitA64/bin/aarch64-none-elf-g++" \
    "$DEVKITPRO/tools/bin/nacptool" "$DEVKITPRO/tools/bin/elf2nro"; do
    if ! command -v "$tool" >/dev/null; then echo "Missing executable: $tool" >&2; missing=1; fi
done
for file in "$game/Lethal Company_Data/Managed/Assembly-CSharp.dll" "$DEVKITPRO/libounce/switch.specs" \
    switch2/icon.jpg switch2/icon.png; do
    if [[ ! -f $file ]]; then echo "Missing file: $file" >&2; missing=1; fi
done
if ((missing)); then exit 1; fi
args=(-Game "$game" -Unity "$unity")
if [[ ! -e src ]]; then
    pwsh -NoProfile -File ./build.ps1 -Target Managed -Switch2Player -Decompile "${args[@]}"
fi
pwsh -NoProfile -File ./build-switch2.ps1 "${args[@]}" -Ndk "$ndk" -Python "$PWD/.venv/bin/python"
