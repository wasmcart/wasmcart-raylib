"""Generate small known assets for end-to-end tests without external media."""
import math
from pathlib import Path
import struct
import wave
import zlib

root = Path('build/assets')
root.mkdir(exist_ok=True)
(root / 'message.txt').write_text('packed')
def chunk(kind, data):
    return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))

(root / 'tile.png').write_bytes(
    b'\x89PNG\r\n\x1a\n' +
    chunk(b'IHDR', struct.pack('>IIBBBBB', 8, 8, 8, 2, 0, 0, 0)) +
    chunk(b'IDAT', zlib.compress((b'\0' + bytes([29, 191, 73])*8)*8)) +
    chunk(b'IEND', b''))
with wave.open(str(root / 'tone.wav'), 'wb') as f:
    f.setparams((1, 2, 24000, 0, 'NONE', ''))
    f.writeframes(b''.join(struct.pack('<h', int(16000*math.sin(i*math.pi/24))) for i in range(12000)))
models = root / 'models'
models.mkdir(exist_ok=True)
(models / 'triangle.obj').write_text("""mtllib paint.mtl
o triangle
v -1 0 0
v 1 0 0
v 0 1 0
vn 0 0 1
vt 0 0
vt 1 0
vt 0 1
usemtl paint
f 1/1/1 2/2/1 3/3/1
""")
(models / 'paint.mtl').write_text('newmtl paint\nKd 0.2 0.4 0.6\n')
