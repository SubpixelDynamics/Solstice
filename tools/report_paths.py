"""Summarize PATHS.BAT or the extended emulator suite. Usage: python tools/report_paths.py LOGS"""
import csv
import re
import statistics
import sys
from pathlib import Path

def analyze(folder):
    log=(folder/'RUN.LOG').read_text(errors='replace')
    opts=dict(re.findall(r'OPTION --(\w+) (\S+)',log))
    if 'phase=run_done' not in log or 'failed=0 skipped=0 aborted=0 fatal=0' not in log:
        raise ValueError(f'{folder}: incomplete flight')
    fps=list(map(float,re.findall(r'frame_fps=([.0-9]+)',log)))
    with (folder/'PROFILE.CSV').open() as f:
        profile=list(csv.DictReader(f))
    with (folder/'FRAMES.CSV').open() as f:
        frames=list(csv.reader(f))
    n=len(profile)//len(fps)
    if n not in (72,630) or len(profile)!=n*len(fps) or len(frames)!=len(profile):
        raise ValueError(f'{folder}: incomplete profile')
    times=[]
    for trial in range(1,len(fps)+1):
        rows=[float(r['prepare_ms']) for r in profile if int(r['trial'])==trial]
        if len(rows)!=n:
            raise ValueError(f'{folder}: incomplete trial')
        times.append(statistics.mean(rows))
    path=opts['path']
    check=re.search(r'PIXEL_CHECK views=(\d+) changed=(\d+) triangles_saved=(-?\d+)',log)
    if (check and (int(check[1])!=n+8 or int(check[2]))) or (path!='base' and not check):
        raise ValueError(f'{folder}: missing or failed pixel check')
    pack=re.search(r'PACKED views=(\d+) raw_bytes=(\d+) packed_bytes=(\d+) setup_ms=([.\d]+) roundtrip=ok',log)
    if path=='packed' and (not pack or int(pack[1])!=n+8):
        raise ValueError(f'{folder}: invalid replay')
    compact=re.search(r'COMPACT commands=(\d+) setup_ms=([.\d]+)',log)
    if path in ('compact','turbo') and not compact:
        raise ValueError(f'{folder}: missing command list')
    return [folder.name,opts['renderer'],opts['range'],opts['particles'],opts['present'],path,n,len(fps),
            statistics.median(fps),round(statistics.median(times),4),
            round(statistics.mean(float(row[4]) for row in frames),2),
            check[1] if check else '',check[3] if check else '',*(pack.groups()[1:3] if pack else ('','')),
            pack[4] if pack else compact[2] if compact else '',compact[1] if compact else '']

if __name__=='__main__':
    output=csv.writer(sys.stdout,lineterminator='\n')
    output.writerow('folder renderer range particles present path frames trials median_fps prepare_ms triangles checked saved raw_bytes packed_bytes setup_ms commands'.split())
    for p in sorted(Path(sys.argv[1]).glob('*/RUN.LOG')):
        if 'OPTION --path ' in p.read_text(errors='replace'):
            output.writerow(analyze(p.parent))
