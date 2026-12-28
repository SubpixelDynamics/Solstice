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
for name in ('single','hybrid','original'):
 save(name.upper()+'.BAT','@echo off\nBENCH.EXE --demo --preset 4 --renderer '+name+' --profile\nif errorlevel 1 pause\n')
def batch16(names,frames):
 lines=['@echo off','if not exist PRELIT.DAT goto stopped']
 for mode in names:
  lines+=['echo Sun Vault '+mode,'BENCH.EXE '+('--demo ' if frames==630 else '')+'--preset 4 --range classic --profile --frames '+str(frames)+' --renderer '+mode+(' --capture' if mode=='hybrid' else ''),'if errorlevel 1 goto stopped']
 assert max(map(len,lines))<126
 return '\n'.join(lines+['goto end',':stopped','echo Test stopped. Keep LOGS and CURRENT.TXT.',':end',''])
save('PAIR.BAT',batch16(['original','single'],630))
save('TEST16.BAT',batch16(['original','single','hybrid','single --diag material','original --diag material','single --diag sync','single --diag cpu','single --mode 512x384','single --mode 320x240'],72))
def suite17(name, commands):
 lines=['@echo off','if not exist BENCH.EXE goto stopped']
 for i,cmd in enumerate(commands,1):
  lines+=['echo Flight %d of %d'%(i,len(commands)),cmd,'if errorlevel 1 goto stopped']
 lines+=['goto end',':stopped','echo Test stopped. Keep LOGS and CURRENT.TXT.',':end','']
 assert max(map(len,lines))<126
 save(name+'.BAT','\n'.join(lines))
modes=['original','hybrid','accelerated','showcase']
for name,mode in zip(['ACCEL','SHOWCASE'],modes[2:]):
 suite17(name,['BENCH.EXE --demo --profile --renderer '+mode])
suite17('FOUR17',['BENCH.EXE --demo --profile --range classic --renderer '+m for m in modes])
base17='BENCH.EXE --profile --frames 72 --range classic --renderer '
accel=base17+'accelerated'
suite17('PATHS',['BENCH.EXE --profile --frames 72 --renderer accelerated --present blit --path '+mode+
 (' --checkpixels' if mode!='base' else '')+(' --capture' if mode in ('base','live','packed') else '')
 for mode in ['base','triangles','reflections','rings','sprites','live','packed']])
# Independent processes keep running after an image check fails. Record
# errors separately so a later successful flight cannot hide them.
def collect(name, commands):
 lines=['@echo off','if not exist BENCH.EXE goto end','echo Flight failures > '+name+'.TXT']
 for i,cmd in enumerate(commands,1):
  lines+=['echo Flight %d of %d'%(i,len(commands)),cmd,'if errorlevel 1 echo Flight %d failed >> %s.TXT'%(i,name)]
 save(name+'.BAT','\n'.join(lines+[':end','']))
import re
fill_cases=re.findall(r'"([a-z0-9]+)"',(D/'src/fillnames.h').read_text())[1:]
assert fill_cases[0]=='control' and len(set(fill_cases))==len(fill_cases)==41
collect('TEST110',['BENCH.EXE --fill '+case for case in fill_cases])
short='BENCH.EXE --renderer accelerated --present blit --frames 72 --profile --path '
# Time both paths independently even if the hardware repeatability test fails.
collect('PULSE',[short+mode+' --repeats 3 --capture' for mode in ('veil','pulse')]+
                [short+'veil --selfcheck',short+'pulse --checkpixels'])
save('FLYPULSE.BAT','@echo off\nBENCH.EXE --renderer accelerated --present blit --frames 630 --profile --path pulse\n')
collect('VEIL',[short+mode+' --repeats 3' for mode in ('dawn','stone','tide','veil')]+
               [short+'dawn --selfcheck']+[short+mode+' --checkpixels' for mode in ('stone','tide','veil')])
save('FLYVEIL.BAT','@echo off\nBENCH.EXE --renderer accelerated --present blit --frames 630 --profile --path veil\n')
collect('DAWN',[short+'swift --repeats 3 --capture',short+'dawn --repeats 3 --capture',
                short+'swift --selfcheck',short+'dawn --checkpixels'])
save('FLYDAWN.BAT','@echo off\nBENCH.EXE --renderer accelerated --present blit --frames 630 --profile --path dawn\n')
collect('SUBMIT',[short+mode+' --repeats 3'+(' --capture' if mode in ('lean','swift') else '')+
 (' --checkpixels' if mode!='lean' else '') for mode in ('lean','trim','weld','swift')]+
 [short+'lean --diag '+d for d in ('material','sync')])
collect('RECHECK',[short+mode+' --selfcheck' for mode in ('base','turbo')]+
 [short+mode+' --repeats 3' for mode in ('base','turbo','indexed','x87','sprint','lean','swift')])
suite17('LIVE5',['BENCH.EXE --renderer accelerated --present blit --frames 72 --profile --path '+mode+
 ' --repeats 3'+(' --capture' if mode in ('sprint','lean','rush') else '')+(' --checkpixels' if mode!='sprint' else '')
 for mode in ['sprint','core','thin','rim','fan','dense','lean','rush']])
suite17('TEST19',['BENCH.EXE --renderer accelerated --present blit --frames 72 --profile --path '+mode+
 ' --repeats 3'+(' --capture' if mode in ('turbo','sprint') else '')+(' --checkpixels' if mode!='turbo' else '')
 for mode in ['turbo','indexed','x87','sprint']])
