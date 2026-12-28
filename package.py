"""Only the explicitly listed inputs belong in the Win98 release."""
from hashlib import sha256
import os
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED

ROOT = Path(__file__).resolve().parent
BANKS = ('ROUTE', 'VAULT17', 'PRELIT', 'QUALITY', 'CITY', 'DEEP', 'SKY', 'JUNGLE')
COMMAND = 'BENCH.EXE --preset 4 --range extended --profile --frames 630 --capture'


def inputs():
    files = {name+'.DAT': (ROOT/'assets'/(name+'.DAT')).read_bytes() for name in BANKS}
    for name in ('README.TXT', 'TEST.BAT'):
        files[name] = (ROOT/'kit'/name).read_text(encoding='ascii').replace('\n', '\r\n').encode('ascii')
    lines = files['TEST.BAT'].decode('ascii').splitlines()
    assert [line for line in lines if 'BENCH.EXE' in line.upper()] == [COMMAND]
    assert max(map(len, lines)) < 126
    return files


def package():
    files = inputs()
    files['BENCH.EXE'] = (ROOT/'build/CIFPROBE.EXE').read_bytes()
    files['HASHES.TXT'] = ''.join(
        sha256(data).hexdigest()+'  '+name+'\r\n' for name, data in files.items()
    ).encode('ascii')
    tag = 'local'
    if 'GITHUB_RUN_NUMBER' in os.environ:
        tag = 'main-'+os.environ['GITHUB_RUN_NUMBER']+'-'+os.environ['GITHUB_SHA'][:8]
    out = ROOT/'build/package'
    out.mkdir(exist_ok=True)
    dst = out/('Solstice-Benchmark-Win98-'+tag+'.zip')
    with ZipFile(dst, 'w', ZIP_DEFLATED, compresslevel=9) as z:
        for name, data in files.items():
            z.writestr(name, data)
    with ZipFile(dst) as z:
        assert z.testzip() is None and z.namelist() == list(files)
        assert all(z.read(n) == v for n, v in files.items())
    digest = sha256(dst.read_bytes()).hexdigest()
    (out/'SHA256SUMS.txt').write_bytes((digest+'  '+dst.name+'\n').encode('ascii'))
    print(dst, dst.stat().st_size, digest)
    return dst
