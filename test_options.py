from pathlib import Path
import subprocess as sp, re, os
from package import COMMAND
D=Path(__file__).resolve().parent
kit=Path(os.environ.get('SOLSTICE_KIT',D/'assets'))
exe=kit/'BENCH.EXE' if 'SOLSTICE_KIT' in os.environ else D/'build/CIFPROBE.EXE'
def run(args,code=0):
 p=sp.run([str(exe),*args.split()],cwd=kit,capture_output=True,text=True,creationflags=sp.CREATE_NO_WINDOW)
 assert p.returncode==code,(args,p.returncode,p.stdout,p.stderr)
 return p.stdout
def plan(args,code=0):
 s=run('--plan '+args,code)
 return tuple(map(int,re.fullmatch(r'(\d+)x(\d+) maps=(\d+) local=(\d+) total=(\d+) passes=(\d+)\s*',s).groups()))
default = (640,480,17,420864,2296832,1)
assert plan('') == plan('--go') == plan('--preset 4') == plan(COMMAND.split(' ',1)[1]) == default
assert plan('--preset 8') == (640,480,33,797696,2706432,1)
assert plan('--preset rgb')[4] < 4194304
assert plan('--size 128 --format rgb565')[4] <= 4194304
assert plan('--diag replay --frames 72') == default
help_text=run('--help')
assert '--renderer' not in help_text and '--opt ' not in help_text
count=0
for row in help_text.splitlines()[1:-1]:
 flag,*options=row.split()
 for v in options:
  args=flag+' '+v
  if flag=='--lights' and v!='9':
   run('--plan '+args,2)
   args+=' --scene city'
  budget=flag=='--budget' and v!='auto' and int(v)*1024<default[3]
  w,h,n,b,tot,passes=plan(args,int(budget))
  if flag=='--lights' and v!='9':assert n==18+int(v)
  if flag=='--detail' and v=='off':assert n==15
  if flag=='--mode':assert f'{w}x{h}'==v
  if flag=='--run':assert passes=={'single':1,'repeat':3,'stress':10}[v]
  other_scene='--scene ' in args and '--scene vault' not in args
  assert tot==w*h*6+b+(0 if v in ('rgb565','rgb') else 2048*(n-int(not other_scene))),args
  count+=1
invalid=['--renderer','--opt all','--diag bad','--diag','--range wrong','--scene other','--size 42','--frames 0','--preset custom','--repeats 21','--preset 1','--sets 3','--bias 16','--mode 1920x1080','--lights 6','--perspective 10','--particles 500','--budget -1','--width 1','--batch 49','--target 50','--zclear','--zclear invalid','--diag prepare --capture','--diag replay','--diag replay --frames 73','--diag live --scene city']
invalid+=['--renderer '+name for name in ('original','single','hybrid','accelerated','showcase','fake')]
for arg in invalid:
 run('--plan '+arg,2)
print('PASS',count,'settings and',len(invalid),'rejection cases')
