"""Solstice 1.10. Run on a modern host with Python 3.9+, no dependencies."""
import argparse
import csv
import io
from pathlib import Path, PurePosixPath
import re
from statistics import mean, median
import zipfile

CASES = """control locktest nodithertest fencetest local bands large prepass
crop corners reject hidden walls bilinear nearest miplinear fxfilter waterfilter
wallfilter affinefx lockclear cpuclear flip waterz addfx nodither
p0 p1 p2 p3 p4 p5 p6 p7 p8 p9 blendfast material fences vq128 rgb128""".split()
CONTROL = set(CASES[:4])
OTHER = set(CASES[-4:])
FIELDS = """group rank case fps delta_pct changed pct mae peak views saved reference_area
candidate_area rejected split children prepare_ms opaque_ms water_fx_ms end_ms sync_ms
present_ms draw_calls state_calls texture_bytes free_vram trials folder issue""".split()


def runs(path):
    if path.is_dir():
        for p in sorted(path.rglob('RUN.LOG')):
            yield p.parent.name, lambda f: (p.parent/f).read_bytes()
    else:
        with zipfile.ZipFile(path) as z:
            for p in sorted(map(PurePosixPath, z.namelist())):
                if p.name.upper() == 'RUN.LOG':
                    yield p.parent.name, lambda f: z.read(str(p.parent/f))


