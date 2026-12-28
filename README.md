# Solstice Benchmark Edition

[Download the latest Windows 98 build](https://github.com/SubpixelDynamics/Solstice/releases/latest) · [Test guide](kit/README.TXT) · [Report results](https://github.com/SubpixelDynamics/Solstice/issues/new)

Solstice is a standalone ATI3DCIF benchmark for the ATI Rage Pro. Five fixed 630-frame flights measure how geometry, texture residency and rendering effects affect frame times. No game installation is required.

![The Orrery in Eclipse, captured in Windows 98 on an emulated Rage Pro](docs/eclipse.png)

![Neon Rain at 640x480, captured in Windows 98 on an emulated 4 MB Rage Pro](docs/neon-rain.png)

## Solstice 1.10 hardware tests

Start with **PULSE.BAT**, then **VEIL.BAT** and **DAWN.BAT** if time permits. Zip the LOGS folder and matching batch reports, including failures. For the optional 41-flight diagnostic suite, use **TEST110.BAT**.

## Pulse geometry preparation

Use **FLYPULSE.BAT** for the 630-frame Sun Vault flight. **PULSE.BAT** compares Veil and Pulse with the same visibility bank and texture set. See [Pulse results](PULSE.md).

## Veil visibility tests

**FLYVEIL.BAT** runs the full accelerated Sun Vault flight. **VEIL.BAT** times Dawn, Stone (opaque only), Tide (water and effects only) and Veil (both) and then checks backbuffers. See [Veil results and limitations](VEIL.md). Keep VEIL.DAT beside BENCH.EXE.

## Dawn sky optimization

Use **FLYDAWN.BAT** for the optimized 630-frame flight or **DAWN.BAT** for the four-run physical comparison. Keep the matching executable and route file together. The existing 1.10 battery continues to use Swift. See [sky measurements](DAWN.md).

## Sun Vault 1.10

Run **TEST110.BAT** in a fresh writable Win98 folder with 128 MB free. The 41 flights investigate opaque ordering, sprite coverage, wall subdivision, filtering and perspective, buffer traffic and repeatability. Each returned error is recorded before the next process starts. A hung driver can still block progress.

Zip **LOGS** and **TEST110.TXT**. On a modern host run `python tools/rank110.py results.zip` or use the bundled `RANK110.PY`. The [1.10 guide](FILL110.md) explains how the two rankings handle noisy hardware, altered images, failed runs and diagnostics.

## Earlier Sun Vault 1.9 suite

**Run TEST19.BAT** in a fresh, writable Windows 98 folder. The four short flights compare Turbo, indexed triangles, x87 transforms and Sprint at 640x480x16. Each flight runs three timed trials. The last three also check all 72 camera positions and eight capture views against Turbo before timing. Keep the benchmark focused until it finishes.

Please send the **LOGS** directory including captures, CPU and clock, card, bus, video memory, driver and refresh rate. Include CURRENT.TXT and LASTRUN.TXT if a flight stops. Review machine details before uploading. On the host, use `python tools/report_paths.py LOGS > paths.csv`.

Sprint generates vertices live and writes the CIF pointer lists during emission. The texture set and resolution match Turbo. Use **SPRINT.BAT** for a longer 630-frame pixel check and timed flight. **SEVEN.BAT** covers the individual experiments, including driver-dependent native quads. Check [1.9 results and limitations](RESULTS19.md) before comparing numbers. The default renderer remains available.

## Earlier Sun Vault suites

Use **TEST18.BAT** for the 1.8 comparison on a 4 MB Rage Pro. It runs eight short flights covering all five renderers, locked and asynchronous depth clears, CPU profiling and 400% particles. Keep the window focused and send the new LOGS folder with your system details. Flights 4 and 6 capture matching views for the depth-clear comparison.

Version 1.8 caches projected vertices and CIF state, reduces repeated trigonometry and submits lightmaps directly. Thanks to [sneed-and-feed for PR #2](https://github.com/SubpixelDynamics/Solstice/pull/2). The Win98 guide explains the new cache_ms field and how to use --zclear lock if you see depth artifacts.

Validate the eight log folders on the host with `python tools/report17.py LOGS results.csv --suite test18`.

Run **FOUR17.BAT** for four matched 630-frame flights at 640x480x16 in Classic range. Use **TEST17.BAT** for a separate set of 21 short tests. The [Win98 guide](kit/README.TXT) lists every test and explains the optional driver experiments.

| Key | Renderer | Changes |
| --- | --- | --- |
| F1 | Original | Original geometry and multipass lighting |
| F2 | Hybrid | 1.6 prelit surfaces, nearby detail, moving orrery and pier reflections |
| F3 | Accelerated | Indexed static surfaces, shared transforms, precomputed light terms, visibility, late sky, clipped reflections, atlas and larger batches |
| F4 | Showcase | Accelerated with four additional VQ chains for directionally lit pillars and floors |

The function keys load presets in the interactive setup. **AUTO17.BAT** chooses the highest tested resolution that reaches 20 FPS on a short pilot, with a 320x240 fallback. Resolution stays fixed during each timed flight. **SINGLE.BAT** keeps the lean 1.6 path available.

### Reproducible comparisons

Run `python tools/report17.py LOGS results.csv --suite four` or `--suite test` on the analysis machine. Use a fresh folder per suite. Omit the suite argument to recover completed rows from a partial batch. The report checks residency, options, timings, scores and frame order. It compares the eight captured visibility views and leaves diagnostic FPS blank. The alternate TL and mesh tests run separately because driver support can vary.

### Offline assets

The checked-in assets suffice for a normal release. On a host with VC6 SP6 and the SDKs, run build.cmd first, then tools/compile_route.cmd after changing the camera or static geometry. Rebuild before running tools/test_route.cmd. The route compiler records the actual camera-dependent mesh choices and moving-object markers for both ranges. It rejects offscreen commands and tests whole-cell coverage with a depth guard. The independent host check compares the indexed path to procedural geometry and tests sampled depth with rejection enabled and disabled. The engine still transforms and clips visible geometry, shades vertices and animates the machinery, banners, water and particles at run time. The replay diagnostic alone uses projected lists stored in system RAM.

tools/showcase.py regenerates VAULT17.DAT and src/vault17.h with NumPy, OpenCV and Pillow. The atlas uses inset UVs, dark gutters and black tail levels. Repeating surfaces stay separate. Showcase lighting uses artistically shaded material variants, so it may differ from the original lightmaps.

## Sun Vault renderers in 1.6

Run **PAIR.BAT** to compare two matched 630-frame Classic flights at 640x480x16. **TEST16.BAT** runs nine shorter flights including Hybrid, material coverage, synchronization, CPU and resolution tests. Keep the new log folders together. See [the test guide](kit/README.TXT) for the order. The 1.5 sequence remains available independently.

- **ORIGINAL.BAT** keeps the original multipass renderer. This remains the default.
- **SINGLE.BAT** uses prelit VQ materials and animated water with simulated architectural reflections. It retains the mirrored orrery, dynamic vertex shading and separate transparent effects.
- **HYBRID.BAT** adds a close-range detail pass, a 512-pixel orrery dial, filtered 128-pixel flares and reflected pier silhouettes.

These standalone flights use Extended range. The prelit options target the 4 MB VQ profile. Lighting, glow shapes and reflections differ from the original. Compare hardware measurements at matching camera counts, ranges and display modes.

The checked-in PRELIT.DAT and src/prelit.h are generated together by tools/prelight.py using NumPy, Pillow and OpenCV on the host. The guest reads the finished codebooks and mip chains before timing.

On the analysis machine run `python tools/prelit_report.py LOGS results.csv` with the two PAIR directories, the nine TEST16 directories, or both sequences in that order. The report checks renderer settings, readbacks, timing coverage, geometry and diagnostics. It leaves intrusive FPS fields empty. Estimated screen coverage measures submitted triangles before visibility tests.

## Physical profiling in 1.5

Extract into a clean folder and run **TESTALL.BAT** on Windows 98. Send the resulting LOGS folder with the hardware and driver details. The [test guide](kit/README.TXT) lists the 21 runs, individual switches, capture order and performance counters. **LEAN.BAT** combines the optimizations with reduced geometry, particles and reflections, with detail textures off. **FAST.BAT** runs the combined Sun Vault experiment for a full flight. Existing benchmark presets remain available.

The short sequence compares 72 matching camera positions per flight at Classic range. Runs 1 and 14 measure baseline drift. Runs 1, 12 and 15 capture eight untimed views each. The next diagnostic flights use forced pass completion (15), material and state timing with projected area (16), and detailed CPU timing (17). Exclude all three from FPS comparisons. Runs 18 and 19 compare VQ and RGB565 with identical 128 caps. Compare runs 20 and 21 at 512×384 and 320×240 with the 640×480 baseline. Compare these short scores only with other runs in that sequence. The experimental effects can change image quality.

On the analysis machine, run `python tools/profile_report.py LOGS results.csv` with exactly those 21 directories. It checks ordering, options, build identity, residency, timing coverage and scores. Negative delta_ms means less time per frame than the initial baseline. Use the depth column to distinguish requested DirectDraw fills from CPU fallback. No Python installation is needed on the test PC.

## View distance

Since 1.4 the benchmark defaults to **Extended**. Press **R** in setup or use `--range classic` to reproduce the earlier visibility settings. Use `--range extended` to select the new settings explicitly. Compare scores only at matching ranges. Check RUN.LOG when sharing results.

Extended keeps distant landmarks and tree crowns visible earlier, fades selected lights and effects, and carries surface detail farther into the distance. Sun Vault already drew its main architecture throughout the flight. The longer detail range uses the same texture bank but can increase rendering time. Some small props and particles still have limited range.

## Choose a flight

**Sun Vault** follows the Arcade, Canal and Orrery. **Neon Rain** starts at street level in a night market, passes under the express line and climbs around a rooftop transmitter. All five flights support the same controls. Each uses a single resident texture set by default.

Run **CITY.BAT** for Neon Rain at 640x480x16 on a 4 MB card. In **BENCH.EXE** press **S** to switch scenes, or run **BENCH.EXE --preset 4 --scene city**. Use **--scene vault** for the original. Compare results within one scene and preset.

### Jade Falls

Run **JUNGLE.BAT** or **BENCH.EXE --preset 4 --scene jungle**. The camera follows macaws beneath vine-covered bridges, emerges between twin waterfalls and climbs over the flooded shrine. The three timing sections are River, Falls and Shrine. Keep JUNGLE.DAT beside the executable.

![Jade Falls on an emulated 4 MB Rage Pro](docs/jade-falls.png)

The foliage uses CIF chroma keying. Watch the edges of palm fronds for opaque rectangles or missing leaves on physical cards. Reduced reflections omit the mirrored forest, while full reflections include the near riverbanks. The packed artwork includes both VQ and RGB565 chains. To regenerate the jungle bank on Windows, run **python tools/jungle.py** with NumPy, Pillow, OpenCV, SciPy and the Impact font installed.

### Two additional Neon Rain flights

| Demo | Launch | Route |
| --- | --- | --- |
| Skyline Express | SKY.BAT | Chase a courier and an automated cab through signal gates above and below the express trains. |
| Low Tide | DEEP.BAT | Dive through illuminated pressure rings, past jellyfish and rays, into a submerged relay. |

Both are scripted benchmark flights. Select them with **S** or the command-line options **--scene sky** and **--scene deep**. They reuse CITY.DAT with per-flight replacement textures in SKY.DAT and DEEP.DAT. These replace slots before registration and require no extra local texture memory. The reflections control enables accent passes in both new flights. Reduced and full are equivalent there.

## First run on a real card

Use Windows 98 with a working ATI3DCIF driver and 640x480 16-bit DirectDraw. Download the **Solstice-Benchmark-Win98** ZIP from Releases. Extract everything to a writable directory such as **C:\SOLBENCH**. Save your work and close other 3D applications.

| Run in order | What changes |
| --- | --- |
| FOUR.BAT | Zenith baseline for either card. 27 VQ textures, up to 512x512 |
| RGB.BAT | RGB565 textures sized to fit 4 MB |
| DUAL.BAT | Eclipse geometry and particles with two VQ sets capped at 256x256 |
| EIGHT.BAT | **8 MB only**. Full Eclipse with 54 resident maps, up to 512x512 |

Run **BENCH.EXE** for the settings panel. Choose a profile first, then adjust individual options. Use the [controlled tests](kit/README.TXT) to isolate a single variable. Eclipse uses two copies of the artwork and increases geometry and particles, so comparing its score directly with Zenith measures several changes at once.

## Share a result

Include CPU and clock, chipset, exact card and VRAM, AGP or PCI, OS and driver version. Attach a ZIP containing LOGS, CURRENT.TXT and LASTRUN.TXT after checking for machine details. Mention any corruption or missing effects, even if the run passed. If the driver hangs, stop testing and report the last visible scene and CURRENT.TXT.

FPS includes presentation and driver waits. The 1% low uses the mean duration of the slowest 1% of frames. A successful API call alone cannot establish image quality.

For emulation, avoid the original optimized 86Box build 52414745 with 8 MB. Use the [Rage Pro register mapping fix](https://github.com/SubpixelDynamics/86Box/commit/5b084e3b035ca1afeae8f3cd743c225841158917) or a build containing it. Physical cards do not need an emulator patch.

## Build

Use Python 3 on Windows and run **python release.py**. The script expects sibling VC6-SP6, ATI-SDK and DirectX-SDK trees or the CIFVSDIR, CIFSDK and CIFDX paths shown in the [workflow](.github/workflows/ci.yml). These dependencies are private. The packed artwork for all five flights is included in the assets directory. Run **python tools/test_bank.py** to verify it without the SDKs.

Main-branch build changes trigger a VC6 SP6 x86 build, option tests and a checked ZIP release. Pull requests run the public checks without access to the private dependencies.
