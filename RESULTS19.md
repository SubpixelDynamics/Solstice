# Solstice Benchmark Edition 1.9

## Testing on a physical card

Extract the complete release ZIP into a fresh writable folder. Run
**TEST19.BAT** with the benchmark focused. It runs Turbo, indexed triangles,
x87 transforms and Sprint in that order. Every mode uses Accelerated,
640x480x16, extended range and blit. Each has three 72-frame timed trials.
The last three first compare the 16-bit backbuffer against Turbo in all
72 positions and eight additional views. One changed pixel fails the flight.

Keep the complete LOGS directory. Include the machine and driver details
listed in [the testing guide](kit/README.TXT). On the analysis machine run
`python tools/report_paths.py LOGS > paths.csv`. Compare median FPS and
prepare_ms. Check the reference, checked, workset_bytes and free_vram fields
before interpreting a result. If testing another suite, use a fresh folder.

## What changed

Sprint builds the CIF pointer list during geometry emission. Two triangles
can share four vertex records while retaining their original order and
winding. Static materials have separate lit and unlit loops. The x87 path
interleaves independent camera dot products while preserving each sum's
order and rounding. Sprint also uses this transform for small sprites and
rejects impossible halo merges by depth.

The existing visibility and clip hints remain tied to the fixed camera
route. Sprint generates transformed vertices each frame. Its pointer lists
and tables use system memory. It uses the same textures and surfaces as
Turbo. The optional packed playback mode is a separate diagnostic.

## Win98 development measurements

The following 630-frame trials used a development build on optimized
86Box 52414745, Win98, 4 MB emulated Rage Pro, ATI3DCIF 4.10.2628.
These are guest frame timings. Physical results are still needed.

| Accelerated, blit | FPS | Preparation ms | Texture bytes | Free video bytes |
| --- | ---: | ---: | ---: | ---: |
| Turbo | 83.36 | 5.017 | 420864 | 1905792 |
| Six triangle-based changes together | 83.65 | 4.934 | 420864 | 1905792 |
| Sprint | 85.96 | 4.790 | 420864 | 1905792 |

Sprint and the six-way combination matched Turbo in 638 comparisons each.
Showcase with 400% particles and flip measured 57.91 FPS for Turbo and
60.00 FPS for Sprint in one short run each. Both had 508928 texture bytes
and 1817472 free video bytes. Keep the two presentation modes separate.

The general quad experiment failed pixel verification. Changing corner
order reduced 4080375 differing samples to 455 over 80 views. Neither
version qualified for timing. Native submission in the 1.9 experiment is
limited to additive sprites that sample one constant atlas texel. The
driver must pass a full pixel check before a timing can be recorded.

See the [visibility study](VISIBILITY.md), [live and playback comparison](FIVE-PATHS.md)
and [clipping experiments](FAST-CLIP.md) for earlier development builds.

## 1.9 release candidate

The release executable ran the four TEST19.BAT commands and both restricted
quad modes on the same emulator setup. Short-flight medians were 83.85 FPS
for Turbo, 84.17 for indexed, 83.83 for x87, 86.01 for Sprint, 84.20 for
restricted quads and 83.73 for all seven together. All five alternatives
matched Turbo across 80 views each. Each quad mode submitted 2,177 native
quads during verification. All six logged 17 textures, 420,864 workset
bytes and 1,905,792 free video bytes. The longer figures above are from
the preceding development run. Native quads were checked on the short
route only and remain experimental.
