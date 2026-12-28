"""Validate 1.7 and 1.8 Sun Vault logs. Accept a partial hardware batch as well as complete suites."""
from pathlib import Path
import argparse
import csv
import math
import re
import statistics
import sys
from profile_report import table, total, require

MAPS={'original':27,'hybrid':18,'accelerated':17,'showcase':21}
NORMAL=list(MAPS)
MAPS['single']=16
TEST18=['original','single','hybrid','accelerated','showcase','lock','cpu','particles400']
TESTS=NORMAL+['prepare','replay','flat','opaque','noz','nopvs','live','earlysky','material',
              'batch48','batch192','batch1536','perspective0','perspective9',
              '512x384','400x300','320x240']

def analyze(p):
    log=(p/'RUN.LOG').read_text(errors='replace')
    require(re.search(r'version=solbench-1\.[78] ',log) and 'phase=run_done' in log and
            'failed=0 skipped=0 aborted=0 fatal=0' in log,'incomplete flight')
    opts=dict(re.findall(r'OPTION --(\w+) (\S+)',log))
    renderer,diag,mode=opts['renderer'],opts['diag'],opts['mode']
    require(renderer in MAPS and opts['scene']=='vault' and opts['profile']=='1' and
            opts['format']=='vq' and opts['mips']=='on' and opts['sets']=='1','unexpected configuration')
    count,size=map(int,re.search(r'WORKSET count=(\d+) bytes=(\d+)',log).groups())
    reg=re.findall(r'TEXTURE_REG format=(\d+).*?allocated=(\d+) ec=0 handle=1',log)
    require(len(reg)==count==MAPS[renderer] and size==sum(int(b) for a,b in reg)
            and f'READBACK matched={count}' in log,'map residency')
    require(sum(a=='20' for a,b in reg)==count-int(renderer!='original'),'codebook count')
    width,height=map(int,mode.split('x'))
    require(f'ACTUAL_MODE {mode} bpp=16' in log and size+width*height*6+2048*sum(a=='20' for a,b in reg)<=4194304,'mode or budget')
    result,=[r for r in table(p/'RESULTS.CSV') if r['trial']=='1']
    require(result['status']=='API_OK_UNVERIFIED','driver call failure')
    n=int(result['frames'])
    with (p/'FRAMES.CSV').open() as f:
        frames=[row for row in csv.reader(f) if row]
    profile=table(p/'PROFILE.CSV')
    require(n==len(frames)==len(profile),'missing frames')
    times=[float(f[3]) for f in frames]
    for i,(frame,row) in enumerate(zip(frames,profile)):
        require(frame[1]==row['trial']=='1' and int(frame[2])==int(row['frame'])==i,'frame order')
        require(all(math.isfinite(float(t)) and float(t)>=0 for t in row.values()) and
                0<sum(float(t) for k,t in row.items() if k.endswith('_ms'))<=times[i]+.02,'stage clock')
    wall=float(result['wall_ms'])
    require(wall>=sum(times)-.02,'frame timing exceeds wall')
    fps=1000*n/wall
    low=1000/statistics.mean(sorted(times,reverse=True)[:(n+99)//100])
    if diag=='prepare':
        require(total(profile,'draw_calls')==0 and total(profile,'present_ms')==0,'CPU-only run submitted work')
    else:
        printed=re.search(r'SCORE trial=1 fps=([\d.]+) low=([\d.]+)',log)
        require(abs(fps-float(printed[1]))<.001 and abs(low-float(printed[2]))<.001,'score mismatch')
    coverage=''
    triangles=[int(r[4]) for r in frames]
    if diag=='material':
        mats=table(p/'MATERIAL.CSV')
        require(total(mats,'triangles')==sum(triangles) and total(mats,'draws')==total(profile,'draw_calls'),'draw count')
        coverage=round(total(mats,'screens_per_frame'),4)
    label=diag if diag!='off' else renderer
    if diag=='off' and renderer=='accelerated':
        if opts['batch']!='768':label='batch'+opts['batch']
        if opts['perspective']!='3':label='perspective'+opts['perspective']
        if mode!='640x480':label=mode
        if opts.get('zclear')=='lock':label='lock'
        if opts['particles']=='400':label='particles400'
    clears=['','','']
    if 'version=solbench-1.8 ' in log:
        clears=list(map(int,re.search(r'ZCLEAR trial=1 cpu=(\d+) lock=(\d+) async=(\d+)',log).groups()))
        require(sum(clears)==(0 if diag=='prepare' else n),'incorrect clear count')
        if opts['zclear']=='lock':require(not clears[2],'async clear in lock mode')
        if diag=='cpu':
            stages=table(p/'CPU.CSV')
            require(len(stages)==n,'CPU log length')
            for i,(part,frame) in enumerate(zip(stages,profile)):
                require(int(part['frame'])==i and float(part['cache_ms'])>=0 and
                        abs(sum(float(v) for k,v in part.items() if k.endswith('_ms'))-
                            float(frame['prepare_ms']))<.2,'CPU timing breakdown')
    row=dict(zclear=opts.get('zclear',''),cpu_clears=clears[0],locked_clears=clears[1],async_clears=clears[2],folder=p.name,test=label,renderer=renderer,diagnostic=diag,mode=mode,frames=n,
             fps=round(fps,3) if diag=='off' else '',low=round(low,3) if diag=='off' else '',
             wall_ms_per_frame=round(wall/n,4),texture_bytes=size,maps=count,
             triangles=round(statistics.mean(triangles),2),coverage=coverage,
             batch=opts['batch'],perspective=opts['perspective'],view_range=opts['range'])
    for k in list(profile[0])[2:]:
        row[k]=round(total(profile,k)/n,4)
    return row,triangles,re.search(r'build_id=(\w+)',log)[1]

def compare(a,b):
    left,right=sorted(a.glob('*.PPM')),sorted(b.glob('*.PPM'))
    require(len(left)==len(right)==8,'missing comparison views')
    diffs=[]
    for x,y in zip(left,right):
        u,v=x.read_bytes().split(b'\n',3)[3],y.read_bytes().split(b'\n',3)[3]
        require(len(u)==len(v)==640*480*3,'capture size mismatch')
        diffs.append(0 if u==v else sum(u[i:i+3]!=v[i:i+3] for i in range(0,len(u),3)))
    return diffs

def report(logs,output,sequence=None):
    folders=sorted(p for p in logs.iterdir() if p.is_dir())
    rows=[];builds=set();errors=[];tri={}
    for p in folders:
        try:
            row,loads,build=analyze(p)
            rows.append(row);builds.add(build);tri[row['test']]=loads
            print(p.name,row['test'],row['fps'] or 'diagnostic',row['wall_ms_per_frame'],'ms')
        except (ValueError,KeyError,IndexError,OSError,TypeError,AttributeError) as e:
            errors.append((p.name,str(e)))
    require(rows,'no valid flights')
    with output.open('w',newline='') as f:
        w=csv.DictWriter(f,fieldnames=list(rows[0]))
        w.writeheader();w.writerows(rows)
    require(not errors,f'incomplete flights {errors}, saved remaining results')
    require(len(builds)==1,'mixed builds')
    if sequence:
        require([r['test'] for r in rows]==sequence,'wrong flight order')
        require(all(r['view_range']=='classic' and r['frames']==(630 if sequence==NORMAL else 72)
                    for r in rows),'range or length mismatch')
    if sequence==TEST18:
        require(tri['accelerated']==tri['lock']==tri['cpu'],'geometry changed with timing or depth settings')
        require(sum(tri['particles400'])>sum(tri['accelerated']),'particle count did not increase geometry')
        print('Async vs lock changed pixels by view',compare(folders[3],folders[5]))
        if not rows[3]['async_clears'] or not rows[5]['locked_clears']:
            print('Inconclusive Z-clear comparison. Check CPU fallback and surface pitch.')
    if sequence==TESTS:
        for label in ['replay','material','batch48','batch192','batch1536','perspective0','perspective9']:
            require(tri[label]==tri['accelerated'],f'{label} geometry changed')
        require(tri['flat']==tri['opaque'],'opaque geometry mismatch')
        for i in (9,10):
            print(rows[i]['test'],'changed pixels by view',compare(folders[2],folders[i]))
        for mode in TESTS[-3:]:
            print(mode,'frames with different triangle counts',sum(a!=b for a,b in zip(tri['accelerated'],tri[mode])))
    return rows

if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('logs',type=Path)
    ap.add_argument('output',type=Path)
    ap.add_argument('--suite',choices=['four','test','test18'])
    args=ap.parse_args()
    try:
        report(args.logs,args.output,{'four':NORMAL,'test':TESTS,'test18':TEST18}.get(args.suite))
    except ValueError as exc:
        sys.exit(str(exc))

