"""Inspect the linked NRO's symbol tables and the exact libraries it loads."""
from pathlib import Path
from struct import unpack_from, iter_unpack

root = Path(__file__).resolve().parents[1]/"build"
target = root/"sd/switch/LethalCompany"

def cstr(data, offset):
    return data[offset:data.index(b"\0",offset)].decode("utf-8")

class Elf:
    def __init__(self, path):
        self.data = path.read_bytes()
        if self.data[:6] != b"\x7fELF\x02\x01" or unpack_from("<H",self.data,18)[0] != 183:
            raise ValueError(f"Expected AArch64 ELF64 in {path}")
        start, = unpack_from("<Q",self.data,40)
        stride, n, idx = unpack_from("<HHH",self.data,58)
        sections = [unpack_from("<IIQQQQIIQQ", self.data, start+i*stride) for i in range(n)]
        self.sections = {cstr(self.data,sections[idx][4]+s[0]):s for s in sections}
        self.ranges = [(s[3],s[3]+s[5],s[4]-s[3]) for s in sections if s[2]&2 and s[1]!=8]

    def offset(self,va):
        for lo,hi,delta in self.ranges:
            if lo <= va < hi:
                return va+delta
        raise ValueError(f"Unmapped address {va:#x}")

    def section(self,name):
        s = self.sections[name]
        return self.data[s[4]:s[4]+s[5]]

    def symbols(self,dynamic):
        strings = self.section(".dynstr" if dynamic else ".strtab")
        for key,info,_,idx,va,size in iter_unpack("<IBBHQQ",self.section(".dynsym" if dynamic else ".symtab")):
            if key:
                yield cstr(strings,key), info>>4, idx,va,size

def shims(elf):
    tables = {"dynlib_functions","unity_dynlib_functions","ndk_extra_functions",
              "abr_extra_functions","firebase_extra_functions"}
    found = set()
    required = {"lc_read_pad","lc_terminal","lc_mic_level","__nx_jit_map_code","__nx_jit_unmap_code"}
    for name,_,idx,va,size in elf.symbols(False):
        if idx and va:
            required.discard(name)
        if name not in tables:
            continue
        tables.remove(name)
        for p in range(va,va+size,16):
            string,fn = unpack_from("<QQ",elf.data,elf.offset(p))
            if string and fn:
                found.add(cstr(elf.data,elf.offset(string)))
    if required or tables:
        raise ValueError(f"Missing native code or import table {required|tables}")
    return found

def check():
    elf = Elf(root/"loader/LethalCompany.elf")
    available = shims(elf)
    print(f"{len(available)} distinct named shims in linked ELF")
    missing = set()
    for name in ["libmain.so","libunity.so","libil2cpp.so"]:
        lib = Elf(target/name)
        need,weak,exports = set(),set(),set()
        for symbol,bind,idx,va,_ in lib.symbols(True):
            if idx and va:
                exports.add(symbol)
            elif not idx:
                (weak if bind==2 else need).add(symbol)
        if "JNI_OnLoad" not in exports:
            raise ValueError("Missing JNI_OnLoad in "+name)
        kinds = set()
        for table in [".rela.dyn",".rela.plt"]:
            if table in lib.sections:
                kinds.update(info&0xffffffff for _,info,_ in iter_unpack("<QQq",lib.section(table)))
        if kinds-{257,1025,1026,1027}:
            raise ValueError(f"{name} unsupported relocation {kinds}")
        print(f"{name}: {len(need)} strong imports, {len(weak)} weak, {len(exports)} exports")
        if need-available:
            print("Unresolved strong imports:",sorted(need-available))
            missing.update(need-available)
        if weak-available:
            print("Unresolved weak imports:",sorted(weak-available))
        available.update(exports)
    if missing:
        raise SystemExit("Fix imports before packaging")
    print("All strong ELF imports have a matching symbol. Runtime behavior requires hardware tests.")

if __name__ == "__main__":
    check()
