"""Read a LOGS directory or tester ZIP. Keep failed runs and diagnostics distinct."""
import csv
from io import StringIO
from pathlib import Path, PurePosixPath
import re
from statistics import mean, median
import sys
import zipfile


def runs(root):
    if root.is_dir():
        for p in sorted(root.rglob('RUN.LOG')):
            yield p.parent.name, lambda name: (p.parent/name).read_bytes()
    else:
        with zipfile.ZipFile(root) as z:
            for p in sorted(map(PurePosixPath,z.namelist())):
                if p.name.upper() == 'RUN.LOG':
                    yield p.parent.name, lambda name: z.read(str(p.parent/name))


def analyze(folder, read):
    log = read('RUN.LOG').decode('latin1').replace('\r','')
    opts = dict(re.findall(r'OPTION --(\w+) (\S+)',log))
    get = lambda key: opts.get(key,'')
    check = re.search(r'PIXEL_CHECK views=(\d+) changed=(\d+) triangles_saved=(-?\d+)',log)
    ref = re.search(r'PIXEL_REFERENCE (\w+)',log)
    fps = list(map(float,re.findall(r'frame_fps=([.0-9]+)',log)))
    n = re.search(r'BENCH preset=\S+ frames=(\d+)',log)
    expected = int(n[1]) if n else 0
    checked = '--checkpixels' in log or '--selfcheck' in log or bool(check)
    result = 'unchecked'
    if 'phase=aborted' in log:
        result = 'aborted'
    elif check and int(check[2]):
        result = 'pixel difference'
    elif checked and (not check or int(check[1]) != expected+8):
        result = 'incomplete check'
    elif 'failed=0 skipped=0 aborted=0 fatal=0' not in log or 'phase=run_done' not in log or not fps:
        result = 'incomplete'
    elif get('diag') not in ('off',''):
        result = 'diagnostic'
    elif check:
        result = 'self' if ref and ref[1]=='self' else 'matched'
    try:
        profile = list(csv.DictReader(StringIO(read('PROFILE.CSV').decode('latin1').replace('\r',''))))
    except (KeyError, FileNotFoundError):
        profile = []
    stats = []
    for key in 'prepare_ms opaque_ms water_fx_ms end_ms sync_ms draw_calls state_calls'.split():
        stats.append(round(mean(float(row[key]) for row in profile),5) if profile else '')
    memory = re.search(r'WORKSET count=(\d+) bytes=(\d+)',log)
    free = re.search(r'RESIDENT total=\d+ free=(\d+)',log)
    return [folder, *(get(k) for k in ('mode','range','renderer','path','present','diag','batch','particles')),
            expected,len(fps),result,ref[1] if ref else 'base' if check else '',
            *(check.groups() if check else ('','','')),median(fps) if fps and result in ('unchecked','self','matched') else '',
            *stats, memory[2] if memory else '',free[1] if free else '']


if __name__ == '__main__':
    output = csv.writer(sys.stdout,lineterminator='\n')
    output.writerow(('folder mode range renderer path present diag batch particles frames trials result reference '
                     'checked changed saved median_fps prepare_ms opaque_ms water_fx_ms end_ms sync_ms '
                     'draw_calls state_calls texture_bytes free_vram').split())
    for folder, read in runs(Path(sys.argv[1])):
        output.writerow(analyze(folder,read))
