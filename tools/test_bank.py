"""Check the packed Solstice artwork independently of the Win98 SDKs."""
from pathlib import Path
import re

root = Path(__file__).resolve().parents[1]
header = (root / 'src/bank.h').read_text()
data = (root / 'assets/QUALITY.DAT').read_bytes()

def values(key):
    return list(map(int, re.search(key + r'\[\]=\{([0-9,]+)\}', header)[1].split(',')))

sizes = values('original')
assert sizes.count(512) == 21 and sizes.count(256) == 6 and len(sizes) == 27
pos = 0
for fmt in ('vqOffset', 'rgbOffset'):
    offsets = values(fmt)
    assert len(offsets) == len(sizes)
    for n, off in zip(sizes, offsets):
        assert pos == off
        if fmt == 'vqOffset':
            pos += {512: 89448, 256: 23912}[n]
        else:
            while n:
                pos += (2*n*n + 7) & ~7
                n //= 2
assert pos == len(data) == int(re.search(r'bank\[(\d+)\]', header)[1])
h = 2166136261
for v in data:
    h = ((h ^ v) * 16777619) & 0xffffffff
assert h == int(re.search(r'BANKHASH (\d+)u', header)[1])
print('PASS VQ and RGB565 chains, offsets, length and runtime checksum')
