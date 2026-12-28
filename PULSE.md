# Pulse | Live geometry preparation

Run **FLYPULSE.BAT** for the 630-frame Sun Vault flight. Run **PULSE.BAT** on a Rage Pro for three short trials and eight captures per path, followed by a Veil self-check and a Pulse versus Veil backbuffer check. Keep PULSE.TXT and the new LOGS directories, including any failed runs. If the baseline differs from itself, investigate repeatability first.

## What the CPU does

Pulse uses the same 640x480 accelerated configuration, 100% particles, high geometry and reflection settings as Veil. It loads Veil's original ROUTE.DAT and VEIL.DAT. All new work is local to the live frame. There is no flight recording or additional visibility bank.

- Interior points take a shorter projection path. A conservative inner frustum uses the ordering of positive float bit patterns to avoid most plane tests. Borderline points retain the original tests.
- Full quads build the six CIF references directly. Small and partial triangles retain the original area checks.
- Gold ring sides reuse the current segment's transformed endpoints and shaded colours. Float argument boundaries preserve VC6 x87 rounding.
- The sprite clipper reuses its four camera-space corners when a billboard needs the polygon path. Large sprites inside the frustum can skip the five-plane walk. Halo merging rejects distant pairs earlier.
- Reflected polygons stop testing the canal boundary when no common outside plane remains.

## Verification

The VC6 release test resolves and compares all submitted vertex fields against Veil in order for 710 views in each of the two ranges. Run python release.py with VC6 SP6 and the SDKs configured. For direct guest verification run the following command. Equality is checked before timed trials.

    BENCH.EXE --renderer accelerated --present blit --frames 630 --profile --path pulse --repeats 3 --checkpixels

Use python tools/report_submit.py LOGS to inspect each run. Physical results need a separate Rage Pro test.

## Win98 result on the optimized 86Box build

SOLN110J ran the same executable for both paths on the private desktop, emulating the 4 MB Rage Pro at 640x480x16. The table gives median trial FPS and median trial means in milliseconds per frame. The previous published local Veil result was 94.69 FPS in a different executable. This comparison uses the newly measured Veil baseline in the same binary as Pulse.

| Path | Frames | FPS | Prepare ms | Opaque ms | Water/FX ms | Triangles/frame |
|---|---:|---:|---:|---:|---:|---:|
| Veil | 72 | 93.48 | 4.704 | 4.354 | 1.232 | 1594.86 |
| Pulse | 72 | 101.75 | 3.787 | 4.388 | 1.245 | 1594.86 |
| Veil | 630 | 93.61 | 4.699 | 4.346 | 1.231 | 1593.75 |
| Pulse | 630 | 102.36 | 3.787 | 4.345 | 1.231 | 1593.75 |

Pulse's three full-flight averages were 102.3577, 102.3665 and 102.3561 FPS. The full-flight gain was 9.35% with 19.42% less preparation time. Both paths used the same fallback on views 29 and 465. The results include those views.

Pulse matched Veil for 80 short and 638 long checks including capture views, with zero differences across 220,569,600 pixel comparisons. All eight PPMs also matched the previous Veil build. Every timed frame submitted the same triangle count. All runs reported 17 textures, 420,864 workset bytes and 1,905,792 bytes of free video memory. Static interior quads reuse the current frame's light value for points sharing identical lighting inputs, and their four vertex lookups are unrolled. The updated host release tests passed for both ranges.

The emulator SHA-256 was d05970be43519f31d37374831fe341b2e695a4667f3e351c1356f073b890150b. BENCH.EXE SHA-256 was 29e93552ca509f5ce032502ca63cc66986a6b02f616dcda339c555ae4b9027ef.
