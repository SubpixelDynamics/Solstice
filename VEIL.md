# Veil | Sun Vault visibility

Run **FLYVEIL.BAT** for 630 frames. Run **VEIL.BAT** on a Rage Pro to compare the four paths, then return VEIL.TXT and every new LOGS directory. The batch continues through failures. Flights 1-4 time three 72-frame trials each. Flight 5 checks Dawn against itself. Flights 6-8 compare Stone, Tide and Veil against Dawn. A nonzero self-check means the baseline varies on that machine. A failed comparison disqualifies a pixel-perfect claim on that device.

## What changes

Dawn already limits sky drawing. Stone adds opaque triangle rejection. Tide filters the water and effects lists. Veil enables both. The VC6 compiler in tools/compile_vis.cpp tests depth using only opaque occluders, multiple sample grids and a depth margin. The game applies the resulting skip runs to live CIF pointer lists before batching, preserving submission order. It still generates and lights the geometry every frame. This saves driver and raster work at the expense of extra CPU work during preparation.

VEIL.DAT contains source counts and skip ranges for 630 long-flight views, 72 short-flight views and eight capture views. It stores no rendered frames, transformed vertices, colours or depth images. These decisions depend on the fixed camera and scene. A free camera would need a different visibility solution. Both ranges must generate identical banks. The loader checks size, checksum, run bounds and source counts. The supported setup is accelerated Sun Vault, 640x480, high geometry, both visibility options, reflections enabled and 100% particles.

## Verification

Run python release.py with VC6 SP6 and the SDK paths configured. This rebuilds both ranges and verifies the bank byte for byte. The host route test checks retained vertex order, omissions and opaque depth. For exhaustive host checks compile tools/test_route.cpp separately with /DFULL_DEPTH and /DQUARTER_DEPTH using the test_route.cmd compiler line, keeping VEIL.DAT next to the executable. The Win98 check compares the 16-bit backbuffer before presentation. For the long check run BENCH.EXE --renderer accelerated --present blit --frames 630 --path veil --checkpixels.

## Optimized 86Box, Win98, 4 MB, extended range

Run SOLN110F used the same VC6 binary for all paths. Each value is the median of three trials, using frame FPS and trial means for the individual pass timers. Timings include driver work and can reflect waits. The physical 37 ms opaque and 13 ms water/effects measurements came from an earlier renderer on a different machine. This test cannot predict those timings.

| Path | Frames | FPS | Triangles/frame | Prepare ms | Opaque ms | Water/FX ms |
|---|---:|---:|---:|---:|---:|---:|
| Dawn | 72 | 88.68 | 1798.15 | 4.537 | 4.935 | 1.393 |
| Stone | 72 | 93.18 | 1638.86 | 4.569 | 4.370 | 1.385 |
| Tide | 72 | 90.20 | 1754.15 | 4.548 | 4.892 | 1.234 |
| Veil | 72 | 94.54 | 1594.86 | 4.579 | 4.359 | 1.232 |
| Dawn | 630 | 89.37 | 1793.22 | 4.533 | 4.867 | 1.377 |
| Veil | 630 | 94.69 | 1593.75 | 4.576 | 4.347 | 1.232 |

The initial SOLN110E check stopped on a source-count mismatch at view 29. The final build checks all material counts before changing any list and uses Dawn for the whole view if any count differs. The exact reason for the host/guest difference remains unknown. Views 29 and 465 each took this fallback once during verification and once in each timed trial. Both are included above.

Zero changed pixels in 878 paired backbuffers against Dawn (Stone, Tide and Veil for 80 views each, plus Veil for 638). All eight captured PPMs also match the previous Dawn build. The independent full-resolution and quarter-grid host audits passed. All six runs reported 17 textures, 420,864 workset bytes and 1,905,792 bytes free. Visibility storage costs 266,368 bytes for the bank, 79,520 bytes for pointers and 2,840 bytes for fallback counters in system memory.

BENCH.EXE SHA-256 is 688d8f2f3a82319d0a706f540a4e03c03d14a6f0ffdf014bf319c033df24a6f1.
