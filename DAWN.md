# Dawn sky optimization

The physical 1.9 Turbo profiles averaged about 5.2 ms per sky pass. The coarse static coverage test only marked a cell covered if one face covered it. Shared edges between opaque faces left unnecessary sky draws.

Dawn uses the four existing offline visibility grids to drop whole sky rectangles hidden behind the union of static surfaces. A two-pixel border and a depth margin protect the visible edges. The low 20 bits still define the same rectangles for Swift. The remaining bits identify skipped spans in each row band. Geometry and UVs of surviving rectangles are unchanged. Only these bits differ in ROUTE.DAT. There is no rendered flight cache, additional asset size or extra VRAM allocation. The new file has a different checksum, so keep the executable and route file paired.

Run FLYDAWN.BAT for the 630-frame optimized flight. Run DAWN.BAT in a fresh folder on physical hardware and keep LOGS and DAWN.TXT. The batch times Swift and Dawn independently before testing Swift repeatability and Dawn versus Swift. A returned failure leaves later runs available. Run python tools/report_submit.py LOGS on the host to summarize. The original 1.10 battery remains available.

## Win98 guest measurements

Optimized 86Box 52414745, emulated 4 MB Rage Pro, 640x480x16, run SOLN110D. Median of three trials for Accelerated and one stress trial. Sky time is the median of each trial's mean stage time.

| Flight | Swift FPS | Dawn FPS | Swift sky ms | Dawn sky ms |
| --- | ---: | ---: | ---: | ---: |
| Accelerated extended, blit, 72 | 87.91 | 89.25 | 0.314 | 0.159 |
| Accelerated extended, blit, 630 | 88.25 | 89.28 | 0.309 | 0.158 |
| Showcase classic, flip, 400% particles, 72 | 59.73 | 59.59 | 0.315 | 0.161 |

The long route dropped 11,384 of 19,999 sky rectangles and 12.99% of submitted sky area before depth testing. All 798 paired views matched, including the eight extra samples per check. Captures from both paths matched the earlier 1.10 Swift control. Independent full-resolution and quarter-pixel depth audits passed. These measurements do not establish a physical speedup. The VM harness ran the paired paths directly, with checks enabled for Dawn.
