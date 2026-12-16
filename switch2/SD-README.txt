Lethal Company / Switch 2 homebrew / experimental 0.1.11

Local build from the supplied Steam files. Keep this copy private.
This build adds stereo output, local mic input and weather-driven fog.
The startup log now samples rendering and file reads for two minutes.
Eglantine can test the save routines separately. Full startup requires
the kaiHEN loader on a Switch 2.

Installation
  From 0.1.10, replace only LethalCompany.nro. This release increases
  memory available for the ship scene. For older builds install the
  full 0.1.11 package. Keep all existing saves and preferences.

  Copy the switch folder to the root of your SD card. Keep every file
  together in /switch/LethalCompany/. The NRO alone cannot run the game.
  Start LethalCompany.nro in full application mode using a Switch 2
  homebrew environment with libounce and kaiHEN loader support.
  Keep a backup of your saves before replacing any existing installation.

Startup
  The screen shows the current step and total elapsed time. The moving
  light shows that the loader is updating. A step can stay active while
  Unity is busy or waiting. After 30 seconds on one step, a second timer
  shows the time spent there. The loader closes its display layer before
  Unity opens EGL. During the initial blue camera clear, the game can
  draw the loader behind the UI. The last frame may remain still while
  Unity reads the next scene. The time on that frame does not advance
  until another frame is drawn.

  If you see "Unity startup failed", press A to exit. Check debug.log
  for the Unity error above the [fatal] line. If the menu is still
  missing after about two minutes, note the last visible step and check
  debug.log from the last 0.1.11 boot line onward. For display problems,
  also check graphics.log from the same folder before relaunching.
  The driver log starts fresh at each launch and can be empty.
  Two minutes is a diagnostic interval. No normal boot time has been
  established yet.

Sound and microphone
  Check the master volume, menu sounds, footsteps and the ship ambience.
  In Settings, enable the microphone and check that the meter moves when
  you speak. Apply the change. The game honors a previously saved mute.
  Select the input device to retry if the system microphone is unavailable.
  The settings meter listens while enabled. During gameplay, use voice
  activation or hold the left stick button in push-to-talk mode.
  The mic supplies local sound levels for gameplay. No voice is stored
  or sent to other players. Steam and remote multiplayer remain disabled.

Atmosphere
  Land on a moon and check distant terrain, low areas and indoor haze.
  Weather and time of day affect visibility. Ship interiors have a longer
  clear range. This is a lightweight approximation of the HDRP effects.
  The renderer targets 720p and 30 fps. Check the visor and menu colors
  as well as the moon. Cancel any prompt to delete saves.

Controls
  Sticks move and look. Buttons follow the physical XInput layout.
  A prompt for Xbox A means the lower face button (Switch B).
  Xbox B means Switch A, Xbox X means Switch Y, Xbox Y means Switch X.
  In the ship terminal, press Switch Y for the system keyboard and
  confirm to submit a command. Plus exits the terminal.

Diagnostics
  Read /switch/LethalCompany/debug.log after a failed start. Look for
  [fatal], [boot], [loader], [timing], [player] and Unity exceptions.
  For audio, check [fmod], [sound] and [mic]. For weather, look for
  [atmosphere]. No microphone samples are written to the log.
  The shader and link counters show returned calls over entered calls.
  A rendered frame message records a return from the engine.
  It cannot confirm a visible scene. Logs can include user-entered
  text. Review before sharing.
  Do not mix installed libraries, metadata or assets between builds.

The ARM64 host uses code adapted from githubuser77777/abreloaded_nx2
at 6fc02cfccd332c8ce18cd9d0f00aff0f3e213cc6. See licenses for notices.
The loader license only covers the stated code. Game content and Unity
runtime files retain their respective ownership.
