"""Build the Horizon executable with the local Switch 2 toolchain."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import os
import hashlib
import subprocess

ROOT = Path(__file__).resolve().parents[1]
VERSION = "0.1.11"
os.chdir(ROOT)
suffix = ".exe" if os.name == "nt" else ""
default_dev = "C:/devkitPro" if os.name == "nt" else "/opt/devkitpro"
dev = Path(os.environ.get("DEVKITPRO", default_dev))
if not (dev/"libounce/switch.specs").is_file():
    dev = Path(default_dev)
os.environ["DEVKITPRO"] = dev.as_posix()
cross = (dev/"devkitA64/bin/aarch64-none-elf-").as_posix()
src = Path("switch2/player/source")
out = Path("build/loader")
target = Path("build/sd/switch/LethalCompany")
out.mkdir(parents=True, exist_ok=True)
# Bind the launcher to the shader catalog, UI, and built-in copy pass.
# This catches an accidental NRO-only update over the previous data.
render_files=["globalgamemanagers.assets","Resources/unity_builtin_extra","sharedassets0.assets","level2"]
with (out/"scene_hashes.h").open("w",encoding="ascii",newline="\n") as header:
    for name in render_files:
        digest=hashlib.sha256((target/"assets/bin/Data"/name).read_bytes()).digest()
        values=",".join(str(b) for b in digest)
        header.write('verify_file(DATA_ROOT "/assets/bin/Data/'+name+'", (const unsigned char[]){'+values+'});\n')
icon = Path("switch2/icon.png").read_bytes()
if not icon.startswith(b"\x89PNG\r\n\x1a\n"):
    raise ValueError("Missing loading screen PNG")
(out/"loading_icon.h").write_text("static const unsigned char loading_png[] = {\n"+
    "".join(",".join(map(str,icon[i:i+24]))+",\n" for i in range(0,len(icon),24))+
    "};\n", encoding="ascii")
if not Path("build/gc_layout.h").exists():
    raise SystemExit("Run tools/stage.py before building the NRO")
libs = [dev/"libounce", dev/"portlibs/switch2", dev/"portlibs/switch"]
arch = ["-mcpu=cortex-a78c+crypto","-mtp=soft","-fPIE","-ftls-model=local-exec"]
flags = ["-O2","-g","-std=gnu11","-ffunction-sections","-fdata-sections",
         f'-DLC_HOST_VERSION="{VERSION}"',
         "-D__SWITCH__","-D__SWITCH2__", "-DLOAD_ADDRESS=0xC0000000","-DDEBUG_LOG=1",
         "-Ibuild", "-I"+out.as_posix(), "-I"+src.as_posix(), *["-I"+p.as_posix()+"/include" for p in libs],
         "-I"+libs[2].as_posix()+"/include/SDL2"]
wrappers = ["free","malloc","memalign","calloc","realloc","memmove","memcpy"]
files = sorted(src.glob("*.c"))

def compile_one(f):
    cmd = [cross+"gcc"+suffix, *arch,*flags,"-c",f,"-o",out/(f.stem+".o")]
    return subprocess.run(cmd,stdout=subprocess.PIPE,stderr=subprocess.STDOUT)

elf = out/"LethalCompany.elf"
with (out/"compile.log").open("wb") as log, ThreadPoolExecutor(max_workers=6) as pool:
    failed = []
    for f,p in zip(files,pool.map(compile_one,files)):
        log.write(p.stdout)
        if p.returncode:
            failed.append(f.name)
    if failed:
        raise SystemExit(f"Compilation failed on {failed}, see {log.name}")
    link = [cross+"g++"+suffix, "-specs="+(dev/"libounce/switch.specs").as_posix(),
            *arch, "-Wl,-Map,build/loader/port.map", *["-Wl,--wrap,"+w for w in wrappers],
            *[out/(f.stem+".o") for f in files], *["-L"+p.as_posix()+"/lib" for p in libs],
            "-Wl,--start-group","-lSDL2","-lEGL","-lpng","-lz","-lkaihen","-lnx","-lm",
            "-Wl,--end-group","-o",elf]
    if subprocess.run(link,stdout=log,stderr=subprocess.STDOUT).returncode:
        raise SystemExit("Link failed, see "+log.name)

nacp = elf.with_suffix(".nacp")
nro = target/"LethalCompany.nro"
subprocess.run([dev/f"tools/bin/nacptool{suffix}","--create","Lethal Company",
                "Native homebrew port",VERSION,nacp],check=True)
subprocess.run([dev/f"tools/bin/elf2nro{suffix}",elf,nro,
                "--icon=switch2/icon.jpg",
                "--nacp="+nacp.as_posix()],check=True)
print(f"{nro} ({nro.stat().st_size:,} bytes)")
