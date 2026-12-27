from pathlib import Path
import os
from zipfile import ZipFile,ZIP_DEFLATED
from hashlib import sha256
D=Path(__file__).resolve().parent
kit=D/'kit'
def save(f,s):(kit/f).write_bytes(s.replace('\r','').replace('\n','\r\n').encode('ascii'))
save('README.TXT',(kit/'README.TXT').read_text())
for f,v in [('JUNGLE','4 --scene jungle'),('SKY','4 --scene sky'),('DEEP','4 --scene deep'),('CITY','4 --scene city'),('FOUR','4'),('EIGHT','8'),('DUAL','8 --size 256'),('RGB','rgb')]:
 save(f+'.BAT','@echo off\nBENCH.EXE --demo --preset '+v+'\nif errorlevel 1 pause\n')
sequence='base sky sun front glow textures clear bake lod cull blit all lean base'.split()
extras={
 'sync':'--diag sync --capture',
 'material':'--diag material',
 'cpu':'--diag cpu',
 'vq128':'--size 128 --format vq',
 'rgb128':'--size 128 --format rgb565',
 '512x384':'--mode 512x384',
 '320x240':'--mode 320x240',
}
sequence.extend(extras)
lines=['@echo off','if not exist BENCH.EXE goto stopped','if not exist QUALITY.DAT goto stopped']
for i,name in enumerate(sequence,1):
 cmd='BENCH.EXE --preset 4 --range classic --frames 72 --profile --opt '+name
 if name in extras:cmd='BENCH.EXE --preset 4 --range classic --frames 72 --profile '+extras[name]
 if name=='lean':cmd=cmd.replace('--preset 4 ','').replace('lean','all --geometry low --reflection reduced --detail off --particles 25')
 if i in (1,12):cmd+=' --capture'
 lines+=['echo Sun Vault %d of %d - %s'%(i,len(sequence),name),cmd,'if errorlevel 1 goto stopped']
lines+=['echo Completed all 21 runs. Please send the new LOGS folders.','goto end',':stopped','echo Test stopped. Keep LOGS and CURRENT.TXT.',':end']
save('TESTALL.BAT','\n'.join(lines)+'\n')
save('FAST.BAT','@echo off\nBENCH.EXE --demo --preset 4 --range classic --opt all\nif errorlevel 1 pause\n')
save('LEAN.BAT','@echo off\nBENCH.EXE --demo --range classic --opt all --geometry low --reflection reduced --detail off --particles 25\nif errorlevel 1 pause\n')
files=['LEAN.BAT','TESTALL.BAT','FAST.BAT','BENCH.EXE' ,'QUALITY.DAT','CITY.DAT','CITY.BAT','JUNGLE.BAT','JUNGLE.DAT','SKY.BAT','DEEP.BAT','SKY.DAT','DEEP.DAT','README.TXT','FOUR.BAT','EIGHT.BAT','DUAL.BAT','RGB.BAT']
# Keep DOS command lines under the Windows 98 shell limit.
batch=(kit/'TESTALL.BAT').read_bytes()
assert len(batch.splitlines())==71 and batch.count(b'\r\n')==71
assert len([line for line in batch.splitlines() if line.startswith(b'BENCH.EXE ')])==21
assert max(map(len,batch.splitlines()))<126
def sha(f):return sha256((kit/f).read_bytes()).hexdigest()
for name, source in [('JUNGLE.DAT','assets/JUNGLE.DAT'),('SKY.DAT','assets/SKY.DAT'),('DEEP.DAT','assets/DEEP.DAT'),('CITY.DAT','assets/CITY.DAT'),('BENCH.EXE','build/CIFPROBE.EXE'), ('QUALITY.DAT','assets/QUALITY.DAT')]:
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
