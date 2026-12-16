"""Audit and bundle only the files needed for this local SD installation."""
from pathlib import Path
import argparse
import hashlib
import json
import os
import re
from shutil import copyfile
from struct import unpack_from
import subprocess
import sys
import zipfile
from stage import ROOT, BUILD, TARGET, PORT, check_record, digest, player_version, read_file

ARCHIVE = BUILD / "LethalCompany-Switch2-Experimental.zip"
BASE = BUILD/"sd"
NRO = TARGET/"LethalCompany.nro"


def require(ok, msg):
    if not ok:
        raise ValueError(msg)


def check_player():
    subprocess.run([sys.executable, ROOT/"tools/check-player.py"],check=True)
    nro = NRO.read_bytes()
    require(nro[16:20] == b"NRO0", "Bad NRO header")
    end, = unpack_from("<I",nro,24)
    require(nro[end:end+4] == b"ASET", "Missing homebrew metadata")
    icon,size,nacp,nlen = unpack_from("<QQQQ", nro,end+8)
    require(nro[end+icon:end+icon+2] == b"\xff\xd8" and size > 128, "Bad icon")
    require(nro[end+icon:end+icon+size] == (ROOT/"switch2/icon.jpg").read_bytes(),
            "Menu icon differs from switch2/icon.jpg. Rebuild the NRO.")
    nacp_data = nro[end+nacp:end+nacp+nlen]
    require(len(nacp_data)==nlen==16384 and nacp_data.startswith(b"Lethal Company\0"),"Bad NACP")
    require(nacp_data==(BUILD/"loader/LethalCompany.nacp").read_bytes(),"Different NACP")
    require((ROOT/"switch2/icon.png").read_bytes() in nro, "Missing original loader artwork")
    require(nacp_data[0x3060:0x3070].split(b"\0")[0]==b"0.1.11","Wrong loader version")
    for event in (b"first render entered", b"first render returned", b"first successful EGL swap",
                  b"first glCompileShader", b"first glLinkProgram", b"IL2CPP init entered",
                  b"[timing] elapsed=", b"[loader] display released", b"Unity startup failed",
                  b"[loader] VI2 layer release", b"graphics.log", b"[gfx] eglGetDisplay",
                  b"requesting buffered copy", b"[scene] reads=", b"[memory] aligned arena=", b"[scene] launch background active",
                  b"[shader] compile FAILED", b"[shader] link FAILED", b"LOADING LAN MENU"):
        require(event in nro, "Missing startup event "+event.decode())
    for name in ("libmain.so","libunity.so","libil2cpp.so","il2cpp/Metadata/global-metadata.dat",
                 "assets/bin/Data/globalgamemanagers","assets/bin/Data/globalgamemanagers.assets",
                 "assets/bin/Data/Resources/unity_builtin_extra","assets/bin/Data/sharedassets0.assets",
                 "assets/bin/Data/level2"):
        require(bytes.fromhex(digest(TARGET/name)) in nro, "Player mismatch "+name)
    runtime=(TARGET/"libil2cpp.so").read_bytes()
    for bridge in (b"lc_terminal", b"lc_read_pad", b"lc_mic_level"):
        require(bridge in runtime and bridge in nro,"Missing player bridge "+bridge.decode())
    meta=(TARGET/"il2cpp/Metadata/global-metadata.dat").read_bytes()
    require(meta[:8]==bytes.fromhex("af1bb1fa1d000000") and b"Switch2Player\0" in meta, "Bad IL2CPP metadata")
    require(meta==(PORT/"Managed/Metadata/global-metadata.dat").read_bytes(),"Metadata mismatch")
    guid=hashlib.sha256(meta).hexdigest()[:32]
    require((PORT/"unity_app_guid").read_text()==guid and "build-guid="+guid in
            (PORT/"boot.config").read_text(),"Stale Unity resource ID")
    require(digest(PORT/"unity default resources")==digest(PORT/"Resources/unity default resources"),
            "Default resources mismatch")
    assembly_names=json.loads((PORT/"ScriptingAssemblies.json").read_text(encoding="utf-8-sig"))["names"]
    missing=[n for n in assembly_names if n.encode()+b"\0" not in meta]
    require(not missing,f"Missing assembly names {missing}")
    print(f"NRO, icon, NACP, runtime hashes and {len(assembly_names)} managed assembly names verified")


