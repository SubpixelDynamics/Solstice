# Solstice 1.10 fill-rate tests

## Collect a physical result

Extract the kit to a new writable directory with 128 MB free. Use the installed ATI3DCIF on Windows 98. Run **TEST110.BAT** once and leave it focused. Allow roughly half an hour or longer on a physical system. A slow, uneven first pass is expected while the program reads back image pairs. Each timed trial covers the whole flight in 72 frames.

A failed process is listed in TEST110.TXT and the batch goes on. Escape aborts one process. A driver hang or system crash can still stop the batch. Save LOGS and TEST110.TXT and include CURRENT.TXT and LASTRUN.TXT if the run was interrupted. Review the logs for system information before sharing. Include the CPU and clock, card, bus, VRAM, CIF driver and refresh rate. For one isolated rerun use a separate directory and e.g. `BENCH.EXE --fill walls`.

Run the bundled script on a modern host with Python 3.9 or newer. A folder or ZIP works. Multiple sources can be supplied for non-overlapping parts of one run. Keep different machines and builds separate.

```
python RANK110.PY results.zip
python tools/rank110.py LOGS -o results.csv
```

## What is ranked

The reference is Swift on Accelerated Sun Vault at 640x480x16, extended range, 100% particles and blit. It combines shared ring corners, direct clipped polygon submission, a fast interior face path, ring lighting reuse and fewer temporary state bindings. All ranked cases use live geometry, the existing visibility data and the same 17-texture VQ-based working set. The new sort tables, triangle pointers and subdivision scratch space use system RAM.

Three timed trials follow the checks and warmup. Median frame FPS includes presentation and blocking synchronization. Stage times are CPU elapsed times and can include waits inside CIF. An API success alone says nothing about pixels.

- **Pixel-perfect** requires equality at all 24,576,000 backbuffer pixels (72 route views and eight extra views). A nonzero or missing Swift self-check withholds this ranking. A faster exact case can still be slower on another machine. The check covers sampled frames before presentation.
- **Quality-adjusted** groups changed images using median FPS and mean absolute error across all RGB channels and pixels. Each channel difference is scaled from native 5 or 6 bits to 0-255 and truncated to an integer. Tier 1 contains every case for which no other changed-image case is at least as fast and accurate and strictly better on one measure. Removing those cases gives the next tier. Cases within a tier are listed by speed. Inspect peak error and changed-pixel counts for localized problems. Error includes any variation measured by the controls. A small mean cannot rule out shimmer or a visible seam.
- **Controls and diagnostics** stay separate. The first four runs render each view twice on the same path. Changing only the Z clear, dither state or readback sequence helps isolate repeatability problems. The final four runs isolate material costs, blocking waits and the matched texture format pair.
- **Incomplete and invalid runs** are recorded separately. The script checks the build and machine identifiers, trial count, frame sequence, FPS arithmetic, comparison coverage and residency. It writes a partial report even if some flights failed. A nonzero exit signals missing or failed cases. Do not use an old result folder with duplicate cases.

## Case map

| Flights | Cases | Question |
| --- | --- | --- |
| 1–4 | control, locktest, nodithertest, fencetest | Is Swift repeatable with the normal path, locked depth fill, dither disabled or an extra blocking read before comparison? |
| 5–8 | local, bands, large, prepass | Do 16 stable depth bins per material, four across materials, large triangles first or a Z prepass help? CIF uses zero source and unit destination blend factors in the untextured prepass. The color pass tests equal depth without rewriting it. |
| 9–12 | crop, corners, reject, hidden | Do trimming UVs and geometry together, switching more sprites to octagons, earlier offscreen rejection or testing whole triangles behind opaque surfaces help? |
| 13 | walls | For material 9, split large projected triangles into four only if a child can be skipped. Test against up to 32 earlier opaque triangles with inset edges and a depth guard. |
| 14–20 | bilinear, nearest, miplinear, fxfilter, waterfilter, wallfilter, affinefx | Compare CIF filters 2, 0 and 4 against 5 on the main pass, then override individual effects, water, wall or effects perspective state. Other passes retain their explicit overrides. |
| 21–26 | lockclear, cpuclear, flip, waterz, addfx, nodither | Compare blocking vs asynchronous depth fill, CPU clear, presentation, disabling water Z writes, screen blending instead of additive glows and disabling dither. |
| 27–36 | p0 through p9 | Sweep every CIF perspective level. p3 repeats the default. |
| 37 | blendfast | Combine cropping with mip-linear filtering. |
| 38–39 | material, fences | Look at MATERIAL.CSV and STATES.CSV for driver calls, or FENCES.CSV for per-pass RenderEnd, blocking backbuffer read and restart. Forced waits change the workload. |
| 40–41 | vq128, rgb128 | Compare the original renderer at identical 128 caps. Its different texture bank and pass count preclude ranking it against Swift. Both runs save eight captures. |

The area columns sum projected triangle area divided by frame area and averaged over checked views. They cover the direct world lists including extra prepass draws. Sky, detail and title calls are excluded. These are submission estimates before depth testing, not GPU pixel counters. Saved triangles are summed over checked views. Negative values indicate extra submissions. The fixed setup is recorded in FILL log entries. These identify runtime overrides on top of the common base options.

## Local Win98 validation

The optimized 86Box 52414745 executable ran on a private desktop with an emulated 4 MB Rage Pro and CIF 4.10.1.2628. Two consecutive boots ran flights 1–22 and 23–41 under the guest watchdog. Both returned normally. The command sequence matches TEST110.BAT. All 41 flights, 119 timed trials and 2,960 image pairs completed on the same executable (SHA-256 `2e17b60956b2dbf7bacc0f4780cee3d6cc3c0846c0081c63ede7f63f7e29272c`). Eight Swift captures also matched the prior development build. All 33 ranked cases used 420,864 texture bytes and reported 1,905,792 free video bytes.

- Swift measured 88.17 guest FPS. All four self-comparisons were clean. Nineteen cases had zero pixel differences and fourteen had differences. Every perspective level matched Swift on this setup. The fastest exact case, p0 at 88.18 FPS, was effectively tied with Swift.
- The fastest changed case, blendfast at 88.52 FPS, changed 10,791,477 pixels over 80 views. A 0.4% gain does not justify choosing it as the default. Local depth sorting changed just 508 pixels but ran slower at 85.07 FPS.
- Splitting walls removed one child in 80 views. Hidden sprite testing rejected 92 triangles. These paths measured 78.04 and 70.61 FPS. The prepass measured 64.16 FPS. Their CPU and submission costs exceeded any benefit on this emulator.
- At matched 128 caps the original renderer reported 152,064 texture bytes for VQ and 1,188,864 for RGB565. Speeds were 35.57 and 35.90 FPS respectively.

The results are from the short benchmark. They do not establish physical speeds or output equality on another driver. The repeatability controls and format comparison are particularly important to rerun on the physical card.
