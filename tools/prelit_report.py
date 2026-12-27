"""Check one PAIR.BAT or TEST16.BAT folder and write comparable measurements."""
import argparse
import csv
from pathlib import Path
from profile_report import read, require, table, total

PAIR = [('original','base'), ('single','base')]
SHORT = PAIR + [('hybrid','base'), ('single','material'), ('original','material'),
                ('single','sync'), ('single','cpu'), ('single','512x384'), ('single','320x240')]

def summarize(logs, output):
    folders = sorted(p for p in logs.iterdir() if p.is_dir())
    require(len(folders) in (2,9,11), 'expected PAIR, TEST16 or both in order')
    seq = {2:PAIR, 9:SHORT, 11:PAIR+SHORT}[len(folders)]
    results, builds, geometry = [], set(), {}
    for i,(folder,(renderer,label)) in enumerate(zip(folders,seq)):
        n = 630 if len(folders)!=9 and i<2 else 72
        mask = 0 if renderer=='original' else 178
        r,build = read(folder,label,mask,renderer,n)
        builds.add(build)
        r.update(renderer=renderer,frames=n,screens_per_frame='',speedup='')
        with (folder/'FRAMES.CSV').open() as f:
            tris = [int(row[4]) for row in csv.reader(f) if row]
        key = (renderer,n,r['mode'])
        require(geometry.setdefault(key,tris)==tris,'geometry mismatch')
        if label=='material':
            mats=table(folder/'MATERIAL.CSV')
            states=table(folder/'STATES.CSV')
            profile=table(folder/'PROFILE.CSV')
            require(total(mats,'triangles')==sum(tris) and
                    total(mats,'draws')==total(profile,'draw_calls') and
                    total(states,'calls')==total(profile,'state_calls'),'material counters')
            require(all(abs(float(t['screens_per_frame'])-float(t['projected_pixels'])/(640*480*n))<1e-6
                        for t in mats),'area conversion')
            r['screens_per_frame']=round(total(mats,'screens_per_frame'),4)
            print(renderer,'estimated screen coverage',r['screens_per_frame'])
            for name in dict.fromkeys(t['pass'] for t in mats):
                print(' ',name,round(total([t for t in mats if t['pass']==name],'screens_per_frame'),3))
        if label=='sync':
            times=table(folder/'FENCES.CSV')
            require(len(times)==n*5 and all(int(t['frame'])==j//5 and
                t['pass']==('sky','opaque','layers','water_fx','title')[j%5]
                for j,t in enumerate(times)), 'sync order')
        if label=='cpu':
            cpu=table(folder/'CPU.CSV')
            require(len(cpu)==n,'CPU coverage')
            for j,(t,frame) in enumerate(zip(cpu,table(folder/'PROFILE.CSV'))):
                require(int(t['frame'])==j and int(t['faces'])>0 and
                        abs(sum(float(v) for k,v in t.items() if k.endswith('_ms'))-
                            float(frame['prepare_ms']))<.2,'CPU breakdown')
        if r['diagnostic']=='off':
            if r['mode']=='640x480':
                if renderer=='original':
                    baseline=r['fps']
                r['speedup']=round(r['fps']/baseline,4)
            print(n,renderer,r['mode'],r['fps'],'fps',r['local_bytes'],'local bytes')
        else:
            r['fps']=r['low']=r['frame_fps']=''
        results.append(r)
    require(len(builds)==1,'mixed builds')
    with output.open('w',newline='') as f:
        w=csv.DictWriter(f,fieldnames=list(results[0]))
        w.writeheader()
        w.writerows(results)

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('logs',type=Path)
    parser.add_argument('output',type=Path)
    args=parser.parse_args()
    summarize(args.logs,args.output)