def check_content():
    runtime=player_version(TARGET/"libunity.so")
    managers=read_file(PORT/"globalgamemanagers")
    settings=next(o.read_typetree() for o in managers.objects.values() if o.type.name=="BuildSettings")
    audio=next(o.read_typetree() for o in managers.objects.values() if o.type.name=="AudioManager")
    require(not audio["m_DisableAudio"] and audio["m_SampleRate"]==48000 and
            not audio["m_SpatializerPlugin"] and not audio["m_AmbisonicDecoderPlugin"],
            "Incorrect audio settings or desktop audio plug-in dependency")
    require(managers.unity_version==settings["m_Version"]==runtime,
            f"Unity version mismatch in globalgamemanagers. Header {managers.unity_version}, "
            f"BuildSettings {settings['m_Version']}, player {runtime}")
    scenes=settings["scenes"]
    require(settings["m_GraphicsAPIs"]==[11] and not settings["preloadedPlugins"],"Wrong build settings")
    require(scenes[0].endswith("/InitSceneLaunchOptions.unity") and
            any(s.endswith("/InitSceneLANMode.unity") for s in scenes),"Missing launch scene")
    files=[PORT/f"level{i}" for i in range(len(scenes))]
    files.extend(sorted(PORT.glob("*.assets")))
    files.extend([PORT/"globalgamemanagers",PORT/"Resources/unity_builtin_extra"])
    refs=shaders=objects=0
    for path in files:
        f=read_file(path)
        require(f._m_target_platform==13,"Unconverted game file "+path.name)
        require(f.unity_version==runtime,f"Expected Unity {runtime} in {path.name}, got {f.unity_version}")
        objects+=len(f.objects)
        for ref in f.externals:
            file=ref.path.replace("Library/unity default resources","Resources/unity default resources")
            require((PORT/file).is_file(),"Unresolved external file "+ref.path)
            refs+=1
        for obj in f.objects.values():
            check_record(obj, runtime)
            if obj.type.name=="AudioSource":
                require(not obj.read_typetree()["Spatialize"],"Missing spatializer in "+path.name)
            if obj.type.name=="Shader":
                shader=obj.read()
                require(shader.platforms==[9] and shader.compressedBlob,"Incompatible shader")
                shaders+=1
    require(shaders>0, "No shader payloads found")
    print(f"Unity {runtime} in {len(files)} data files, {len(scenes)} scenes, {objects} objects, "
          f"{refs} file references, {shaders} GLES3 shaders")


def notices():
    dest=TARGET/"licenses"
    dest.mkdir(exist_ok=True)
    copyfile(ROOT/"switch2/SD-README.txt",TARGET/"README.txt")
    copyfile(ROOT/"switch2/player/LICENSE",dest/"loader-MIT.txt")
    default_dev = "C:/devkitPro" if os.name == "nt" else "/opt/devkitpro"
    dev=Path(os.environ.get("DEVKITPRO",default_dev))
    if not (dev/"libounce/licenses").is_dir():
        dev=Path(default_dev)
    for folder in (dev/"libounce/licenses", dev/"portlibs/switch2/share/licenses"):
        for f in folder.rglob("*"):
            if f.is_file() and f.suffix in {".txt",".rst"}:
                copyfile(f,dest/f.name)


def payload():
    files=[]
    for f in sorted(TARGET.rglob("*")):
        if not f.is_file():
            continue
        name=f.relative_to(TARGET).as_posix()
        if name=="SHA256SUMS":
            continue
        allowed=(name in {"README.txt","libmain.so","libunity.so","libil2cpp.so",NRO.name}
                 or name in {"assets/bin/Data/unity_app_guid","assets/bin/Data/unity default resources"}
                 or re.fullmatch(r"assets/bin/Data/sharedassets\d+\.resource",name)
                 or re.fullmatch(r"licenses/[\w.-]+\.(txt|rst)",name)
                 or re.fullmatch(r"(?:assets/bin/Data/Managed|il2cpp)/(?:Metadata|Resources)/[\w.-]+\.dat",name)
                 or re.fullmatch(r"assets/bin/Data/(?:app\.info|boot\.config|RuntimeInitializeOnLoads\.json|ScriptingAssemblies\.json|globalgamemanagers|Resources/unity_builtin_extra|Resources/unity default resources|level\d+|(?:sharedassets\d+|globalgamemanagers|resources)\.assets)(?:\.resS|\.resource)?",name))
        require(allowed and not f.is_symlink(),"Unexpected SD file "+name)
        require(f.stat().st_size>0,"Empty SD file "+name)
        files.append(f)
    return files


def package(check_only):
    check_player()
    check_content()
    notices()
    files=payload()
    sums=TARGET/"SHA256SUMS"
    hashes={f:digest(f) for f in files}
    sums.write_text("".join(f"{h}  {f.relative_to(TARGET).as_posix()}\n" for f,h in hashes.items()),
                    encoding="ascii",newline="\n")
    hashes[sums]=digest(sums)
    print(f"{len(hashes)} files, {sum(f.stat().st_size for f in hashes):,} bytes uncompressed",flush=True)
    if check_only:
        return
    tmp=ARCHIVE.with_suffix(".zip.part")
    with zipfile.ZipFile(tmp,"w",compression=zipfile.ZIP_DEFLATED,compresslevel=1) as z:
        for f in hashes:
            z.write(f,f.relative_to(BASE).as_posix())
    print("Checking every archived file against SHA-256",flush=True)
    with zipfile.ZipFile(tmp,"r") as z:
        require(len(z.infolist())==len(hashes),"Archive file count")
        for f,h in hashes.items():
            with z.open(f.relative_to(BASE).as_posix()) as item:
                require(hashlib.file_digest(item,"sha256").hexdigest()==h,"Archive mismatch "+f.name)
    tmp.replace(ARCHIVE)
    sha=digest(ARCHIVE)
    (BUILD/"archive.sha256").write_text(f"{sha}  {ARCHIVE.name}\n",encoding="ascii")
    print(ARCHIVE.name,ARCHIVE.stat().st_size,"bytes",sha)


if __name__=="__main__":
    ap=argparse.ArgumentParser()
    ap.add_argument("--check-only",action="store_true")
    package(ap.parse_args().check_only)
