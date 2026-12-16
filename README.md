# Lethal Company for Switch 2

Experimental homebrew port, source snapshot 0.1.11. This repository contains the native host, controller and audio bridges, lightweight atmospheric rendering, build scripts and regression tests. It excludes the game, its decompiled source, artwork, native libraries, tools installed by third parties and packaged builds. Bring your own local Steam installation.

## Status

0.1.10 reached the LAN menu and sent non-silent PCM to the console audio device. Loading the ship exhausted an aligned memory pool. The 0.1.11 allocator passed a replay with 20 pools and five smaller mappings. Full gameplay on this build and microphone capture on hardware still need verification. Eglantine lacks the kaiHEN service required to start the full player.

Hosting is limited to the same console. Microphone levels drive the settings meter and local noise detection. Remote multiplayer and voice transmission are unavailable. The GLES shaders approximate HDRP lighting and fog.

## Build on Windows

Use PowerShell 7, Python 3.12, .NET 8, Visual Studio 2022 Build Tools with Roslyn, an activated Unity 2022.3.22f1 editor with Android Build Support, Android NDK 28.2.13676358 and Android Studio's JBR. The native build expects devkitPro with devkitA64, libounce, kaiHEN, OunceVK/EGL, SDL2, libpng and zlib. See the paths in [build-switch2.ps1](build-switch2.ps1) and [build-nro.py](tools/build-nro.py).

Provide your own local artwork as `switch2/icon.jpg` (256 × 256 JPEG) and `switch2/icon.png` (254 × 245 PNG). Both are ignored by Git.

~~~powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
.\build.ps1 -Target Managed -Switch2Player -Decompile
.\build-switch2.ps1 -RebuildShaders
~~~

For a non-default Steam library, pass the same -Game directory to both scripts. Use -Decompile only on a fresh checkout. It downloads a hash-checked ILSpy CLI package, extracts the two assemblies locally into src and applies [port-only edits](tools/port-edits.json). The edits require matching file hashes. A different game version may require updating the recipe. The tested Steam data uses Unity 2022.3.62f2.

The build creates a private SD layout under build/sd and an archive under build. These outputs contain game data. Keep them local. Run build-switch2.ps1 -CheckOnly to audit an existing stage. The console requires full application mode with libounce and kaiHEN loader support.

## Tests and source boundaries

Run tools/test-arena.ps1, tools/test-mic.ps1, tools/test-handoff.ps1 and tools/test-stream.ps1 with Windows Clang. For desktop GLES checks use tools/test-egl-desktop.ps1 after staging. Pass -Eglantine with the path to eden-cli.exe for emulator tests. The isolated audio test uses a synthetic signal. The memory test verifies reservation bookkeeping without filling every page.

The [native host](switch2/player/source) is adapted from [abreloaded_nx2](https://github.com/githubuser77777/abreloaded_nx2/tree/6fc02cfccd332c8ce18cd9d0f00aff0f3e213cc6). Its [MIT notice](switch2/player/LICENSE) applies to that code. This project is unofficial. Game and Unity files remain under their owners' terms.

Git ignores new files by default. Explicitly stage only reviewed source paths. Keep local game files, generated code, builds, saves, credentials and logs outside commits.
