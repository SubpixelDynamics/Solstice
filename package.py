from pathlib import Path
import os
from zipfile import ZipFile,ZIP_DEFLATED
from hashlib import sha256
D=Path(__file__).resolve().parent
kit=D/'kit'
def save(f,s):(kit/f).write_bytes(s.replace('\r','').replace('\n','\r\n').encode('ascii'))
save('README.TXT',(kit/'README.TXT').read_text())
for f,v in [('FOUR','4'),('EIGHT','8'),('DUAL','8 --size 256'),('RGB','rgb')]:
 save(f+'.BAT','@echo off\nBENCH.EXE --demo --preset '+v+'\nif errorlevel 1 pause\n')
files=['BENCH.EXE' ,'QUALITY.DAT','README.TXT','FOUR.BAT','EIGHT.BAT','DUAL.BAT','RGB.BAT']
def sha(f):return sha256((kit/f).read_bytes()).hexdigest()
for name, source in [('BENCH.EXE','build/CIFPROBE.EXE'), ('QUALITY.DAT','assets/QUALITY.DAT')]:
 assert (kit/name).read_bytes() == (D/source).read_bytes()
save('HASHES.TXT',''.join(sha(f)+'  '+f+'\n' for f in files))
files.append('HASHES.TXT')
out=D/'build/package'
out.mkdir(exist_ok=True)
tag='local'
if 'GITHUB_RUN_NUMBER' in os.environ:
 tag='main-'+os.environ['GITHUB_RUN_NUMBER']+'-'+os.environ['GITHUB_SHA'][:8]
dst=out/('Solstice-Benchmark-Win98-'+tag+'.zip')
with ZipFile(dst,'w',ZIP_DEFLATED,compresslevel=9) as z:
 for f in files:z.write(kit/f,f)
with ZipFile(dst) as z:
 assert z.testzip() is None and z.namelist()==files
 for f in files:assert sha256(z.read(f)).hexdigest()==sha(f)
print(dst,dst.stat().st_size,sha256(dst.read_bytes()).hexdigest())


(out/'SHA256SUMS.txt').write_bytes((sha256(dst.read_bytes()).hexdigest()+'  '+dst.name+'\n').encode('ascii'))
