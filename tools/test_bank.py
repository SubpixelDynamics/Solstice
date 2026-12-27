"""Check the packed Solstice artwork independently of the Win98 SDKs."""
from pathlib import Path
import re

root = Path(__file__).resolve().parents[1]
header = (root / 'src/bank.h').read_text()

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
for name, checksum in [('JUNGLE.DAT',(root/'src/junglehash.h').read_text()),('QUALITY.DAT',header),('CITY.DAT',(root/'src/cityhash.h').read_text())]:
    data = (root / 'assets' / name).read_bytes()
    assert pos == len(data) == int(re.search(r'bank\[(\d+)\]', header)[1])
    h = 2166136261
    for v in data:
        h = ((h ^ v) * 16777619) & 0xffffffff
    assert h == int(re.search(r'(?:BANK|CITY|JUNGLE)HASH (\d+)u', checksum)[1])
    print('PASS VQ and RGB565 chains, offsets, length and runtime checksum')

# Compare representative VQ blocks with the corresponding uncompressed mip.
# This catches bank edits accidentally written into an adjacent texture slot.
from struct import unpack_from

def channels(addr):
    pixel, = unpack_from('<H', data, addr)
    return (pixel >> 11 << 3, (pixel >> 5 & 63) << 2, (pixel & 31) << 3)

for bank in ['JUNGLE.DAT','CITY.DAT']:
    data = (root / 'assets'/bank).read_bytes()
    for i, (size, book, rgb) in enumerate(zip(sizes, values('vqOffset'), values('rgbOffset'))):
        indices = book + 2048
        while size:
            error = samples = 0
            for pos in range(0, size*size, max(1, size*size//1024 + 1)):
                y, x = divmod(pos, size)
                block = data[indices + (y//2)*(size//2) + x//2]
                texel = book + block*8 + (y%2)*4 + (x%2)*2
                error += sum(abs(a-b) for a,b in zip(channels(texel), channels(rgb+2*pos)))
                samples += 3
            assert error < samples*45, (i, size, error/samples)
            indices += (max(1, size*size//4) + 7) & ~7
            rgb += (2*size*size + 7) & ~7
            size //= 2
    print('PASS',bank,'VQ samples against RGB565 at every mip')

flights = (root / 'src/flighthash.h').read_text()
for name in ('SKY','DEEP'):
    slots = list(map(int, re.search(name+r'slots\[\]=\{([0-9,]+),-1\}', flights)[1].split(',')))
    patch = (root / 'assets' / (name+'.DAT')).read_bytes()
    merged = bytearray(data)
    cursor = 0
    for i in slots:
        for offsets in (values('vqOffset'), values('rgbOffset')):
            lo, hi = offsets[i:i+2]
            merged[lo:hi] = patch[cursor:cursor+hi-lo]
            cursor += hi-lo
    assert len(merged) == len(data) and cursor == len(patch)
    h = 2166136261
    for b in merged:
        h = (h ^ b) * 16777619 & 0xffffffff
    assert h == int(re.search(name+r'HASH (\d+)u', flights)[1])
    print('PASS', name, 'flight art offsets and merged checksum')
