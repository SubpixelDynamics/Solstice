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

lit=(root/'assets/PRELIT.DAT').read_bytes()
meta=(root/'src/prelit.h').read_text()
offsets=list(map(int,re.search(r'lightOffset\[\]=\{([-0-9,]+)\}',meta)[1].split(',')))
assert len(offsets)==27
h=2166136261
for b in lit:
    h=(h^b)*16777619 & 0xffffffff
assert h==int(re.search(r'PRELIT_HASH (\d+)u',meta)[1])
pos=0
for i,off in enumerate(offsets):
    if i not in (2,3,4,5,8,9):
        assert off==-1
        continue
    assert off==pos
    pos+=2048
    n=128 if i==9 else 256
    while n:
        pos+=max(8,n*n//4)
        n//=2
assert len(lit)==pos
print('PASS prelit tiles, codebooks, mip extents and checksum')

# Route indices and baked art are consumed directly by a 32-bit VC6 build.
from struct import unpack_from, iter_unpack
def checked_asset(name, header, symbol):
    b=(root/'assets'/name).read_bytes()
    h=2166136261
    for v in b:
        h=((h^v)*16777619)&0xffffffff
    assert h==int(re.search(symbol+r' (\d+)u',(root/'src'/header).read_text())[1])
    return b
atlas=checked_asset('VAULT17.DAT','vault17.h','VAULT_HASH')
assert len(atlas)==5*23912
slots=list(map(int,re.search(r'vaultOffset\[\]=\{([-0-9,]+)\}',(root/'src/vault17.h').read_text())[1].split(',')))
assert [(i,x) for i,x in enumerate(slots) if x!=-1]==list(zip((6,15,16,17,18),range(0,len(atlas),23912)))
checked_asset('VEIL.DAT','veil_id.h','VEIL_HASH')
route=checked_asset('ROUTE.DAT','route_id.h','ROUTE_HASH')
points,faces,steps=unpack_from('<3i',route)
assert 0<points<=16384 and 0<faces<=4096 and 0<steps<=3000000
ranges=unpack_from('<1422i',route,12)
assert ranges[0]==0 and ranges[-1]==steps and all(a<=b for a,b in zip(ranges,ranges[1:]))
assert ranges[710]==ranges[711]
pos=12+1422*4
sky=unpack_from('<21300I',route,pos)
for k,word in enumerate(sky):
    row=word&0xfffff
    starts=sum(not (row>>i&1) and (i==0 or (row>>(i-1)&1)) for i in range(20))
    if k%15 and (sky[k-1]&0xfffff)==row:
        starts=0
    assert not (word>>(20+starts))
pos+=21300*4+1420*56
partial=route[pos:pos+1420*128]
pos+=1420*(128+32+32)
planes=route[pos:pos+1420*128]
pos+=1420*128+16384*24
materials=[]
for j in range(faces):
    a,b,c,d,m=unpack_from('<4Hi',route,pos+32*j)
    assert max(a,b,c,d)<points and m in (1,2,3,4,7,9,50,51,52,53)
    materials.append(m)
pos+=4096*32
assert len(route)==pos+steps*2
kept=0
for view in range(1420):
    k=view+view//710
    first,last=ranges[k:k+2]
    edge=fan=0
    for code, in iter_unpack('<H',route[pos+2*first:pos+2*last]):
        surface=code&4095
        assert surface<faces
        if code&0xc000:
            continue
        kept+=1
        if materials[surface]>=50:
            assert code<4096
            continue
        if not code&4096:
            assert edge<128 and 0<planes[view*128+edge]<32
            edge+=1
        if code&8192:
            assert fan<128
            n,bits=divmod(partial[view*128+fan],16)
            assert 2<=n<=4 and 0<bits<(1<<n)
            fan+=1
    assert not any(planes[view*128+edge:(view+1)*128])
    assert not any(partial[view*128+fan:(view+1)*128])
assert steps+kept<=3000000
print('PASS indexed visibility, effect atlas and Showcase banks')
