using System.Runtime.InteropServices;
using UnityEngine;
using UnityEngine.InputSystem;
using UnityEngine.InputSystem.LowLevel;
using UnityEngine.Rendering;

// Native input is sampled on Unity's own input update to avoid a second event thread.
internal static class Switch2Player
{
    [StructLayout(LayoutKind.Sequential)]
    private struct Controller {
        public uint buttons;
        public float lx, ly, rx, ry;
    }

    [DllImport("lcbridge", EntryPoint="lc_read_pad")]
    private static extern int ReadPad(out Controller state);

    [DllImport("lcbridge", EntryPoint="lc_terminal")]
    private static extern int EnterCommand([Out] byte[] buffer, int size, int limit);

    internal static string TerminalCommand(int limit)
    {
        if (limit < 1 || pad == null || !pad.buttonWest.wasPressedThisFrame) return null;
        byte[] buffer = new byte[1024];
        int length = EnterCommand(buffer, buffer.Length, Mathf.Min(255, limit));
        if (length <= 0 || length >= buffer.Length) return null;
        string command = System.Text.Encoding.UTF8.GetString(buffer, 0, length).Trim();
        return command.Length > 0 && command.Length <= limit ? command : null;
    }

    private static Gamepad pad;
    private static bool installed;
    private static Controller last;
    private static bool haveState;

    internal static void Install()
    {
        if (installed) return;
        installed = true;
        GraphicsSettings.defaultRenderPipeline = null;
        QualitySettings.renderPipeline = null;
        QualitySettings.vSyncCount = 0;
        Application.targetFrameRate = 30;
        Screen.SetResolution(1280, 720, true);
        InputSystem.onBeforeUpdate += UpdatePad;
        Atmosphere.Install();
        Debug.Log("[Switch2] LAN mode, built-in rendering, controller bridge active");
    }

    private static void UpdatePad()
    {
        if ((InputState.currentUpdateType & InputUpdateType.Dynamic) == 0) return;
        SwitchAudio.Update();
        if (pad == null || !pad.added) {
            pad = InputSystem.AddDevice<Gamepad>();
            haveState = false;
        }
        if (ReadPad(out Controller p) == 0) p = default;
        if (haveState && p.buttons == last.buttons && p.lx == last.lx && p.ly == last.ly &&
            p.rx == last.rx && p.ry == last.ry) return;
        last = p; haveState = true;
        GamepadState state = new GamepadState {
            leftStick = new Vector2(p.lx,p.ly), rightStick = new Vector2(p.rx,p.ry),
            leftTrigger = (p.buttons & 256) == 0 ? 0 : 1,
            rightTrigger = (p.buttons & 512) == 0 ? 0 : 1
        };
        for (int i=0; i<map.Length; ++i)
            if (i != 8 && i != 9 && (p.buttons & (1u<<i)) != 0)
                state = state.WithButton(map[i]);
        InputSystem.QueueStateEvent(pad, state);
    }

    // Match physical positions to the game's XInput layout.
    private static readonly GamepadButton[] map = {
        GamepadButton.East, GamepadButton.South, GamepadButton.North, GamepadButton.West,
        GamepadButton.LeftStick, GamepadButton.RightStick, GamepadButton.LeftShoulder, GamepadButton.RightShoulder,
        default, default, GamepadButton.Start, GamepadButton.Select,
        GamepadButton.DpadLeft, GamepadButton.DpadUp, GamepadButton.DpadRight, GamepadButton.DpadDown
    };
}
