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
assert plan('--preset 4')==(640,480,27,1970688,3869184,1)
assert plan('--preset 8')==(640,480,54,3941376,5895168,1)
assert plan('--preset rgb')[4]<4*1024**2
count=0
for row in run('--help').splitlines()[1:-1]:
 flag,*options=row.split()
 for v in options:
  args=flag+' '+v
  budget=flag=='--budget' and v!='auto' and int(v)<1925
  w,h,n,b,tot,passes=plan(args,int(budget))
  if flag=='--lights':assert n==18+int(v)
  if flag=='--detail' and v=='off':assert n==25
  if flag=='--mode':assert f'{w}x{h}'==v
  if flag=='--run':assert passes=={'single':1,'repeat':3,'stress':10}[v]
  assert tot==w*h*6+b+(0 if v=='rgb565' or v=='rgb' else 2048*n)
  count+=1
for arg in ['--size 42','--frames 0','--preset custom','--repeats 21','--preset 1','--sets 3','--bias 16','--mode 1920x1080','--lights 6','--perspective 10','--particles 500','--budget -1','--width 1']:
 run('--plan '+arg,2)
print('PASS',count,'settings, 13 rejection cases')

