"""Summarize one TESTALL.BAT sequence with the Python standard library."""
import argparse
import csv
import math
import re
from pathlib import Path

SEQUENCE = [('base',0),('sky',1),('sun',2),('front',4),('glow',8),
            ('textures',16),('clear',32),('bake',64),('lod',128),('cull',256),
            ('blit',512),('all',511),('lean',511),('base',0),
            ('sync',0),('material',0),('cpu',0),('vq128',0),('rgb128',0),
            ('512x384',0),('320x240',0)]
INTRUSIVE = ('sync','material','cpu')

def require(ok, message):
    if not ok:
        raise ValueError(message)

def table(path):
    with path.open(newline='') as f:
        return list(csv.DictReader(f))

def read(folder, label, mask, renderer="original", frames_expected=72):
    log = (folder/'RUN.LOG').read_text(errors='replace')
    opts = dict(re.findall(r'OPTION --(\w+) (\S+)', log))
    require(re.search(r'version=solbench-1\.(?:[567]|8(?:-dev)?|9) ',log) and opts.get('renderer','original')==renderer and
            'failed=0 skipped=0 aborted=0 fatal=0' in log, 'incomplete run')
    expected = dict(mask=str(mask), scene='vault', range='classic', preset='4',
                    mode='640x480', profile='1')
    expected.update(diag=label if label in INTRUSIVE else 'off',format='vq',
                    size='512',mips='on',bias='8',perspective='3',geometry='high',
                    detail='on',reflection='full',particles='100',lights='9',fog='on',sets='1')
    if renderer!='original':
        expected.update(detail='on' if renderer=='hybrid' else 'off',reflection='reduced')
    if label in ('512x384','320x240'):
        expected.update(preset='custom',mode=label)
    elif label in ('vq128','rgb128'):
        expected.update(preset='custom',size='128',format='vq' if label=='vq128' else 'rgb565')
    if label=='lean':
        expected.update(preset='custom',geometry='low',reflection='reduced',detail='off',particles='25')
    require(all(opts.get(k)==v for k,v in expected.items()), 'wrong flight or options')
    require(f"ACTUAL_MODE {expected['mode']} bpp=16" in log,'display mode mismatch')
    width,height=map(int,expected['mode'].split('x'))
    maps = re.findall(r'TEXTURE_REG format=(\d+).*?allocated=(\d+) ec=0 handle=1',log)
    count, size = map(int,re.search(r'WORKSET count=(\d+) bytes=(\d+)',log).groups())
    require(len(maps)==count and sum(int(b) for _,b in maps)==size and
            f'READBACK matched={count}' in log, 'residency check failed')
    sources=25 if label=='lean' else 27
    if renderer!='original':
        sources=15 if renderer=='single' else 17
    books=0 if label=='rgb128' else sources
    require(all(m in ('4','20') for m,_ in maps) and sum(m=='20' for m,_ in maps)==books and
            count==sources+bool(mask&2)+bool(mask&64), 'unexpected texture formats')
    require(size+width*height*6+2048*books<=4194304, 'above nominal 4 MB')
    trial, = [row for row in table(folder/'RESULTS.CSV') if row['trial']=='1']
    require(trial['status']=='API_OK_UNVERIFIED', 'API failure')
    n = int(trial['frames'])
    profile = table(folder/'PROFILE.CSV')
    with (folder/'FRAMES.CSV').open() as f:
        frames = [r for r in csv.reader(f) if r]
    require(len(profile)==len(frames)==n==frames_expected, 'incomplete sequence')
    for i,(row,frame) in enumerate(zip(profile,frames)):
        require(row['trial']==frame[1]=='1' and int(row['frame'])==int(frame[2])==i,
                'misaligned frames')
        total = sum(float(row[k]) for k in row if k.endswith('_ms'))
        require(0<total<=float(frame[3])+.01 and all(math.isfinite(float(v)) and
                float(v)>=0 for v in row.values()), 'invalid profile')
    wall = float(trial['wall_ms'])
    fps = n*1000/wall
    slow = sorted([float(f[3]) for f in frames],reverse=True)[:(n+99)//100]
    low = 1000*len(slow)/sum(slow)
    score = re.search(r'SCORE trial=1 fps=([\d.]+) low=([\d.]+)',log)
    require(abs(fps-float(score[1]))<.001 and abs(low-float(score[2]))<.001,
            'score mismatch')
    inside=sum(float(f[3]) for f in frames)
    activity=re.search(r'FRAME_TIME trial=1 frame_ms=([\d.]+) outside_ms=([\d.]+)',log)
    require(activity and abs(float(activity[1])-inside)<.01 and abs(float(activity[2])+inside-wall)<.01, 'frame times')
    fill = re.search(r'DEPTH_FILL .*method=(\w+)', log)
    require(not mask&32 or fill, 'missing depth method')
    result = dict(folder=folder.name, option=label, fps=round(fps,3), low=round(low,3),
                  ms=round(wall/n,4), frame_fps=round(1000*n/inside,3), outside_ms_total=round(wall-inside,3), triangles=round(sum(int(f[4]) for f in frames)/n,1),
                  local_bytes=size, depth=fill[1] if fill else 'CPU')
    for k in list(profile[0])[2:]:
        result[k]=round(sum(float(r[k]) for r in profile)/n,4)
    result['diagnostic']=expected['diag']
    result['mode']=expected['mode']
    result['format']=expected['format']
    return result, re.search(r'build_id=(\w+)',log)[1]

def total(rows,key):
    return sum(float(row[key]) for row in rows)

def inspect(folders):
    base=folders[0]
    sync,material,cpu,vq,rgb=folders[14:19]
    def loads(folder):
        with (folder/'FRAMES.CSV').open() as f:
            return [int(r[4]) for r in csv.reader(f) if r]
    def chain(folder):
        log=(folder/'RUN.LOG').read_text()
        return re.findall(r'TEXTURE_REG format=\d+ size=(\d+) mip=(\d+)',log)
    require(loads(base)==loads(material)==loads(sync)==loads(cpu)==loads(vq)==loads(rgb),
            'geometry differs in controlled tests')
    require(chain(vq)==chain(rgb)==[('128','1')]*27,'mismatched 128 texture chains')
    fences=table(sync/'FENCES.CSV')
    require(len(fences)==360,'incomplete synchronization log')
    for i in range(72):
        group=fences[5*i:5*i+5]
        require([r['pass'] for r in group]==['sky','opaque','layers','water_fx','title']
                and all(int(r['frame'])==i for r in group),'incorrect pass order')
    base_shots=sorted(base.glob('*.PPM'))
    sync_shots=sorted(sync.glob('*.PPM'))
    if len(base_shots)==len(sync_shots)==8:
        same=0
        for a,b in zip(base_shots,sync_shots):
            x,y=a.read_bytes(),b.read_bytes()
            if x==y:
                same+=1
                continue
            # The guest writes a fixed three-line P6 header followed by RGB bytes.
            x,y=x.split(b'\n',3)[-1],y.split(b'\n',3)[-1]
            require(len(x)==len(y)==640*480*3,'unexpected image dimensions')
            changed=sum(x[k:k+3]!=y[k:k+3] for k in range(0,len(x),3))
            print(a.name,'changed pixels',changed)
        print(f'Synchronized captures identical to baseline: {same}/8')
        if same!=8:
            print('WARNING: inspect differences before interpreting synchronized timings.')
    else:
        print('Capture comparison unavailable')
    print('Synchronized pass times in ms/frame, excluding restart')
    for name in ['sky','opaque','layers','water_fx','title']:
        group=[r for r in fences if r['pass']==name]
        require(all(math.isfinite(float(v)) and float(v)>=0 for r in group for k,v in r.items()
                    if k.endswith('_ms')), 'bad fence timing')
        print(name,round(sum(total(group,k) for k in ('submit_ms','end_ms','lock_ms'))/72,4))
    mats=table(material/'MATERIAL.CSV')
    states=table(material/'STATES.CSV')
    profile=table(material/'PROFILE.CSV')
    require(total(mats,'triangles')==sum(loads(base)), 'material triangle mismatch')
    require(total(mats,'draws')==total(profile,'draw_calls'), 'material draw mismatch')
    require(total(states,'calls')==total(profile,'state_calls'), 'state change mismatch')
    require(all(abs(float(r['screens_per_frame'])-float(r['projected_pixels'])/(640*480*72))<1e-6
                for r in mats),'bad area conversion')
    print('Most expensive material draws in CPU ms/frame (including any driver waits)')
    for r in sorted(mats,key=lambda row:float(row['draw_ms']),reverse=True)[:5]:
        print(r['pass'],'source',r['source'],'texture',r['texture'],round(float(r['draw_ms'])/72,4))
    print('Projected screen areas per frame before visibility tests')
    for name in dict.fromkeys(r['pass'] for r in mats):
        print(name,round(total([r for r in mats if r['pass']==name],'screens_per_frame'),4))
    print('Total',round(total(mats,'screens_per_frame'),4))
    parts=table(cpu/'CPU.CSV')
    require(len(parts)==72,'incomplete CPU log')
    keys=[k for k in parts[0] if k.endswith('_ms')]
    for i,(r,t) in enumerate(zip(parts,table(cpu/'PROFILE.CSV'))):
        require(int(r['frame'])==i and int(r['faces'])>0 and
                abs(sum(float(r[k]) for k in keys)-float(t['prepare_ms']))<.2, 'CPU breakdown')
    clock=re.search(r'CPU_CLOCK method=(\w+)',(cpu/'RUN.LOG').read_text())
    require(clock is not None,'missing CPU timing source')
    print('Instrumented CPU ms/frame',clock[1])
    if clock[1]=='QPC_fallback':
        print('WARNING: Frequent timer reads can dominate short intervals.')
    print({k:round(total(parts,k)/72,4) for k in keys})

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('logs',type=Path,help='LOGS folder containing exactly 21 run directories')
    ap.add_argument('output',type=Path,help='destination CSV')
    args=ap.parse_args()
    folders=sorted(p for p in args.logs.iterdir() if p.is_dir())
    require(len(folders)==len(SEQUENCE),'expected 21 runs in chronological order')
    rows=[]
    builds=set()
    for folder,(name,mask) in zip(folders,SEQUENCE):
        try:
            row,build = read(folder,name,mask)
        except Exception as exc:
            raise ValueError(f'{folder.name} ({name}): {exc}') from exc
        builds.add(build)
        rows.append(row)
    require(len(builds)==1,'mixed binaries')
    inspect(folders)
    for r in rows:
        if r['option'] in INTRUSIVE:
            r['delta_ms']=''
            print(f"{r['option']:9} instrumented only")
            continue
        r['delta_ms']=round(r['ms']-rows[0]['ms'],4)
        print(f"{r['option']:9} {r['fps']:6.2f} FPS   {r['delta_ms']:+7.3f} ms   {r['depth']}")
    with args.output.open('w',newline='') as f:
        w=csv.DictWriter(f,fieldnames=list(rows[0]))
        w.writeheader()
        w.writerows(rows)

if __name__=='__main__':
    main()
