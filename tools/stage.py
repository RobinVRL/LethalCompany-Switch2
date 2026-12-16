"""Stage local user data only. The player and NRO must be built against the same content."""
import argparse
import os
import collections
import hashlib
from functools import lru_cache
from struct import unpack_from
from pathlib import Path
import re
from shutil import copyfile
import subprocess

import UnityPy
from UnityPy.helpers.Tpk import get_typetree_node
from UnityPy.helpers.UnityVersion import UnityVersion

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build"
TARGET = BUILD / "sd" / "switch" / "LethalCompany"
PORT = TARGET / "assets" / "bin" / "Data"
MOBILE = BUILD / "mobile"
DEFAULT_UNITY = Path("C:/Program Files/Unity/Hub/Editor/2022.3.22f1/Editor/Data")

# Release type hashes from a 2022.3.22f1 player build with one Terrain in
# level0. The other two records live in globalgamemanagers. These are the
# only built-in layouts that differ in the supplied 2022.3.62f2 content.
TARGET_HASHES = {
    129: bytes.fromhex("1e94537a5e618f47ed223ab3fe4f9e6e"),  # PlayerSettings
    141: bytes.fromhex("e111dc0cee077748b98b40afc006bc0f"),  # BuildSettings
    218: bytes.fromhex("4cc13b91d07e92c1738fcd0b4ffbeb04"),  # Terrain
}


def player_version(library):
    versions = set(re.findall(rb"2022\.3\.\d+f\d+", library.read_bytes()))
    if len(versions) != 1:
        raise ValueError(f"Cannot determine Unity 2022.3 player version from {library}")
    return versions.pop().decode("ascii")


@lru_cache(None)
def target_layout(class_id, source, target):
    if source == target:
        return None
    if (source, target) != ("2022.3.62f2", "2022.3.22f1"):
        raise ValueError(f"Unsupported Unity data conversion {source} to {target}")
    old, new = (get_typetree_node(class_id, UnityVersion.from_str(v)) for v in (source, target))
    def layout(node):
        return [(n.m_Level, n.m_Name, n.m_Type, n.m_ByteSize, n.m_Version, n.m_MetaFlag, n.m_TypeFlags)
                for n in node.traverse()]
    if layout(old) == layout(new):
        return None
    if class_id not in TARGET_HASHES:
        raise ValueError(f"Unsupported layout change in {old.m_Type}")
    return new


def check_record(obj, version):
    if obj.class_id not in TARGET_HASHES:
        return
    if version == "2022.3.22f1" and obj.serialized_type.old_type_hash != TARGET_HASHES[obj.class_id]:
        raise ValueError(f"Unexpected {obj.type.name} type hash for {version}")
    values = obj.read_typetree()
    if obj.type.name == "BuildSettings" and values["m_Version"] != version:
        raise ValueError("BuildSettings version differs from serialized header")
    raw = obj.get_raw_data()
    if obj.save_typetree(values) != raw:
        raise ValueError(f"Could not round-trip converted {obj.type.name}")


def read_file(path):
    return UnityPy.Environment().load_file(str(path))


