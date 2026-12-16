using UnityEngine;
using UnityEngine.Rendering;
using UnityEngine.SceneManagement;
using HD = UnityEngine.Rendering.HighDefinition;

// Reuse the running level's HDRP authoring data with the built-in renderer.
// A small fixed number of ray/box intersections keeps this off the CPU per pixel.
internal static class Atmosphere
{
    const int Count = 3;
    static HD.LocalVolumetricFog[] fogs;
    static Volume[] volumes;
    static readonly HD.LocalVolumetricFog[] selected = new HD.LocalVolumetricFog[Count];
    static readonly float[] scores = new float[Count];
    static readonly int[] box = new int[Count], size = new int[Count], tint = new int[Count];
    static int haze, height, sun, light;
    static float rescan;
    static bool warned, active;
    static int lastMode = -100;
    static Camera skyCamera;
    static Color savedColor;
    static CameraClearFlags savedFlags;

    internal static void Install()
    {
        haze = Shader.PropertyToID("_LCHaze");
        height = Shader.PropertyToID("_LCHeight");
        sun = Shader.PropertyToID("_LCSun");
        light = Shader.PropertyToID("_LCLight");
        for (int i=0; i<Count; i++) {
            box[i] = Shader.PropertyToID("_LCBox"+i);
            size[i] = Shader.PropertyToID("_LCSize"+i);
            tint[i] = Shader.PropertyToID("_LCTint"+i);
        }
        SceneManager.sceneLoaded += (scene,mode) => rescan = 0;
        SceneManager.sceneUnloaded += scene => rescan = 0;
        Camera.onPreRender += Render;
    }

    static void Clear()
    {
        if (!active) return;
        Shader.SetGlobalVector(haze, Vector4.zero);
        Shader.SetGlobalVector(light, Vector4.zero);
        active=false;
    }

    static void RestoreSky()
    {
        if (skyCamera) {
            skyCamera.clearFlags = savedFlags;
            skyCamera.backgroundColor = savedColor;
        }
        skyCamera = null;
    }

    static void Render(Camera cam)
    {
        try {
            var round = StartOfRound.Instance;
            if (warned || !round || round.inShipPhase) {
                Clear();
                RestoreSky();
                return;
            }
            if (cam.orthographic || cam.cameraType != CameraType.Game ||
                (round.activeCamera && cam != round.activeCamera)) {
                Clear();
                return;
            }
            if (cam != skyCamera) RestoreSky();
            if (fogs == null || Time.unscaledTime >= rescan) {
                rescan = Time.unscaledTime + 4f;
                fogs = Object.FindObjectsOfType<HD.LocalVolumetricFog>(true);
                volumes = Object.FindObjectsOfType<Volume>(true);
            }
            var player = GameNetworkManager.Instance ? GameNetworkManager.Instance.localPlayerController : null;
            if (player && player.isPlayerDead && player.spectatedPlayerScript)
                player=player.spectatedPlayerScript;
            bool inside = player && player.isInsideFactory;
            bool ship = !inside && player && player.isInHangarShipRoom;
            Draw(cam,inside,ship,TimeOfDay.Instance);
        } catch (System.Exception ex) {
            warned=true;
            Clear();
            RestoreSky();
            Debug.LogWarning("[atmosphere] disabled after "+ex);
        }
    }

