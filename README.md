# Solstice Benchmark Edition 1.11

[Download the latest Windows 98 build](https://github.com/SubpixelDynamics/Solstice/releases/latest) · [Test guide](kit/README.TXT) · [Report results](https://github.com/SubpixelDynamics/Solstice/issues/new)

Solstice is a standalone ATI3DCIF benchmark for the ATI Rage Pro. Five fixed 630-frame flights measure how geometry, texture residency and rendering effects affect frame times. No game installation is required.

![The Orrery in Eclipse, captured in Windows 98 on an emulated Rage Pro](docs/eclipse.png)

![Neon Rain at 640x480, captured in Windows 98 on an emulated 4 MB Rage Pro](docs/neon-rain.png)

## Run Sun Vault

Extract the ZIP into a writable folder on Windows 98 with a working ATI3DCIF driver and 128 MB free. Open **BENCH.EXE** and press **Enter**. Sun Vault starts with the 4 MB preset and Extended range. The optimizations are built in.

For a hardware report, run **TEST.BAT** once. It launches the same executable without the menu, runs one 630-frame flight at 640x480x16 with Extended range and blit presentation, and collects profiles and captures. Keep the window focused. See the [test guide](kit/README.TXT) for what to return.

The renderer uses indexed geometry, shared transforms, visibility checks, material ordering, clipping and grouped submissions. The compiler stores triangle indices and visibility decisions for the standard views. Geometry, lighting and animation are computed at runtime. Other settings may disable view-specific optimizations. Thanks to [sneed-and-feed for PR #2](https://github.com/SubpixelDynamics/Solstice/pull/2).

### Offline assets

Releases package the checked-in ROUTE.DAT directly. Route regeneration is a separate developer task. On a host with VC6 SP6 and the SDKs, run build.cmd first, then tools/compile_route.cmd after changing the camera or static geometry. Rebuild before running tools/test_route.cmd. The route compiler records the actual camera-dependent mesh choices and moving-object markers for both ranges. It rejects offscreen commands and tests whole-cell coverage with a depth guard. The independent host check compares the indexed path to procedural geometry and tests sampled depth with rejection enabled and disabled. The engine still transforms and clips visible geometry, shades vertices and animates the machinery, banners, water and particles at run time. The replay diagnostic alone uses projected lists stored in system RAM.

tools/showcase.py regenerates VAULT17.DAT and src/vault17.h with NumPy, OpenCV and Pillow. The atlas uses inset UVs, dark gutters and black tail levels. Repeating surfaces stay separate.

## View distance

Since 1.4 the benchmark defaults to **Extended**. Press **R** in setup or use `--range classic` to reproduce the earlier visibility settings. Use `--range extended` to select the new settings explicitly. Compare scores only at matching ranges. Check RUN.LOG when sharing results.

Extended keeps distant landmarks and tree crowns visible earlier, fades selected lights and effects, and carries surface detail farther into the distance. Sun Vault already drew its main architecture throughout the flight. The longer detail range uses the same texture bank but can increase rendering time. Some small props and particles still have limited range.

## Choose a flight

**Sun Vault** follows the Arcade, Canal and Orrery. **Neon Rain** starts at street level in a night market, passes under the express line and climbs around a rooftop transmitter. All five flights support the same controls. Each uses a single resident texture set by default.

For other scenes in **BENCH.EXE**, press **S** to switch scenes, or run **BENCH.EXE --preset 4 --scene city**. Use **--scene vault** for the original. Compare results within one scene and preset.

### Jade Falls

Run **BENCH.EXE --preset 4 --scene jungle**. The camera follows macaws beneath vine-covered bridges, emerges between twin waterfalls and climbs over the flooded shrine. The three timing sections are River, Falls and Shrine. Keep JUNGLE.DAT beside the executable.

![Jade Falls on an emulated 4 MB Rage Pro](docs/jade-falls.png)

The foliage uses CIF chroma keying. Watch the edges of palm fronds for opaque rectangles or missing leaves on physical cards. Reduced reflections omit the mirrored forest, while full reflections include the near riverbanks. The packed artwork includes both VQ and RGB565 chains. To regenerate the jungle bank on Windows, run **python tools/jungle.py** with NumPy, Pillow, OpenCV, SciPy and the Impact font installed.

### Two additional Neon Rain flights

| Demo | Launch | Route |
| --- | --- | --- |
| Skyline Express | --scene sky | Chase a courier and an automated cab through signal gates above and below the express trains. |
| Low Tide | --scene deep | Dive through illuminated pressure rings, past jellyfish and rays, into a submerged relay. |

Both are scripted benchmark flights. Select them with **S** or the command-line options **--scene sky** and **--scene deep**. They reuse CITY.DAT with per-flight replacement textures in SKY.DAT and DEEP.DAT. These replace slots before registration and require no extra local texture memory. The reflections control enables accent passes in both new flights. Reduced and full are equivalent there.

## Share a result

Include CPU and clock, chipset, exact card and VRAM, AGP or PCI, OS and driver version. Attach a ZIP containing LOGS, CURRENT.TXT and LASTRUN.TXT after checking for machine details. Mention any corruption or missing effects, even if the run passed. If the driver hangs, stop testing and report the last visible scene and CURRENT.TXT.

FPS includes presentation and driver waits. The 1% low uses the mean duration of the slowest 1% of frames. A successful API call alone cannot establish image quality.

For emulation, avoid the original optimized 86Box build 52414745 with 8 MB. Use the [Rage Pro register mapping fix](https://github.com/SubpixelDynamics/86Box/commit/5b084e3b035ca1afeae8f3cd743c225841158917) or a build containing it. Physical cards do not need an emulator patch.

## Build

Use Python 3 on Windows and run **python release.py**. The script expects sibling VC6-SP6, ATI-SDK and DirectX-SDK trees or the CIFVSDIR, CIFSDK and CIFDX paths shown in the [workflow](.github/workflows/ci.yml). These dependencies are private. The packed artwork for all five flights is included in the assets directory. Run **python tools/test_bank.py** to verify it without the SDKs.

With VC6 builds enabled, main-branch build changes trigger a VC6 SP6 x86 build, option tests and a checked ZIP release. Pull requests run the public checks without access to the private dependencies.
