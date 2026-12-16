# Lethal Company for Switch 2

Experimental homebrew port, source snapshot 0.1.11. This repository contains the native host, controller and audio bridges, lightweight atmospheric rendering, build scripts and regression tests. It excludes the game, its decompiled source, artwork, native libraries, tools installed by third parties and packaged builds. Bring your own local Steam installation.

## Setup guide

### 1. Start with `LethalCompany.nro`

Open **Downloads** on your PC and find `LethalCompany.nro` from the [0.1.12 release](https://github.com/RobinVRL/LethalCompany-Switch2/releases/tag/v0.1.12). Leave it as a single file. There's nothing to extract.

**Can I play with just this file?** No. The NRO starts the game and checks for files on the SD card. It can't install or convert the Steam game. Uploading the NRO by itself will leave the launcher missing `libunity.so` and other required files.

### 2. Prepare the missing files on Windows or Linux

1. Install Lethal Company through Steam. In your Steam library, right-click the game and choose **Manage → Browse local files**. Keep this path handy for the build. The Windows game folder can't be copied directly to the console.
2. The only preparation method currently available requires development tools. If you only want a ready-to-run download, **stop here**. This release doesn't include a standalone installer.
3. To continue, open the [repository](https://github.com/RobinVRL/LethalCompany-Switch2), choose **Code → Download ZIP** and extract it. You don't need Git or GitHub Desktop. In the extracted folder, follow [Build on Linux](#build-on-linux) or [Build on Windows](#build-on-windows). Return here after the build finishes.
4. Open `build/sd/switch` in the extracted folder. Copy the newly created `LethalCompany` folder to your Downloads folder. Keep the original in `build/sd/switch` as a backup.
5. **On Linux**, keep the locally built launcher for first launch. The release NRO can reject files compiled on another system. **On Windows**, copy the downloaded `LethalCompany.nro` from step 1 into the local copy of `LethalCompany`. Choose **Replace the file in the destination**. This pairs the 0.1.12 launcher with your locally prepared files. Keep the other files unchanged.

### 3. Connect to the Switch 2 over FTP

You'll need a working Switch 2 homebrew environment with full application mode, libounce and kaiHEN loader support, plus an FTP server on the console and an FTP client on your PC.

1. Connect your PC and Switch 2 to the same trusted local network. Leave the SD card in the console.
2. Start the FTP server on your Switch 2. Note the IP address and port it displays. For example, if it shows `192.168.1.42:5000`, the host is `192.168.1.42` and the port is `5000`. Use the values on your own screen.
3. Open your FTP client on the PC. Select FTP, enter the host and port separately, and use the login settings configured on the console. Connect and keep the server running throughout the upload.
4. Find the **remote** side of the client. This shows the console's files. If the server lists several drives, open the SD card (often labeled `sdmc`). If you already see the card's folders, you're there.

### 4. Upload the game folder

1. On the **remote** side, open `switch` at the SD card root. Create it there if it's missing.
2. On the **local** side, open your Downloads folder so you can see the `LethalCompany` folder. Set the transfer type to **Binary** so the client preserves file contents.
3. Drag the entire local `LethalCompany` folder into the remote `switch` folder. Keep both devices awake until the queue is empty. Check the failed transfers list and retry any failures before disconnecting.

### 5. Verify the upload

Refresh the remote folder listing. Open `LethalCompany` and compare the files and their sizes with the local copy. The launcher should be at `/switch/LethalCompany/LethalCompany.nro` relative to the SD card root.

~~~text
/switch/LethalCompany/
    LethalCompany.nro       Launcher selected in the homebrew menu
    libmain.so              Unity startup code
    libunity.so             Unity engine
    libil2cpp.so            Compiled game code
    assets/bin/Data/        Game scenes, textures and other Unity data
    il2cpp/Metadata/        Metadata used by the compiled code
    il2cpp/Resources/       Runtime resources
    licenses/               Third-party notices
    README.txt              Build instructions and notes
    SHA256SUMS              Checksums from the original build
~~~

If you see `switch/switch/` or `LethalCompany/LethalCompany/`, move the inner folder up one level. The launcher looks for its files at fixed paths. The release download alone won't populate those folders.

### 6. Launch on Switch 2

1. Disconnect the FTP client, stop the FTP server on the console and return to the homebrew menu.
2. Open your homebrew menu in **full application mode** and select **Lethal Company**. If you see “Launch Lethal Company in full application mode”, exit and reopen the menu using your environment's application launch option. Applet mode won't work.
3. Watch the startup screen. The launcher checks the libraries, metadata and scene files against the hashes it expects, then loads the libraries and starts Unity. The timer can pause while Unity loads a scene. Reaching the main menu confirms startup. Remote multiplayer is unavailable.

### Troubleshooting startup

- **File verification fails on first launch.** Check the remote layout and retry any failed transfers. If the files match your Downloads folder copy, upload the original `build/sd/switch/LethalCompany/LethalCompany.nro` over FTP and retry step 6. A locally compiled library can differ from the one the release launcher expects. If the original works, keep that launcher with its matching files. Editing `SHA256SUMS` won't change the launcher's built-in checks.
- **The menu hasn't appeared after about two minutes.** Note the last startup step. Reconnect over FTP, download `/switch/LethalCompany/debug.log` and look for errors above `[fatal]` in the latest boot.
- **The screen looks wrong.** Download `graphics.log` over FTP from the same folder before relaunching. It resets at startup. Review logs for personal information before sharing them.

## Status

0.1.10 reached the LAN menu and sent non-silent PCM to the console audio device. Loading the ship exhausted an aligned memory pool. The 0.1.11 allocator passed a replay with 20 pools and five smaller mappings.

Hosting is limited to the same console. Microphone levels drive the settings meter and local noise detection. Remote multiplayer and voice transmission are unavailable. The GLES shaders approximate HDRP lighting and fog.

## Build on Linux

Experimental x86-64 Linux host support produces a Switch 2 build. Full compilation and console startup remain unverified.

Install Bash, PowerShell 7 (`pwsh`), Python 3.12 with venv, the .NET 8 SDK, activated Unity 2022.3.22f1 with Android Build Support and OpenJDK, Android NDK 28.2.13676358 and devkitPro with devkitA64, libounce, kaiHEN, OunceVK/EGL, SDL2, libpng and zlib. Supply your own `switch2/icon.jpg` (256 × 256) and `switch2/icon.png` (254 × 245).

Open a terminal in the extracted source folder. Replace the example Steam path with the folder from step 2. Keep the quotes around paths with spaces.

~~~bash
python3.12 -m venv .venv
.venv/bin/python -m pip install -r requirements.txt
bash build-linux.sh "$HOME/.local/share/Steam/steamapps/common/Lethal Company"
~~~

The script checks prerequisites, extracts and patches managed source on the first run, then builds shaders, libraries and a matching launcher. It reuses an existing `src` folder. If extraction failed, start from a fresh source folder. Keep generated game files private.

For custom paths, adjust these defaults before running the script.

~~~bash
export UNITY_DATA="$HOME/Unity/Hub/Editor/2022.3.22f1/Editor/Data"
export ANDROID_NDK_ROOT="$HOME/Android/Sdk/ndk/28.2.13676358"
export JAVA_HOME="$UNITY_DATA/PlaybackEngines/AndroidPlayer/OpenJDK"
export DEVKITPRO=/opt/devkitpro
~~~

## Build on Windows

Use PowerShell 7, Python 3.12, .NET 8, Visual Studio 2022 Build Tools with Roslyn, an activated Unity 2022.3.22f1 editor with Android Build Support, Android NDK 28.2.13676358 and Android Studio's JBR. The native build expects devkitPro with devkitA64, libounce, kaiHEN, OunceVK/EGL, SDL2, libpng and zlib. See the paths in [build-switch2.ps1](build-switch2.ps1) and [build-nro.py](tools/build-nro.py).

Provide your own local artwork as `switch2/icon.jpg` (256 × 256 JPEG) and `switch2/icon.png` (254 × 245 PNG). Both are ignored by Git.

~~~powershell
python -m venv .venv
./.venv/Scripts/python.exe -m pip install -r requirements.txt
./build.ps1 -Target Managed -Switch2Player -Decompile
./build-switch2.ps1 -RebuildShaders
~~~

For a non-default Steam library, pass the same -Game directory to both scripts. Use -Decompile only on a fresh checkout or newly extracted source folder. It downloads a hash-checked ILSpy CLI package, extracts the two assemblies locally into src and applies [port-only edits](tools/port-edits.json). The edits require matching file hashes. A different game version may require updating the recipe. The tested Steam data uses Unity 2022.3.62f2.

The build creates a private SD layout under build/sd and an archive under build. These outputs contain game data. Keep them local. Run build-switch2.ps1 -CheckOnly to audit an existing stage. The console requires full application mode with libounce and kaiHEN loader support.

## Tests and source boundaries

Run tools/test-arena.ps1, tools/test-mic.ps1, tools/test-handoff.ps1 and tools/test-stream.ps1 with Windows Clang. For desktop GLES checks use tools/test-egl-desktop.ps1 after staging. Pass -Eglantine with the path to eden-cli.exe for emulator tests. The isolated audio test uses a synthetic signal. The memory test verifies reservation bookkeeping without filling every page.

The [native host](switch2/player/source) is adapted from [abreloaded_nx2](https://github.com/githubuser77777/abreloaded_nx2/tree/6fc02cfccd332c8ce18cd9d0f00aff0f3e213cc6). Its [MIT notice](switch2/player/LICENSE) applies to that code. This project is unofficial. Game and Unity files remain under their owners' terms.

Git ignores new files by default. Explicitly stage only reviewed source paths. Keep local game files, generated code, builds, saves, credentials and logs outside commits.