def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def parse(name, log, read):
    def find(pattern):
        match = re.search(pattern, log)
        require(match, 'missing '+pattern.split()[0])
        return match.groups()

    require('phase=run_done' in log and 'failed=0 skipped=0 aborted=0 fatal=0' in log
            and 'ERROR id=' not in log, 'failed, skipped or incomplete')
    build, = find(r'version=solbench-1\.10 .*build_id=(\w+)')
    machine = (build, find(r'CPU architecture=(.+?) RAM_free='), find(r'DLL CIF version=(\S+)'),
               find(r'DISPLAY_MASKS (.+)'))
    opts = dict(re.findall(r'OPTION --(\w+) (\S+)', log))
    require(opts['mode']=='640x480' and opts['range']=='extended' and
            opts['present']==('flip' if name=='flip' else 'blit'), 'unexpected configuration')
    diag = name in ('material','fences')
    n = 1 if diag else 3
    require(opts['diag']=={'fences':'sync','material':'material'}.get(name,'off'), 'wrong diagnostic')
    require('frames=72 repeats='+str(n)+' ' in log, 'unexpected trials')
    if name in ('vq128','rgb128'):
        require(opts['size']=='128' and opts['renderer']=='original' and
                opts['format']==('vq' if name=='vq128' else 'rgb565'), 'format pair mismatch')
    else:
        require(opts['renderer']=='accelerated' and opts['path']=='swift' and
                opts['particles']=='100' and opts['format']=='vq', 'wrong renderer')
    fps = list(map(float,re.findall(r'frame_fps=([.0-9]+)',log)))
    require(len(fps)==n and min(fps)>0, 'missing timing')
    profile = list(csv.DictReader(io.StringIO(read('PROFILE.CSV').decode('ascii'))))
    frames = list(csv.reader(io.StringIO(read('FRAMES.CSV').decode('ascii'))))
    require(len(profile)==len(frames)==72*n, 'truncated CSV')
    for i,(p,f) in enumerate(zip(profile,frames)):
        expected = (i//72+1,i%72)
        require((int(p['trial']),int(p['frame']))==expected==tuple(map(int,f[1:3])), 'frame order')
    for t in range(n):
        elapsed = sum(float(f[3]) for f in frames[t*72:t*72+72])
        require(elapsed>0 and abs(72000/elapsed-fps[t])<.01, 'FPS inconsistent with frame times')
    row = dict(case=name,group='diagnostic' if name in OTHER else 'control' if name in CONTROL else 'pending',
               trials=' '.join(map(str,fps)), fps=median(fps), machine=machine)
    for k in FIELDS[FIELDS.index('prepare_ms'):FIELDS.index('texture_bytes')]:
        row[k] = round(mean(float(p[k]) for p in profile),5)
    row['texture_bytes'], = find(r'WORKSET count=\d+ bytes=(\d+)')
    row['free_vram'], = find(r'RESIDENT total=\d+ free=(\d+)')
    if diag:
        require(len(read('FENCES.CSV' if name=='fences' else 'MATERIAL.CSV'))>100,'missing diagnostic')
    if name in OTHER:
        return row
    views,changed,saved = map(int,find(r'PIXEL_CHECK views=(\d+) changed=(\d+) triangles_saved=(-?\d+)'))
    require(views==80 and 0<=changed<=80*640*480, 'invalid coverage')
    require('PIXEL_REFERENCE '+('self' if name in CONTROL else 'swift') in log,'wrong reference')
    require(changed==sum(map(int,re.findall(r'PIXEL_COUNT index=\d+ changed=(\d+)',log))), 'pixel total')
    mae,peak = find(r'FILL_ERROR mae=([\d.]+) peak=(\d+)')
    require((changed==0)==(float(mae)==0)==(int(peak)==0), 'inconsistent error')
    row.update(views=views, changed=changed, pct=round(changed*100/(views*640*480),6),
               saved=saved, mae=float(mae), peak=int(peak))
    area = find(r'FILL_AREA reference=([\d.]+) candidate=([\d.]+) rejected=(\d+) split=(\d+) children=(\d+)')
    row.update(zip('reference_area candidate_area rejected split children'.split(),area))
    return row


def rank(rows):
    valid = [r for r in rows if r['group']!='failed']
    require(len({r['machine'] for r in valid})<=1,'different builds or machines, use separate reports')
    ref = next((r for r in valid if r['case']=='control'),None)
    stable = ref is not None and ref['changed']==0
    for r in valid:
        if r['group']!='pending':
            continue
        if not ref or r['texture_bytes']!=ref['texture_bytes'] or int(r['free_vram'])<int(ref['free_vram']):
            r.update(group='excluded',issue='missing reference or memory mismatch')
            continue
        r['delta_pct'] = round(100*(r['fps']/ref['fps']-1),3)
        if r['changed']:
            r['group']='quality'
            if not stable:
                r['issue']='noisy reference, error includes run variation'
        elif stable:
            r['group']='exact'
        else:
            r.update(group='excluded',issue='self-check failed, zero observed differences')
    exact = sorted((r for r in valid if r['group']=='exact'),key=lambda r:-r['fps'])
    for i,r in enumerate(exact,1):
        r['rank']=i
    # Pareto layers avoid inventing a fixed exchange rate between FPS and error.
    remaining = [r for r in valid if r['group']=='quality']
    tier = 1
    while remaining:
        front = [r for r in remaining if not any(
            q['fps']>=r['fps'] and q['mae']<=r['mae'] and
            (q['fps']>r['fps'] or q['mae']<r['mae']) for q in remaining)]
        for r in front:
            r['rank']=tier
            remaining.remove(r)
        tier += 1
    return stable


def main():
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('sources',type=Path,nargs='+',help='LOGS folder or ZIP from a single battery')
    cli.add_argument('-o',type=Path,default=Path('RANK110.CSV'))
    args=cli.parse_args()
    rows=[]
    seen=set()
    for source in args.sources:
        for folder,read in runs(source):
            log=read('RUN.LOG').decode('latin1').replace('\r','')
            m=re.search(r'FILL case=(\w+)',log) or re.search(r'ARG \d+ --fill\nARG \d+ (\w+)',log)
            if not m:
                continue
            name=m[1]
            require(name in CASES and name not in seen,'unexpected or duplicate case '+name+'; use one battery')
            seen.add(name)
            try:
                row=parse(name,log,read)
            except (ValueError,KeyError,OSError,IndexError) as e:
                row=dict(case=name,group='failed',issue=str(e))
            rows.append(dict(row,folder=folder))
    require(rows,'no 1.10 fill logs')
    for name in CASES:
        if name not in seen:
            rows.append(dict(case=name,group='failed',issue='missing'))
    stable=rank(rows)
    if not stable:
        print('Swift repeatability unconfirmed. Exact ranking withheld.')
    with args.o.open('w',newline='',encoding='utf-8') as f:
        out=csv.DictWriter(f,fieldnames=FIELDS,extrasaction='ignore')
        out.writeheader()
        for group,title in [('exact','Pixel-perfect by median FPS'),('quality','Quality-adjusted tiers by FPS and RGB error'),
                            ('control','Same-path checks'),('diagnostic','Separate diagnostics'),
                            ('excluded','Excluded'),('failed','Failed or missing')]:
            ordered=sorted((r for r in rows if r['group']==group),
                           key=lambda r:(r.get('rank',0),-r.get('fps',0)))
            if ordered:
                print('\n'+title)
            for r in ordered:
                out.writerow(r)
                print('%3s %-14s %8s FPS  changed %9s  MAE %11s  %s' % (
                    r.get('rank',''),r['case'],r.get('fps',''),r.get('changed',''),
                    r.get('mae',''),r.get('issue','')))
    return int(any(r['group']=='failed' for r in rows))


if __name__=='__main__':
    raise SystemExit(main())
