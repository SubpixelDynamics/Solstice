"""Validate a fresh LIVE5 log folder and optional stress and long groups."""
from pathlib import Path
import csv
import statistics
import sys
from report_paths import analyze


def compare(root):
    references = {}
    count = 0
    names = []
    for log in sorted(root.glob('*/RUN.LOG')):
        d = log.parent
        row = analyze(d)
        name, n, trials = row[5:8]
        group = (*row[1:5], n, trials)
        if n == 72 and trials == 3 and row[1:5] != ['accelerated','extended','100','blit']:
            raise ValueError(f'{d}: unexpected LIVE5 settings')
        if len(names) < 8 and (n, trials) != (72, 3):
            raise ValueError(f'{d}: incomplete LIVE5 trials')
        names.append(name)
        if name == 'sprint':
            references[group] = (row, d)
        ref, base = references[group]
        if row[-3:] != ref[-3:] or row[16] != ref[16]:
            raise ValueError(f'{d}: texture, free VRAM or command count mismatch')
        if name != 'sprint' and row[17] != 'sprint':
            raise ValueError(f'{d}: expected Sprint comparison')
        count += int(row[11] or 0)
        with (d/'FRAMES.CSV').open() as f:
            frames = list(csv.reader(f))
        with (d/'PROFILE.CSV').open() as f:
            stages = list(csv.DictReader(f))
        for i, (frame, stage) in enumerate(zip(frames, stages)):
            expected = (i//n+1, i%n)
            if tuple(map(int,frame[1:3])) != expected or (int(stage['trial']), int(stage['frame'])) != expected:
                raise ValueError(f'{d}: frame alignment error')
        if n == 72 and trials == 3 and name in ('sprint','lean','rush'):
            files = sorted(d.glob('*.PPM'))
            if len(files) != 8 or any(p.read_bytes() != (base/p.name).read_bytes() for p in files):
                raise ValueError(f'{d}: capture mismatch')
        print(f'{name:7} {n:3} {row[8]:7.3f} FPS {100*(row[8]/ref[8]-1):+6.2f}%  prep {row[9]:6.3f} ms  triangles {row[10]:7.2f}  saved {row[12] or 0}')
        if n == 630:
            for label, sample in [('all',slice(None)), ('424-483',slice(424,484))]:
                ms = statistics.mean(float(r[3]) for r in frames[sample])
                prep, opaque, fx = [statistics.mean(float(r[k]) for r in stages[sample])
                                    for k in ('prepare_ms','opaque_ms','water_fx_ms')]
                print(f'  {label:7} {ms:6.3f} ms  prep {prep:.3f}  opaque {opaque:.3f}  water/fx {fx:.3f}')
    if names[:8] != 'sprint core thin rim fan dense lean rush'.split():
        raise ValueError('Expected all eight LIVE5 runs in a fresh folder')
    print(f'{count} views checked against Sprint')


if __name__ == '__main__':
    compare(Path(sys.argv[1]))
