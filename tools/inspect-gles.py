"""Extract the vertex and fragment text Unity actually shipped in the SD stage."""
from collections import Counter
from hashlib import sha256
from struct import unpack_from
import lz4.block
from stage import PORT, BUILD, load_shaders, read_file, shader_kind

output = BUILD / 'tests'
output.mkdir(exist_ok=True)
blobs = {sha256(bytes(d['compressedBlob'])).digest(): key for key,d in load_shaders().items()}
seen = Counter()
for path in [PORT/'globalgamemanagers', PORT/'Resources/unity_builtin_extra',
             *PORT.glob('*.assets'), *(p for p in PORT.glob('level*') if p.name[5:].isdigit())]:
    for obj in read_file(path).objects.values():
        if obj.type.name != 'Shader':
            continue
        shader = obj.read_typetree()
        data = bytes(shader['compressedBlob'])
        key = blobs[sha256(data).digest()]
        if shader['platforms'] != [9] or shader['offsets'] != [[0]] or shader['compressedLengths'] != [[len(data)]]:
            raise ValueError(f'Unexpected GLES data in {path}')
        name=shader['m_ParsedForm']['m_Name']
        if key != shader_kind(name):
            raise ValueError(f'Unexpected shader mapping: {name} got {key}')
        seen[key] += 1
        if seen[key] != 1:
            continue
        raw = lz4.block.decompress(data,uncompressed_size=shader['decompressedLengths'][0][0])
        start = raw.index(b'#ifdef VERTEX\n')
        length, = unpack_from('<I',raw,start-4)
        source = raw[start:start+length]
        vertex, fragment = source.split(b'\n#endif\n#ifdef FRAGMENT\n')
        for ext,part in [('vert',vertex.removeprefix(b'#ifdef VERTEX\n')),('frag',fragment.removesuffix(b'#endif\n'))]:
            if not part.startswith(b'#version 300 es') or b'void main' not in part:
                raise ValueError(f'Malformed stage {key}.{ext}')
            (output/f'{key}.{ext}').write_bytes(part)
if set(seen) != {'Font','Overlay','Surface','Unlit','Copy'}:
    raise ValueError(f'Missing variants: {seen}')
print('Verified staged GLES programs',dict(seen))
