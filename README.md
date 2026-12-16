# Lethal Company for Switch 2

Experimental homebrew port, source snapshot 0.1.11. This repository contains the native host, controller and audio bridges, lightweight atmospheric rendering, build scripts and regression tests. It excludes the game, its decompiled source, artwork, native libraries, tools installed by third parties and packaged builds. Bring your own local Steam installation.

## Setup guide

This guide assumes you can already open a Switch 2 homebrew menu in **full application mode** with libounce and kaiHEN loader support. The game runs from the SD card. The Windows build scripts prepare files on your PC. You copy those files to the card yourself.

- **First install or version older than 0.1.10** — start with step 1.
- **Working 0.1.10 or 0.1.11 install** — skip to step 2, then follow the launcher update in step 3.

### 1. Prepare the game on your PC

Install Lethal Company through Steam, clone this repository and follow [Build on Windows](#build-on-windows). The build takes your local game files, prepares the Unity data and compiles the game code and launcher. This checkout builds version 0.1.11.

From the repository root, run `./build-switch2.ps1 -CheckOnly` in PowerShell to check the files on your PC. Then open `build\sd\switch\` in File Explorer. You should see a folder named `LethalCompany`. Keep this folder on your PC as a backup.

### 2. Open the SD card and back up any existing install

1. Close the game, fully power off the console and connect the card to your PC using a compatible reader.
2. In File Explorer, open **This PC** and select the card. The first folder you see is the card's root. For example, if Windows assigns the card drive E, the root is `E:\`.
3. Open `switch` at the root, or create it if it's missing. If there's already a `LethalCompany` folder, copy it to a separate backup folder on your PC before changing anything. Keep your saves and preferences backed up too.

### 3. Copy the files

**For a fresh install**, copy the entire `LethalCompany` folder from `build\sd\switch\` into the card's `switch` folder. If replacing an older install, move the old folder off the card first so files from different builds don't get mixed together. Try the included launcher first.

**For the 0.1.12 update**, download `LethalCompany.nro` under **Assets** on the [release page](https://github.com/RobinVRL/LethalCompany-Switch2/releases/tag/v0.1.12). Open the existing `switch\LethalCompany` folder on the card and paste the downloaded file there. Choose **Replace the file in the destination**. Leave every other file in place. If Windows doesn't ask to replace anything, check the folder and make sure the download wasn't renamed to `LethalCompany (1).nro`.

### 4. Check the card before ejecting it

With drive E as an example, the launcher should be at `E:\switch\LethalCompany\LethalCompany.nro`. Open that folder and compare it with this layout.

~~~text
E:\switch\LethalCompany\
    LethalCompany.nro       Launcher selected in the homebrew menu
    libmain.so              Unity startup code
    libunity.so             Unity engine
    libil2cpp.so            Compiled game code
    assets\bin\Data\        Game scenes, textures and other Unity data
    il2cpp\Metadata\        Metadata used by the compiled code
    il2cpp\Resources\       Runtime resources
    licenses\               Third-party notices
    README.txt              Build instructions and notes
    SHA256SUMS              Checksums from the original build
~~~

If you see `switch\switch\` or `LethalCompany\LethalCompany\`, move the inner folder up one level. The launcher looks for its files at fixed paths. The release download alone won't populate those folders.

### 5. Launch on Switch 2

1. Safely eject the card in Windows, put it back in the powered-off console and start your homebrew environment.
2. Open your homebrew menu in **full application mode** and select **Lethal Company**. If you see “Launch Lethal Company in full application mode”, exit and reopen the menu using your environment's application launch option. Applet mode won't work.
3. Watch the startup screen. The launcher checks the libraries, metadata and scene files against the hashes it expects, then loads the libraries and starts Unity. The timer can pause while Unity loads a scene. Reaching the main menu confirms startup. Remote multiplayer is unavailable.

### Troubleshooting startup

- **File verification fails after updating.** Restore the original NRO from your backup and try again. A locally compiled library can differ from the one the release launcher expects. If the original works, keep that launcher with its matching files. Editing `SHA256SUMS` won't change the launcher's built-in checks.
- **The menu hasn't appeared after about two minutes.** Note the last startup step. Open `/switch/LethalCompany/debug.log` on the card and look for errors above `[fatal]` in the latest boot.
- **The screen looks wrong.** Save `graphics.log` from the same folder before relaunching. It resets at startup. Review logs for personal information before sharing them.

## Status

0.1.10 reached the LAN menu and sent non-silent PCM to the console audio device. Loading the ship exhausted an aligned memory pool. The 0.1.11 allocator passed a replay with 20 pools and five smaller mappings.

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
