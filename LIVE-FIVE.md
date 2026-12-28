# Sun Vault live experiments against Sprint

Local development branch based on 1.9 (31e9d30). The public defaults are unchanged.
The benchmark still identifies as 1.9. The tested BENCH.EXE SHA-256 is
`f72c7aea68931cf2d2367971e1041ee914d62514b0cdcc1a4afa473025c35c6d`.

## Reproduction

Extract the development kit into a fresh writable folder. Run LIVE5.BAT.
On the host, run `python tools/report_live.py LOGS` for the eight flights
and `python tools/report_paths.py LOGS` for CSV. Timing excludes pixel checks.
For long flights run the following commands in order.

```bat
BENCH.EXE --renderer accelerated --present blit --frames 630 --profile --path sprint
BENCH.EXE --renderer accelerated --present blit --frames 630 --profile --path lean --checkpixels
BENCH.EXE --renderer accelerated --present blit --frames 630 --profile --path rush --checkpixels
```

## Measurements

Win98 guest time, optimized 86Box build 52414745, emulated 4 MB Rage Pro,
640x480x16, Accelerated, extended range, 100% particles and blit.
These measurements do not predict physical card speeds. Short numbers are
medians of three 72-frame trials. Each long path ran once over 630 frames.
Small differences should be treated as provisional.

| Path | Change from Sprint | Short FPS | Long FPS | Long preparation ms |
| --- | --- | ---: | ---: | ---: |
| Sprint | Reference | 85.81 | 85.72 | 4.812 |
| Core | Reject geometry behind a disk inside the moving crystal | 85.60 | | |
| Thin | Reject narrow triangles between sample positions | 85.09 | | |
| Rim | Share matching ring endpoint transforms and projections | 86.12 | | |
| Fan | Submit clipped polygons via shared vertex pointers | 85.97 | | |
| Dense | Fuse lookup, shading and emission for interior static quads | 86.61 | | |
| Lean | Rim, Fan and Dense | 87.18 | 87.14 | 4.627 |
| Rush | All five | 86.11 | 86.34 | 4.807 |

Lean reduced mean frame time from 11.666 to 11.476 ms. The fixed slow
window at zero-based frames 424 through 483 improved from 16.537 to
16.240 ms. Dense applies across the route with no hardcoded frame range.
Rush removed 21.32 triangles per timed frame. Its extra preparation cost
versus Lean was 0.180 ms, exceeding the 0.074 ms saved in opaque and
water/effects calls combined. Core uses the moving crystal as an occluder
for other geometry. It does not assume that openings in the architecture
or between ring segments are solid.

In a separate 72-frame Showcase run with classic range, flip and 400%
particles, Sprint measured 58.65 FPS and Rush 59.31 FPS.

## Verification and limits

- The initial Thin rule failed 38 pixels in 80 short views. A quarter-pixel
  setup test caught the first error at (252,279). The revised rule keeps
  edges that can round onto a sample. Both first views are regression cases.
- The final guest run SOLN19C compared 1,916 backbuffers against Sprint
  with zero changed pixels. This includes eight extra views per check.
  The short Sprint, Lean and Rush captures matched the eight released 1.9
  reference images each. Other drivers and untested settings remain unverified.
- VC6 host tests passed 164 settings and 55 rejection cases. Across two
  renderers, both ranges and 710 views each, the retained streams preserved
  values and triangle order. Both full resolution depth audits passed.
- Accelerated used 17 textures, 420,864 bytes and 1,905,792 bytes free
  across all paths. Showcase used 21, 508,928 bytes and 1,817,472 free.
  Fan reserves 640 KiB of host RAM for scratch vertices. No additional VRAM,
  baked frames or projected flight data. Existing Sprint visibility hints,
  textures and route files were unchanged.

## Next target

Lean needs another 1.476 ms per average frame for 100 FPS. Preparation
alone would have to shrink by about 32% to do that. Opaque submission
takes 4.890 ms on average and 7.584 ms in the slow window. Measure
per-material submission time and driver waits separately before adding
more visibility work. Preserve the same draw order, CIF state and checks.
