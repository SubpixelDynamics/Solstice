"""Summarize LIVE5.BAT, SEVEN.BAT, PATHS.BAT, CLIP.BAT or the extended emulator suite. Usage: python tools/report_paths.py LOGS"""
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
    if not fps:
        raise ValueError(f'{folder}: missing timing')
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
    vs_turbo=path in ('indexed','batch','light','topology','materials','x87','quads','six','seven','sprint')
    vs_sprint=path in ('core','thin','rim','fan','dense','lean','rush')
    if path=='sprint' and 'PIXEL_REFERENCE' not in log and '--checkpixels' not in log:
        vs_turbo=False
    if vs_sprint and 'PIXEL_REFERENCE sprint' not in log:
        raise ValueError(f'{folder}: wrong pixel reference')
    if vs_turbo and 'PIXEL_REFERENCE turbo' not in log:
        raise ValueError(f'{folder}: wrong pixel reference')
    counts=re.search(r'INDEXED pairs=(\d+) native=(\d+)',log)
    if path in ('quads','seven') and (not counts or not int(counts[2])):
        raise ValueError(f'{folder}: native quads missing')
    if path in ('indexed','six') and (not counts or not int(counts[1])):
        raise ValueError(f'{folder}: indexed pairs missing')
    check=re.search(r'PIXEL_CHECK views=(\d+) changed=(\d+) triangles_saved=(-?\d+)',log)
    if (check and (int(check[1])!=n+8 or int(check[2]))) or ((vs_turbo or path not in ('base','turbo','sprint')) and not check):
        raise ValueError(f'{folder}: missing or failed pixel check')
    pack=re.search(r'PACKED views=(\d+) raw_bytes=(\d+) packed_bytes=(\d+) setup_ms=([.\d]+) roundtrip=ok',log)
    if path=='packed' and (not pack or int(pack[1])!=n+8):
        raise ValueError(f'{folder}: invalid replay')
    compact=re.search(r'COMPACT commands=(\d+) setup_ms=([.\d]+)',log)
    if (vs_turbo or vs_sprint or path in ('compact','turbo','sprint')) and not compact:
        raise ValueError(f'{folder}: missing command list')
    work=re.search(r'WORKSET count=(\d+) bytes=(\d+)',log)
    free=re.search(r'RESIDENT total=\d+ free=(\d+)',log)
    if vs_sprint and (int(check[3])<0 or (path in ('rim','fan','dense','lean') and int(check[3]))):
        raise ValueError(f'{folder}: unexpected triangle count')
    if (vs_sprint or path=='sprint') and (not work or not free):
        raise ValueError(f'{folder}: missing memory log')
    if vs_turbo and (not work or not free or int(check[3])!=0):
        raise ValueError(f'{folder}: missing memory log or changed triangle count')
    return [folder.name,opts['renderer'],opts['range'],opts['particles'],opts['present'],path,n,len(fps),
            statistics.median(fps),round(statistics.median(times),4),
            round(statistics.mean(float(row[4]) for row in frames),2),
            check[1] if check else '',check[3] if check else '',*(pack.groups()[1:3] if pack else ('','')),
            pack[4] if pack else compact[2] if compact else '',compact[1] if compact else '',
            'sprint' if vs_sprint else 'turbo' if vs_turbo else 'base' if check else '',*(counts.groups() if counts and path!='sprint' else ('','')),
            *(work.groups() if work else ('','')),free[1] if free else '']

if __name__=='__main__':
    output=csv.writer(sys.stdout,lineterminator='\n')
    output.writerow('folder renderer range particles present path frames trials median_fps prepare_ms triangles checked saved raw_bytes packed_bytes setup_ms commands reference indexed_pairs native_quads textures workset_bytes free_vram'.split())
    failed=False
    for p in sorted(Path(sys.argv[1]).glob('*/RUN.LOG')):
        if 'OPTION --path ' in p.read_text(errors='replace'):
            try:
                output.writerow(analyze(p.parent))
            except (ValueError,KeyError,OSError) as exc:
                print(exc,file=sys.stderr)
                failed=True
    sys.exit(int(failed))