    static void Draw(Camera cam,bool inside,bool ship,TimeOfDay day)
    {
        var weather = day ? day.currentLevelWeather : LevelWeatherType.None;
        float time = day && day.currentDayTimeStarted ? Mathf.Clamp01(day.normalizedTimeOfDay) : .35f;
        float dark = Mathf.SmoothStep(0,1,Mathf.InverseLerp(.63f,.87f,time));
        float dusk = Mathf.Clamp01(1f-Mathf.Abs(time-.66f)*7f);
        Color horizon = Color.Lerp(new Color(.46f,.55f,.63f),new Color(.82f,.42f,.23f),dusk);
        float density = 1f/175f, baseY=0, falloff=.025f;
        if (!inside) {
            float best=float.MinValue;
            HD.Fog profile=null;
            float weight=0;
            foreach (var v in volumes) {
                if (!v || !v.isActiveAndEnabled || !v.isGlobal || v.weight<=0 || v.priority<best) continue;
                var p = v.HasInstantiatedProfile() ? v.profile : v.sharedProfile;
                if (!p || !p.TryGet<HD.Fog>(out var f) || !f.active || !f.enabled.value) continue;
                profile=f; best=v.priority; weight=Mathf.Clamp01(v.weight);
            }
            if (profile) {
                if (profile.meanFreePath.overrideState)
                    density=Mathf.Lerp(density,1/Mathf.Clamp(profile.meanFreePath.value,18f,650f),weight);
                if (profile.baseHeight.overrideState) baseY=profile.baseHeight.value;
                if (profile.maximumHeight.overrideState)
                    falloff=2f/Mathf.Clamp(profile.maximumHeight.value-baseY,12f,250f);
                if (profile.color.overrideState) horizon=Color.Lerp(horizon,profile.color.value,.55f*weight);
                if (profile.tint.overrideState) horizon=Color.Lerp(horizon,horizon*profile.tint.value,weight);
            }
            switch(weather) {
                case LevelWeatherType.Foggy:
                    if (day.foggyWeather) {
                        var p=day.foggyWeather.parameters;
                        density=Mathf.Max(density,1/Mathf.Clamp(p.meanFreePath,4f,180f));
                        horizon=Color.Lerp(horizon,p.albedo,.72f);
                    } else density=Mathf.Max(density,.046f);
                    break;
                case LevelWeatherType.DustClouds:
                    horizon=Color.Lerp(horizon,new Color(.68f,.40f,.20f),.65f); density+=.014f; break;
                case LevelWeatherType.Rainy:
                case LevelWeatherType.Flooded:
                    horizon=Color.Lerp(horizon,new Color(.26f,.33f,.37f),.55f); density+=.006f; break;
                case LevelWeatherType.Stormy:
                    horizon=Color.Lerp(horizon,new Color(.18f,.23f,.31f),.75f); density+=.012f; break;
                case LevelWeatherType.Eclipsed: dark=Mathf.Max(dark,.86f); density+=.008f; break;
            }
            horizon=Color.Lerp(horizon,new Color(.045f,.058f,.09f),dark);
        } else {
            horizon=new Color(.045f,.052f,.06f); density=.009f; dark=.86f;
            falloff=0;
        }
        horizon.r=Mathf.Clamp01(horizon.r); horizon.g=Mathf.Clamp01(horizon.g); horizon.b=Mathf.Clamp01(horizon.b);
        horizon.a=1;
        if (cam.clearFlags==CameraClearFlags.Skybox || cam.clearFlags==CameraClearFlags.SolidColor) {
            if (!skyCamera) { skyCamera=cam; savedColor=cam.backgroundColor; savedFlags=cam.clearFlags; }
            cam.clearFlags=CameraClearFlags.SolidColor;
            cam.backgroundColor=horizon;
        }
        Vector3 origin=cam.transform.position;
        Vector3 towardSun=day && day.sunDirect ? -day.sunDirect.transform.forward : Vector3.up;
        float scatter=inside || weather==LevelWeatherType.Stormy ? 0 : (1-dark)*.16f;
        active=true;
        Shader.SetGlobalVector(haze,new Vector4(horizon.r,horizon.g,horizon.b,density));
        Shader.SetGlobalVector(height,new Vector4(baseY,falloff,ship ? 8f : 1.5f,0));
        Shader.SetGlobalVector(sun,new Vector4(towardSun.x,towardSun.y,towardSun.z,scatter));
        Shader.SetGlobalVector(light,new Vector4(1f,ship ? 1 : 1-.64f*dark,inside ? .2f : 1-.83f*dark,0));

        // The Foggy weather box is already accounted for in the horizon.
        // Reject authored exclusion regions instead of treating them as emitters.
        for (int i=0;i<Count;i++) { selected[i]=null; scores[i]=0; }
        foreach(var f in fogs) {
            if (!f || !f.isActiveAndEnabled || (day && f==day.foggyWeather) ||
                f.name.Contains("Exclusion")) continue;
            var p=f.parameters;
            if (p.meanFreePath<=0 || p.size.sqrMagnitude<.01f) continue;
            Vector3 local=Quaternion.Inverse(f.transform.rotation)*(origin-f.transform.position);
            float distance=new Bounds(Vector3.zero,p.size).SqrDistance(local);
            if (distance>22500f || (inside && distance>900f)) continue;
            float score=1/(Mathf.Max(2,p.meanFreePath)*(1+.003f*distance));
            for(int i=0;i<Count;i++) if (score>scores[i]) {
                for(int j=Count-1;j>i;j--) { scores[j]=scores[j-1]; selected[j]=selected[j-1]; }
                scores[i]=score; selected[i]=f; break;
            }
        }
        int used=0;
        for(int i=0;i<Count;i++) {
            var f=selected[i];
            if (!f) { Shader.SetGlobalVector(box[i],Vector4.zero); continue; }
            var p=f.parameters;
            Vector3 v=f.transform.position-origin;
            Vector3 ext=p.size*.5f;
            Quaternion q=f.transform.rotation;
            ext=Abs(q*Vector3.right)*ext.x+Abs(q*Vector3.up)*ext.y+Abs(q*Vector3.forward)*ext.z;
            float extinction=(p.volumeMask ? .42f : .8f)/Mathf.Clamp(p.meanFreePath,2f,1000f);
            Color c=Color.Lerp(horizon,p.albedo*(1-.86f*dark),.45f);
            Shader.SetGlobalVector(box[i],new Vector4(v.x,v.y,v.z,extinction));
            Shader.SetGlobalVector(size[i],new Vector4(ext.x,ext.y,ext.z,0));
            Shader.SetGlobalVector(tint[i],new Vector4(c.r,c.g,c.b,0));
            used++;
        }
        int mode=(int)weather+10*(inside?1:ship?2:0)+used*100;
        if (mode!=lastMode) {
            lastMode=mode;
            Debug.Log($"[atmosphere] weather={weather} inside={inside} ship={ship} local={used} haze={density:F3}");
        }
    }

    static Vector3 Abs(Vector3 v) => new Vector3(Mathf.Abs(v.x),Mathf.Abs(v.y),Mathf.Abs(v.z));
}
