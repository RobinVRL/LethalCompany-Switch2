# Lethal Company for Switch 2

Experimental homebrew port, source snapshot 0.1.11. This repository contains the native host, controller and audio bridges, lightweight atmospheric rendering, build scripts and regression tests. It excludes the game, its decompiled source, artwork, native libraries, tools installed by third parties and packaged builds. Bring your own local Steam installation.

## Setup guide

### First installation on Switch 2

You'll copy a complete game folder to your SD card and launch it from the homebrew menu. You'll transfer the files over FTP without installing Git, GitHub Desktop or any development tools.

Before you start, you'll need a Switch 2 with a working homebrew menu that supports full application mode, libounce and the kaiHEN loader, an FTP server on the console, an FTP client on your PC, and a **full Switch 2 build prepared from your own Steam copy**.

**If you only have the Steam game and the release download**, you still need to prepare the game files. The 0.1.12 download contains only the launcher. It can't convert the Windows game or download the missing files. The current preparation method is documented under [Build on Windows](#build-on-windows). You can use **Code → Download ZIP** in your browser and extract the source instead of cloning the repository.

### 1. Find the game folder on your PC

If you have a full build ZIP, right-click it in File Explorer, choose **Extract All**, then open the extracted `switch` folder. If you just finished building the game, open `build\sd\switch` instead.

Open `LethalCompany`. You should see `LethalCompany.nro`, three `.so` files and the `assets` and `il2cpp` folders together. If you see only the NRO, you have an update. If you see `build-switch2.ps1`, you're looking at the source code. Neither is a complete game folder.

### 2. Connect to the Switch 2 over FTP

1. Connect your PC and Switch 2 to the same trusted local network. Leave the SD card in the console.
2. Start the FTP server on your Switch 2. Note the IP address and port it displays. For example, if it shows `192.168.1.42:5000`, the host is `192.168.1.42` and the port is `5000`. Use the values on your own screen.
3. Open your FTP client on the PC. Select FTP, enter the host and port separately, and use the login settings configured on the console. Connect and keep the server running throughout the upload.
4. Find the **remote** side of the client. This shows the console's files. If the server lists several drives, open the SD card (often labeled `sdmc`). If you already see the card's folders, you're there.

### 3. Upload the game folder

1. On the **remote** side, open `switch` at the SD card root. Create it there if it's missing.
2. On the **local** side, open the PC folder from step 1 so you can see the `LethalCompany` folder. Set the transfer type to **Binary** so the client preserves file contents.
3. Drag the entire local `LethalCompany` folder into the remote `switch` folder. Keep both devices awake until the queue is empty. Check the failed transfers list and retry any failures before disconnecting.

### 4. Verify the upload

Refresh the remote folder listing. Open `LethalCompany` and compare the files and their sizes with the local copy. The launcher should be at `/switch/LethalCompany/LethalCompany.nro` relative to the SD card root.

~~~text
/switch/LethalCompany/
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

1. Disconnect the FTP client, stop the FTP server on the console and return to the homebrew menu.
2. Open your homebrew menu in **full application mode** and select **Lethal Company**. If you see “Launch Lethal Company in full application mode”, exit and reopen the menu using your environment's application launch option. Applet mode won't work.
3. Watch the startup screen. The launcher checks the libraries, metadata and scene files against the hashes it expects, then loads the libraries and starts Unity. The timer can pause while Unity loads a scene. Reaching the main menu confirms startup. Remote multiplayer is unavailable.

### Optional update after your first launch

Once 0.1.10 or 0.1.11 is working, back up the game folder, saves and preferences. Download `LethalCompany.nro` under **Assets** on the [0.1.12 release page](https://github.com/RobinVRL/LethalCompany-Switch2/releases/tag/v0.1.12). Reconnect over FTP as in step 2. Open `/switch/LethalCompany/` on the remote side and upload only `LethalCompany.nro` in binary mode. Confirm the overwrite, check that the transfer succeeded, then follow step 5.

### Troubleshooting startup

- **File verification fails after updating.** Restore the original NRO from your backup and try again. A locally compiled library can differ from the one the release launcher expects. If the original works, keep that launcher with its matching files. Editing `SHA256SUMS` won't change the launcher's built-in checks.
- **The menu hasn't appeared after about two minutes.** Note the last startup step. Reconnect over FTP, download `/switch/LethalCompany/debug.log` and look for errors above `[fatal]` in the latest boot.
- **The screen looks wrong.** Download `graphics.log` over FTP from the same folder before relaunching. It resets at startup. Review logs for personal information before sharing them.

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

For a non-default Steam library, pass the same -Game directory to both scripts. Use -Decompile only on a fresh checkout or newly extracted source folder. It downloads a hash-checked ILSpy CLI package, extracts the two assemblies locally into src and applies [port-only edits](tools/port-edits.json). The edits require matching file hashes. A different game version may require updating the recipe. The tested Steam data uses Unity 2022.3.62f2.

The build creates a private SD layout under build/sd and an archive under build. These outputs contain game data. Keep them local. Run build-switch2.ps1 -CheckOnly to audit an existing stage. The console requires full application mode with libounce and kaiHEN loader support.

## Tests and source boundaries

Run tools/test-arena.ps1, tools/test-mic.ps1, tools/test-handoff.ps1 and tools/test-stream.ps1 with Windows Clang. For desktop GLES checks use tools/test-egl-desktop.ps1 after staging. Pass -Eglantine with the path to eden-cli.exe for emulator tests. The isolated audio test uses a synthetic signal. The memory test verifies reservation bookkeeping without filling every page.

The [native host](switch2/player/source) is adapted from [abreloaded_nx2](https://github.com/githubuser77777/abreloaded_nx2/tree/6fc02cfccd332c8ce18cd9d0f00aff0f3e213cc6). Its [MIT notice](switch2/player/LICENSE) applies to that code. This project is unofficial. Game and Unity files remain under their owners' terms.

Git ignores new files by default. Explicitly stage only reviewed source paths. Keep local game files, generated code, builds, saves, credentials and logs outside commits.