suite17('SPRINT',['BENCH.EXE --renderer accelerated --present blit --frames 630 --profile --path sprint --checkpixels'])
suite17('SEVEN',['BENCH.EXE --renderer accelerated --present blit --frames 72 --profile --path '+mode+
 ' --repeats 3'+(' --capture' if mode in ('turbo','six','sprint') else '')+(' --checkpixels' if mode!='turbo' else '')
 for mode in ['turbo','indexed','batch','light','topology','materials','x87','six','sprint','quads','seven']])
suite17('CLIP',['BENCH.EXE --renderer accelerated --present blit --frames 72 --profile --repeats 3 --path '+mode+
 (' --checkpixels' if mode!='base' else '')+(' --capture' if mode in ('base','live','turbo') else '')
 for mode in ['base','live','interior','edges','mirror','compact','turbo']])
suite17('CULL',[accel+' --pvs '+mode for mode in [
 'base --capture','geometry --checkpixels','particles --checkpixels',
 'both --capture --checkpixels','base --particles 400','both --particles 400 --checkpixels']])
suite17('BIND',[accel+' --present '+mode+extra for extra in [' --capture',' --tracebind'] for mode in ['flip','blit']])
suite17('TEST18',[base17+m for m in ['original','single','hybrid']]+[
 accel+' --zclear async --capture',base17+'showcase',
 accel+' --zclear lock --capture',accel+' --diag cpu',accel+' --particles 400'])
suite17('TEST17',[base17+m+(' --capture' if m in modes[2:] else '') for m in modes]+[accel+' '+x for x in [
 '--diag prepare','--diag replay','--diag flat','--diag opaque','--diag noz',
 '--diag nopvs --capture','--diag live --capture','--diag earlysky','--diag material',
 '--batch 48','--batch 192','--batch 1536','--perspective 0','--perspective 9',
 '--mode 512x384','--mode 400x300','--mode 320x240']])
for name,kind in [('TL17','tl'),('MESH17','mesh')]:
 suite17(name,[accel+' --diag '+kind+' --capture'])
lines=['@echo off']
for i,size in enumerate(['640x480','512x384','400x300']):
 lines += [accel+' --mode '+size+' --target 20','if errorlevel 5 goto end','if errorlevel 4 goto next'+str(i),'if errorlevel 1 goto end','BENCH.EXE --demo --profile --renderer accelerated --range classic --mode '+size,'goto end',':next'+str(i)]
lines += ['BENCH.EXE --demo --profile --renderer accelerated --range classic --mode 320x240',':end','']
save('AUTO17.BAT','\n'.join(lines))
save('RANK110.PY',(D/'tools/rank110.py').read_text())
files=['PULSE.BAT','FLYPULSE.BAT','VEIL.DAT','VEIL.BAT','FLYVEIL.BAT','DAWN.BAT','FLYDAWN.BAT','RANK110.PY','TEST110.BAT','RECHECK.BAT','SUBMIT.BAT','LIVE5.BAT','TEST19.BAT','SPRINT.BAT','SEVEN.BAT','CLIP.BAT','PATHS.BAT','CULL.BAT','BIND.BAT','TEST18.BAT','ROUTE.DAT','VAULT17.DAT','ACCEL.BAT','SHOWCASE.BAT','FOUR17.BAT','TEST17.BAT','TL17.BAT','MESH17.BAT','AUTO17.BAT','PRELIT.DAT','SINGLE.BAT','HYBRID.BAT','ORIGINAL.BAT','PAIR.BAT','TEST16.BAT','LEAN.BAT','TESTALL.BAT','FAST.BAT','BENCH.EXE' ,'QUALITY.DAT','CITY.DAT','CITY.BAT','JUNGLE.BAT','JUNGLE.DAT','SKY.BAT','DEEP.BAT','SKY.DAT','DEEP.DAT','README.TXT','FOUR.BAT','EIGHT.BAT','DUAL.BAT','RGB.BAT']
# Keep DOS command lines under the Windows 98 shell limit.
batch=(kit/'TESTALL.BAT').read_bytes()
assert len(batch.splitlines())==71 and batch.count(b'\r\n')==71
assert len([line for line in batch.splitlines() if line.startswith(b'BENCH.EXE ')])==21
assert max(map(len,batch.splitlines()))<126
def sha(f):return sha256((kit/f).read_bytes()).hexdigest()
for name, source in [('VEIL.DAT','assets/VEIL.DAT'),('ROUTE.DAT','assets/ROUTE.DAT'),('VAULT17.DAT','assets/VAULT17.DAT'),('PRELIT.DAT','assets/PRELIT.DAT'),('JUNGLE.DAT','assets/JUNGLE.DAT'),('SKY.DAT','assets/SKY.DAT'),('DEEP.DAT','assets/DEEP.DAT'),('CITY.DAT','assets/CITY.DAT'),('BENCH.EXE','build/CIFPROBE.EXE'), ('QUALITY.DAT','assets/QUALITY.DAT')]:
 assert (kit/name).read_bytes() == (D/source).read_bytes()
for name in files:
 if name.endswith('.BAT'):
  raw=(kit/name).read_bytes()
  assert b'\n' not in raw.replace(b'\r\n',b'') and max(map(len,raw.splitlines()))<126,name
for name,runs in [('LIVE5',8),('TEST19',4),('SPRINT',1),('SEVEN',11),('CLIP',7),('PATHS',7),('CULL',6),('BIND',4),('TEST18',8),('FOUR17',4),('TEST17',21),('TL17',1),('MESH17',1)]:
 data=(kit/(name+'.BAT')).read_bytes()
 assert data.count(b'BENCH.EXE --')==runs and data.count(b'if errorlevel 1 goto stopped')==runs
test110=(kit/'TEST110.BAT').read_bytes()
assert test110.count(b'BENCH.EXE --fill ')==test110.count(b'if errorlevel 1 echo')==len(fill_cases)
assert b'goto stopped' not in test110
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
