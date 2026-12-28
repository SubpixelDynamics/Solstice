from pathlib import Path
import subprocess as sp, re
D=Path(__file__).resolve().parent
def run(args,code=0):
 p=sp.run([str(D/'kit/BENCH.EXE'),*args.split()],cwd=D/'kit',capture_output=True,text=True,creationflags=sp.CREATE_NO_WINDOW)
 assert p.returncode==code,(args,p.returncode,p.stdout,p.stderr)
 return p.stdout
def plan(args,code=0):
 s=run('--plan '+args,code)
 return tuple(map(int,re.fullmatch(r'(\d+)x(\d+) maps=(\d+) local=(\d+) total=(\d+) passes=(\d+)\s*',s).groups()))
for n in ['4','8','rgb']:
 print(n,plan('--preset '+n))
assert plan('--scene city --preset 4') == plan('--preset 4')
assert plan('--preset 4')==(640,480,27,1970688,3869184,1)
assert plan('--preset 8')==(640,480,54,3941376,5895168,1)
assert plan('--preset rgb')[4]<4*1024**2
count=0
for row in run('--help').splitlines()[1:-1]:
 flag,*options=row.split()
 for v in options:
  args=flag+' '+v
  if flag in ('--pvs','--path') or (flag=='--diag' and v in ('nopvs','live','earlysky')):
   args+=' --renderer accelerated'
  budget=flag=='--budget' and v!='auto' and int(v)<1925
  w,h,n,b,tot,passes=plan(args,int(budget))
  if flag=='--lights':assert n==18+int(v)
  if flag=='--detail' and v=='off':assert n==25
  if flag=='--mode':assert f'{w}x{h}'==v
  if flag=='--run':assert passes=={'single':1,'repeat':3,'stress':10}[v]
  derived={'bake':1,'sun':1,'all':2}.get(v,0) if flag=='--opt' else 0
  if (flag=='--renderer' and v!='original') or ' --renderer accelerated' in args:derived=1
  if flag=='--fill':
   assert (w,h)==(640,480) and tot<=4194304
   assert passes==(1 if v in ('material','fences') else 3)
   derived=int(v not in ('vq128','rgb128'))
  assert tot==w*h*6+b+(0 if v in ('rgb565','rgb','rgb128') else 2048*(n-derived))
  if flag=='--opt':assert tot<=4194304
  count+=1
assert plan('--profile --opt all')==plan('--opt sky --opt sun --opt front --opt glow --opt textures --opt clear --opt bake --opt lod --opt cull')
assert plan('--opt all --opt base')==plan('--preset 4')
assert plan('--size 128 --format rgb565')[4]<=4194304
assert plan('--renderer original')==plan('--preset 4')
single=plan('--renderer single')
hybrid=plan('--renderer hybrid')
assert single[2]==16 and hybrid[2]==18 and single[3]<hybrid[3]<450000
assert plan('--renderer hybrid --detail off')[2]==single[2]
invalid_args=['--renderer','--renderer fake','--renderer single --scene deep','--renderer single --preset 8','--renderer single --format rgb565','--renderer single --size 128','--renderer hybrid --mips off','--renderer hybrid --lights 3','--renderer single --opt bake','--diag bad','--diag','--opt typo','--opt sun --sets 2','--opt bake --lights 0','--opt sky --scene city','--range wrong','--scene other','--size 42','--frames 0','--preset custom','--repeats 21','--preset 1','--sets 3','--bias 16','--mode 1920x1080','--lights 6','--perspective 10','--particles 500','--budget -1','--width 1']
for arg in invalid_args:
 run('--plan '+arg,2)
for name in ['accelerated','showcase']:
 assert plan('--renderer '+name)[4]<4194304
assert plan('--diag replay --frames 72 --renderer accelerated')==plan('--renderer accelerated')
assert plan('--tracebind --renderer accelerated --present blit')==plan('--renderer accelerated')
assert plan('--renderer accelerated --checkpixels --frames 72')==plan('--renderer accelerated')
assert plan('--renderer accelerated --path turbo --selfcheck')==plan('--renderer accelerated')
for diag in ('material','sync'):
 assert plan('--renderer accelerated --path lean --diag '+diag)==plan('--renderer accelerated')
for path in ('stone','tide','veil','pulse'):
 assert plan('--renderer accelerated --path '+path)==plan('--renderer accelerated --path dawn')
invalid_paths=['--renderer showcase --path pulse','--renderer accelerated --path pulse --frames 100',
                '--renderer showcase --path veil','--renderer accelerated --path tide --particles 400',
                '--renderer accelerated --path stone --reflection off','--fill','--fill missing','--fill crop --frames 630','--fill p1 --selfcheck','--selfcheck','--renderer accelerated --selfcheck --checkpixels','--renderer accelerated --path lean --diag replay','--path','--path invalid','--path live','--renderer accelerated --path packed --frames 73',
                '--renderer accelerated --path live --pvs geometry','--pvs','--pvs invalid','--checkpixels','--checkpixels --renderer accelerated --mode 320x240',
                '--checkpixels --renderer accelerated --frames 99','--checkpixels --renderer showcase --diag cpu',
                '--checkpixels --renderer showcase --pvs base','--present','--present skip','--present flip --opt blit','--tracebind --diag prepare','--batch 49','--target 50','--zclear','--zclear invalid','--diag prepare --capture','--diag replay','--diag nopvs','--renderer accelerated --diag replay --frames 73','--diag live --renderer hybrid']
for invalid in invalid_paths:
 run('--plan '+invalid,2)
print('PASS',count,'settings,',len(invalid_args)+len(invalid_paths),'rejection cases')

