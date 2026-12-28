"""Build, stage and test the exact kit that will go into the release."""
from pathlib import Path
import os
import tempfile
from zipfile import ZipFile
from package import package
import subprocess
import sys

root = Path(__file__).resolve().parent
os.chdir(root)
for var, rel in [('CIFVSDIR', 'VC6-SP6'), ('CIFSDK', 'ATI-SDK/include'),
                 ('CIFDX', 'DirectX-SDK/include/directx/5.0')]:
    path = root.parent / rel
    if not path.is_dir():
        path = root.parent.parent / rel
    os.environ.setdefault(var, str(path))
subprocess.run(['cmd.exe', '/d', '/c', 'build.cmd'], check=True)
subprocess.run(['cmd.exe', '/d', '/c', r'tools\check_submission.cmd'], check=True)
with tempfile.TemporaryDirectory(dir=root/'build') as tmp:
    with ZipFile(package()) as release:
        release.extractall(tmp)
    subprocess.run([sys.executable, 'test_options.py'], check=True,
                   env=dict(os.environ, SOLSTICE_KIT=tmp))
