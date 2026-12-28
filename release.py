"""Build, stage and test the exact kit that will go into the release."""
from pathlib import Path
import os
import shutil
import subprocess
import sys

root = Path(__file__).resolve().parent
os.chdir(root)
for var, rel in [('CIFVSDIR', 'VC6-SP6'), ('CIFSDK', 'ATI-SDK/include'),
                 ('CIFDX', 'DirectX-SDK/include/directx/5.0')]:
    os.environ.setdefault(var, str(root.parent / rel))
subprocess.run(['cmd.exe', '/d', '/c', 'build.cmd'], check=True)
subprocess.run(['cmd.exe', '/d', '/c', r'tools\test_route.cmd'], check=True)
shutil.copyfile('build/CIFPROBE.EXE', 'kit/BENCH.EXE')
for name in ('VEIL.DAT','ROUTE.DAT','VAULT17.DAT','PRELIT.DAT','JUNGLE.DAT','SKY.DAT','DEEP.DAT'):
    shutil.copyfile('assets/'+name,'kit/'+name)
shutil.copyfile('assets/CITY.DAT', 'kit/CITY.DAT')
shutil.copyfile('assets/QUALITY.DAT', 'kit/QUALITY.DAT')
for script in ('test_options.py', 'package.py'):
    subprocess.run([sys.executable, script], check=True)
