using UnityEngine;
using UnityEngine.InputSystem;
using System.Runtime.InteropServices;

internal static class SwitchAudio
{
    [DllImport("lcbridge", EntryPoint="lc_mic_level")]
    private static extern float ReadLevel(int enable);

    private static int meters;
    private static bool requested, failed;
    internal static bool CanMakeNoise { get; private set; }
    internal static bool Talking { get; private set; }
    internal static float Level { get; private set; }
    internal static string MicLabel => failed ? "Input unavailable\nSelect to retry" : "Input device\nSystem microphone";

    internal static void MeterOpened() { ++meters; }
    internal static void MeterClosed() { meters = Mathf.Max(0, meters - 1); }
    internal static void Retry()
    {
        if (requested) ReadLevel(0);
        Level = 0f;
        failed = requested = false;
    }

    internal static void Update()
    {
        var menu = IngamePlayerSettings.Instance;
        var player = GameNetworkManager.Instance ? GameNetworkManager.Instance.localPlayerController : null;
        bool preview = meters > 0;
        var opts = menu ? (preview ? menu.unsavedSettings : menu.settings) : null;
        bool live = player && !player.isPlayerDead && StartOfRound.Instance;
        bool enabled = opts != null && opts.micEnabled && Application.isFocused;
        bool ptt = enabled && opts.pushToTalk;
        bool held = live && ptt && ((Gamepad.current != null && Gamepad.current.leftStickButton.isPressed)
            || player.speakingToWalkieTalkie || InputSystem.actions?.FindAction("VoiceButton")?.IsPressed() == true);
        bool capture = enabled && (preview || (live && (!ptt || held)));
        float signal = capture || requested ? ReadLevel(capture ? 1 : 0) : 0;
        requested = capture;
        if (failed != (signal < 0)) {
            failed = signal < 0;
            if (menu && preview) menu.RefreshAndDisplayCurrentMicrophone(false);
        }
        Level = capture && !failed ? Mathf.Max(signal, Level - Time.unscaledDeltaTime * .6f) : 0;
        CanMakeNoise = live && enabled && !preview && !failed;
        Talking = CanMakeNoise && held;
    }
}