def digest(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def adapt_settings(obj, version, layout):
    d = obj.read_typetree()
    original = obj.get_raw_data()
    obj.save_typetree(d)
    if obj.data != original:
        raise ValueError(f"Unexpected {obj.type.name} layout")
    if obj.type.name == "PlayerSettings":
        d.update(defaultScreenOrientation=3, androidUseSwappy=False,
                 androidDefaultWindowWidth=1280, androidDefaultWindowHeight=720,
                 m_MTRendering=False, mobileMTRenderingBaked=False)
    elif obj.type.name == "BuildSettings":
        d["m_Version"] = version
        d["m_GraphicsAPIs"] = [11]  # OpenGLES3
        d["preloadedPlugins"] = []
    elif obj.type.name == "AudioManager":
        # Use the platform mixer. Windows Steam Audio plug-ins are not part
        # of this runtime. Keep Unity's per-source panning and distance curves.
        d.update(m_SpatializerPlugin="", m_AmbisonicDecoderPlugin="",
                 m_DisableAudio=False, m_SampleRate=48000)
    elif obj.type.name == "GraphicsSettings":
        d["m_CustomRenderPipeline"] = {"m_FileID": 0, "m_PathID": 0}
    elif obj.type.name == "QualitySettings":
        for q in d["m_QualitySettings"]:
            q["customRenderPipeline"] = {"m_FileID": 0, "m_PathID": 0}
            q["antiAliasing"] = 0
            q["vSyncCount"] = 0
    # Write using the destination field order, sizes and alignment. This
    # omits newer fields, including the extra int in each Terrain record.
    obj.save_typetree(d, nodes=layout)
    if layout is not None:
        obj.serialized_type.old_type_hash = TARGET_HASHES[obj.class_id]


def load_shaders():
    env = UnityPy.load(str(BUILD / "shaders/portable"))
    shaders = {}
    for obj in env.objects:
        if obj.type.name == "Shader":
            s = obj.read_typetree()
            if s["platforms"] != [9] or s["m_Dependencies"] or not s["compressedBlob"]:
                raise ValueError("Expected standalone GLES3 shader")
            shaders[s["m_ParsedForm"]["m_Name"].split("/")[-1]] = s
    return shaders


def shader_kind(name):
    s = name.lower()
    # Screen copies have no mesh lighting or vertex tint. Sending them
    # through the world shader loses _MainTex and paints the ambient color.
    if s in {"hidden/blitcopy","hidden/blitcopyhdrtonemap","hidden/blitcopywithdepth",
             "hidden/converttexture","hidden/internal-guitextureblit",
             "hidden/internal-uiratlasblitcopy","hidden/compositing"}:
        return "Copy"
    if s=="hdrp/unlit":
        return "Unlit"
    if s.startswith("hidden/internal-gui") or s=="textmeshpro/sprite":
        return "Overlay"
    if any(k in s for k in ("textmeshpro", "distance field", "tmp/")):
        return "Font"
    if any(k in s for k in ("ui/", "sprites/", "text shader", "particles/", "gui/", "unlit/transparent", "unlit/texture")):
        return "Overlay"
    return "Surface"


def disabled_scripts(src):
    voice = {("DissonanceVoip", name) for name in (
        "DissonanceComms", "VoiceBroadcastTrigger", "VoiceReceiptTrigger", "VoicePlayback")}
    voice.update({("Assembly-CSharp", "NfgoCommsNetwork"),
                  ("Assembly-CSharp", "PlayerVoiceIngameSettings")})
    ids = set()
    for obj in read_file(src / "globalgamemanagers.assets").objects.values():
        if obj.type.name == "MonoScript":
            script = obj.read()
            if (script.m_AssemblyName, script.m_ClassName) in voice:
                ids.add(obj.path_id)
    if not ids:
        raise ValueError("Could not locate voice dependencies")
    return ids


def adapt(path, dest, shaders, stats, disabled, version):
    f = read_file(path)
    if f.header.version != 22 or f._m_target_platform != 19 or not f.unity_version.startswith("2022.3."):
        raise RuntimeError(f"Unsupported serialized file {path.name} / {f.unity_version}")
    if f._enable_type_tree:
        raise ValueError(f"Expected stripped player data in {path.name}")
    layouts = {t.class_id: target_layout(t.class_id, f.unity_version, version) for t in f.types}
    catalog = {i+1 for i, ref in enumerate(f.externals) if ref.path == "globalgamemanagers.assets"}
    if path.name == "globalgamemanagers.assets":
        catalog.add(0)
    muted = set()
    for obj in f.objects.values():
        layout = layouts[obj.class_id]
        if layout is not None or obj.type.name in ("PlayerSettings", "BuildSettings", "GraphicsSettings", "QualitySettings", "AudioManager"):
            adapt_settings(obj, version, layout)
        elif obj.type.name == "AudioSource":
            d = obj.read_typetree()
            if d["Spatialize"]:
                d["Spatialize"] = False
                obj.save_typetree(d)
        elif obj.type.name == "Camera" and path.name in {"level0","level8","level2"}:
            # Only these UI scenes lack a skybox. Keep the launch camera's
            # clear color recognizable to the native loading backdrop.
            d = obj.read_typetree()
            owner = f.objects[d["m_GameObject"]["m_PathID"]].read()
            if owner.m_Name == "UICamera":
                d["m_ClearFlags"] = 2
                if path.name != "level0":
                    d["m_BackGroundColor"] = dict(r=0.0,g=0.0,b=0.0,a=1.0)
                obj.save_typetree(d)
        elif obj.type.name == "Shader":
            name = obj.read().m_ParsedForm.m_Name
            kind = shader_kind(name)
            d = shaders[kind]
            d["m_ParsedForm"]["m_Name"] = name
            obj.save_typetree(d)
            stats[kind] += 1
        elif obj.type.name == "MonoBehaviour" and catalog:
            # Serialized file v22. Leave all component IDs and references intact.
            raw = obj.get_raw_data()
            enabled, file_id, script_id = unpack_from("<B3xiq", raw, 12)
            if file_id in catalog and script_id in disabled and enabled:
                ref = obj.parse_monobehaviour_head()
                if ref.m_Script.m_PathID != script_id or enabled != 1:
                    raise ValueError("Unexpected MonoBehaviour header")
                obj.set_raw_data(raw[:12]+b"\0"+raw[13:])
                muted.add(obj.path_id)
    f._m_target_platform = 13
    f.set_version(version)
    dest.write_bytes(f.save())
    check = read_file(dest)
    if check.unity_version != version or check._m_target_platform != 13 or set(f.objects) != set(check.objects):
        raise RuntimeError(f"Serialization mismatch in {path.name}")
    for obj in check.objects.values():
        check_record(obj, version)
        if obj.path_id in muted and obj.parse_monobehaviour_head().m_Enabled:
            raise ValueError("Voice component still active")
        if obj.type.name == "Shader" and obj.read().platforms != [9]:
            raise RuntimeError(f"Non-GLES shader in {path.name}")
        if obj.type.name == "BuildSettings":
            d = obj.read_typetree()
            if d["m_GraphicsAPIs"] != [11] or d["preloadedPlugins"]:
                raise RuntimeError("Build settings mismatch")
            print("Build settings",len(d["scenes"]),"scenes, OpenGL ES 3")
    if muted:
        print(path.name, len(muted), "voice components disabled")


def stage_data(src, player):
    version = player_version(player / "Variations/il2cpp/Release/Libs/arm64-v8a/libunity.so")
    print("Converting game data for Unity", version, flush=True)
    stats = collections.Counter()
    shaders = load_shaders()
    disabled = disabled_scripts(src)
    (PORT / "Resources").mkdir(parents=True,exist_ok=True)
    for f in sorted(src.iterdir()):
        name = f.name
        if not f.is_file():
            continue
        if name in ("globalgamemanagers", "resources.assets") or re.fullmatch(r"level\d+|(?:sharedassets\d+|globalgamemanagers)\.assets",name):
            adapt(f, PORT / name, shaders, stats, disabled, version)
        elif name.endswith((".resS",".resource")) or name in ("app.info", "RuntimeInitializeOnLoads.json", "ScriptingAssemblies.json"):
            copyfile(f, PORT / name)
    adapt(src / "Resources/unity_builtin_extra", PORT / "Resources/unity_builtin_extra", shaders, stats, disabled, version)
    copyfile(player / "Data/unity default resources", PORT / "Resources/unity default resources")
    copyfile(player / "Data/unity default resources", PORT / "unity default resources")
    guid = digest(MOBILE/"Data/Metadata/global-metadata.dat")[:32]
    (PORT/"unity_app_guid").write_text(guid, encoding="ascii")
    (PORT / "boot.config").write_text(
        "gfx-enable-gfx-jobs=0\ngfx-enable-native-gfx-jobs=0\n"
        "wait-for-native-debugger=0\nhdr-display-enabled=0\n"
        f"build-guid={guid}\n"
        "androidStartInFullscreen=1\nandroidRenderOutsideSafeArea=1\nandroidUseSwappy=0\n",
        encoding="ascii")
    print("GLES shader substitutions", dict(stats),flush=True)


def stage_binaries(player, ndk):
    guid = digest(MOBILE/"Data/Metadata/global-metadata.dat")[:32]
    if (PORT/"unity_app_guid").read_text(encoding="ascii") != guid:
        raise RuntimeError("Metadata changed. Run full staging to refresh the Unity build ID.")
    root = player / "Variations/il2cpp/Release/Libs/arm64-v8a"
    for f in ("libmain.so","libunity.so"):
        copyfile(root/f, TARGET/f)
    copyfile(MOBILE / "libil2cpp.so",TARGET/"libil2cpp.so")
    for part in ("Metadata", "Resources"):
        for p in (MOBILE/"Data"/part).iterdir():
            if not p.is_file():
                continue
            for folder in [TARGET/"il2cpp"/part, PORT/"Managed"/part]:
                folder.mkdir(parents=True,exist_ok=True)
                copyfile(p, folder/p.name)
    # Bind the native thread adapter to the symbol map from this exact IL2CPP build.
    mapping = {"SUSPEND_SIG":"GC_sig_suspend","RESTART_SIG":"GC_sig_thr_restart",
               "ACK_SEM":"GC_suspend_ack_sem","THREADS":"GC_threads",
               "STOP_COUNT":"GC_stop_count","RETRY_SIGNALS":"GC_retry_signals"}
    tool = ndk/"toolchains/llvm/prebuilt"/("windows-x86_64/bin/llvm-nm.exe" if os.name == "nt" else "linux-x86_64/bin/llvm-nm")
    symbols = {}
    with subprocess.Popen([tool,"--defined-only",MOBILE/"libil2cpp.sym.so"],stdout=subprocess.PIPE) as p:
        for line in p.stdout:
            row = line.split()
            if len(row)==3 and row[1] in (b"b",b"d",b"B",b"D"):
                name=row[2].decode("ascii","ignore")
                if name in mapping.values():
                    symbols[name]=int(row[0],16)
        if p.wait():
            raise RuntimeError("Symbol reader failed")
    header = ["#pragma once"]
    for key,symbol in mapping.items():
        header.append(f"#define GC_{key}_OFF_FN 0x{symbols[symbol]:x}u")
    for tag,f in {"main":"libmain.so","unity":"libunity.so","il2cpp":"libil2cpp.so",
                  "metadata":"il2cpp/Metadata/global-metadata.dat","managers":"assets/bin/Data/globalgamemanagers"}.items():
        values = ",".join(str(b) for b in bytes.fromhex(digest(TARGET/f)))
        header.append(f"static const unsigned char sha_{tag}[] = {{{values}}};")
    (BUILD/"gc_layout.h").write_text("\n".join(header)+"\n", encoding="ascii")
    print("Staged matching player, IL2CPP runtime, metadata and resources", flush=True)


if __name__ == "__main__":
    ap=argparse.ArgumentParser()
    ap.add_argument("--game",type=Path,default=Path("C:/Program Files (x86)/Steam/steamapps/common/Lethal Company"))
    ap.add_argument("--unity",type=Path,default=DEFAULT_UNITY)
    ap.add_argument("--ndk",type=Path,default=Path.home()/"AppData/Local/Android/Sdk/ndk/28.2.13676358")
    ap.add_argument("--binaries-only",action="store_true")
    args=ap.parse_args()
    android=args.unity/"PlaybackEngines/AndroidPlayer"
    if not args.binaries_only:
        stage_data(args.game/"Lethal Company_Data",android)
    stage_binaries(android,args.ndk)
