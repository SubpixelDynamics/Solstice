"""Fingerprint local build inputs and remove only nondeterministic PE timestamps."""
from pathlib import Path
import hashlib
import json
import struct
import sys

ROOT = Path(__file__).resolve().parents[1]
def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()

if sys.argv[1] == '--normalize':
    p = Path(sys.argv[2])
    data = bytearray(p.read_bytes())
    pe = struct.unpack_from('<I', data, 0x3c)[0]
    if data[pe:pe+4] != b'PE\0\0':
        raise SystemExit('Not a PE file')
    # COFF TimeDateStamp is informational. No signed executable is generated.
    struct.pack_into('<I', data, pe+8, 0)
    p.write_bytes(data)
else:
    vc, sdk, dx = map(Path, sys.argv[1:4])
    files = {
        'src/probe.cpp': ROOT/'src/probe.cpp',
        'src/lab.h': ROOT/'src/lab.h',
        'assets/JUNGLE.DAT': ROOT/'assets/JUNGLE.DAT',
        'assets/DEEP.DAT': ROOT/'assets/DEEP.DAT',
        'assets/SKY.DAT': ROOT/'assets/SKY.DAT',
        'assets/CITY.DAT': ROOT/'assets/CITY.DAT',
        'assets/ROUTE.DAT': ROOT/'assets/ROUTE.DAT',
        'assets/VAULT17.DAT': ROOT/'assets/VAULT17.DAT',
        'assets/PRELIT.DAT': ROOT/'assets/PRELIT.DAT',
        'assets/QUALITY.DAT': ROOT/'assets/QUALITY.DAT',
        'src/model.h': ROOT/'src/model.h',
        'build.cmd': ROOT/'build.cmd',
        'tools/identity.py': Path(__file__),
        'ATI/ati3dcif.h': sdk/'ati3dcif.h',
        'DirectX/ddraw.h': dx/'ddraw.h',
    }
    for p in (ROOT/'src').iterdir():files['src/'+p.name]=p
    for f in ('CL.EXE','C1XX.DLL','C2.DLL','LINK.EXE'):
        files['VC6/bin/'+f] = vc/'VC98/Bin'/f
    for f in ('LIBCMT.LIB','KERNEL32.LIB','USER32.LIB','VERSION.LIB','ADVAPI32.LIB','GDI32.LIB'):
        files['VC6/lib/'+f] = vc/'VC98/Lib'/f
    # Record every compiler include file: nested Windows/CRT headers affect ABI.
    for p in sorted((vc/'VC98/Include').rglob('*')):
        if p.is_file():
            files['VC6/include/'+p.relative_to(vc/'VC98/Include').as_posix()] = p
    hashes = {k:digest(v) for k,v in sorted(files.items())}
    build_id = hashlib.sha256(json.dumps(hashes, sort_keys=True).encode()).hexdigest()
    (ROOT/'build').mkdir(exist_ok=True)
    (ROOT/'build/identity.h').write_text('#define PROBE_BUILD_ID "'+build_id+'"\n')
    (ROOT/'build/inputs.json').write_text(json.dumps({'build_id':build_id,'sha256':hashes},indent=2)+'\n')
    print('Build ID:', build_id)

