"""Verify that either range independently produces the shipped bank."""
from pathlib import Path
import shutil
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory(dir=root / 'build') as scratch:
    tmp = Path(scratch)
    for source in ('build/compile_vis.exe', 'assets/ROUTE.DAT'):
        shutil.copy(root / source, tmp)
    subprocess.run([str(tmp / 'compile_vis.exe')], cwd=tmp, check=True)
    if (tmp / 'VEIL.DAT').read_bytes() != (root / 'assets/VEIL.DAT').read_bytes() * 2:
        raise SystemExit('Veil regeneration mismatch')
