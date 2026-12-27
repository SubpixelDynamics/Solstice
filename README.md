# Solstice Benchmark Edition

[Download the latest Windows 98 build](https://github.com/SubpixelDynamics/Solstice/releases/latest) Â· [Test guide](kit/README.TXT) Â· [Report results](https://github.com/SubpixelDynamics/Solstice/issues/new)

Solstice is a standalone ATI3DCIF benchmark for the ATI Rage Pro. Five fixed 630-frame flights measure how geometry, texture residency and rendering effects affect frame times. No game installation is required.

![The Orrery in Eclipse, captured in Windows 98 on an emulated Rage Pro](docs/eclipse.png)

![Neon Rain at 640x480, captured in Windows 98 on an emulated 4 MB Rage Pro](docs/neon-rain.png)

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
