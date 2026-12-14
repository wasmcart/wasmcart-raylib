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
