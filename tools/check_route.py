"""Rebuild the route in an empty working directory, leaving source inputs untouched."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory(dir=root / 'build') as scratch:
    tmp = Path(scratch)
    (tmp / 'assets').mkdir()
    (tmp / 'src').mkdir()
    subprocess.run([str(root / 'build/compile_route.exe')], cwd=tmp, check=True)
    for name in ('assets/ROUTE.DAT', 'src/route_id.h'):
        if (tmp / name).read_bytes() != (root / name).read_bytes():
            raise SystemExit(f'Route regeneration mismatch in {name}')
