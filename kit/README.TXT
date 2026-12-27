SOLSTICE   /   BENCHMARK EDITION   1.5
Five flights  |  Windows 98  |  ATI3DCIF  |  DirectDraw

This is a standalone, non-playable benchmark. No game files are required.
Target hardware is a Rage Pro AGP with a working 16-bit DirectDraw mode
and ATI3DCIF.DLL. The development guest uses ATI3DCIF 4.10.2628.
Use your installed driver. The archive includes no driver or system DLLs.

PHYSICAL CARD TEST   /   VERSION 1.5

Extract the complete ZIP into a fresh writable directory. Run TESTALL.BAT
from that directory. Stay in Windows 98 and leave the benchmark focused.
Screens may go black during texture loading and display mode changes.
There are 21 automatic Sun Vault flights. ESC stops the
sequence between calls. A driver hang may prevent ESC from working.

Send the 21 new folders under LOGS in one ZIP. Include the CPU and clock,
card, VRAM, AGP or PCI, driver, display refresh rate and any visible errors.
Include CURRENT.TXT and LASTRUN.TXT if interrupted. Review logs for machine
details before sharing. No driver files are needed in the report.

Each flight uses Classic range and 72 measured frames. The baseline is
640x480x16 with the 4 MB preset. Runs 20 and 21 change display mode.
This short route samples the entire camera path. Compare within this
sequence only. The short 1% low is just the single slowest frame.
Runs 1, 12 and 15 save eight matching PPM views after timing. Allow
about 22 MB extra for those images. The batch stops on a nonzero exit.
Run 14 repeats the baseline to show drift. Check for a completed run 21
in LOGS even if the console closes.

Run  Option      Mask   Change from the baseline
 1   base          0   Original 4 MB settings
 2   sky           1   Depth test sky and sun after opaque objects
 3   sun           2   Replace five inner sun draws with one RGB565 map
 4   front         4   Sort solid triangles near to far per material
 5   glow          8   Crop faint outer edges of glow sprites
 6   textures     16   Choose 64 to 256 caps by material, retain title
 7   clear        32   Request DirectDraw depth fill with readback
 8   bake         64   Bake aligned pillar lighting into RGB565
 9   lod         128   Simplify distant rings, arches and tower tops
10   cull        256   Reject faces hidden by large opaque quads
11   blit        512   Compare a DirectDraw blit with normal flipping
12   all         511   Combine runs 2 through 10, retain flipping
13   lean        511   All plus low geometry, reduced reflections,
                       detail off and 25 percent particles
14   base          0   Repeat run 1 without captures
15   sync          0   Synchronize after each major render pass
16   material      0   Time texture changes and draws, estimate coverage
17   cpu           0   Time geometry generation, transforms and lighting
18   vq128         0   128 cap, VQ and mipmaps
19   rgb128        0   128 cap, RGB565 and mipmaps
20   512x384       0   Baseline at 512x384x16
21   320x240       0   Baseline at 320x240x16

If a driver rejects a mode, send the partial LOGS and note which one.
There is no automatic reduction of the resolution or the texture size.
Compare 18 with 19 for format cost. Compare 1 and 14 with 20 and 21 for
resolution scaling. Each comparison follows the same 72 camera positions.
Changing display mode can change refresh, pitch and driver behavior.
Resolution also affects the subpixel triangle rejection threshold.

DETAILED DIAGNOSTICS

Runs 15 to 17 deliberately change timing. Exclude them from score
comparisons. Each --diag choice enables --profile. Use one per launch.
Use --diag off to disable the extra instrumentation.

BENCH --range classic --frames 72 --diag sync --capture
BENCH --range classic --frames 72 --diag material
BENCH --range classic --frames 72 --diag cpu

FENCES.CSV records sky, opaque, layers, water/effects and title for
each frame. CIF RenderEnd precedes a blocking backbuffer lock, sample
and unlock. The same context starts again after each intermediate pass.
The title uses the usual final completion and has no restart. Compare
submit_ms + end_ms + lock_ms. The restart cost is listed separately.
These are CPU elapsed times including waits. This changes normal CPU/GPU
overlap and cannot provide GPU timestamps. Compare run 15 captures with
run 1 before relying on these results.

MATERIAL.CSV totals texture selections, draw calls and submitted screen
area by pass, geometry source and texture slot per trial. IDs are zero
based. Source and texture -1 mark the title fade with zero source blend.
Divide select_ms and draw_ms by frames for per-frame costs. A call can
wait for earlier commands. STATES.CSV totals each CIF state by name.
TMAP_SELECT includes initial binding and overlaps material select time.
Do not add these times to PROFILE.CSV.

The screens_per_frame column is clipped triangle area divided by display
area and measured frames. Add it across materials for a pass or frame
average. This estimates submitted overdraw before depth tests, masks,
edge rounding and transparent texels. It does not count actual pixel writes.

CPU.CSV splits scene preparation into generation (including camera and
scene traversal), camera transforms, clipping, projection, lighting/fog
and emission (material setup, list assembly and culling). CPU_CLOCK in
RUN.LOG identifies the timing source. With RDTSC, cycle counts give the
relative phase weights. Each frame is scaled to the measured elapsed
preparation time. A machine without RDTSC falls back to frequent timer
reads, which can be expensive. CLOCK_DIAGNOSTIC calibrates the Windows
timer only. CPU timing is approximate and includes instrumentation.
Use normal PROFILE.CSV prepare_ms for the regular geometry total.

Sun Vault examples for MATERIAL.CSV
  Opaque source 1 includes trim, tower tops and the sides of the rings.
  Source 2 includes columns. Source 9 includes buildings and back walls.
  Source 6 in the sky pass is sunlight. In effects it covers glow sprites.
  Lightmap source numbers identify the secondary vertex lists, not the
  original surface. Compare texture 19 with columns and 20 with buildings.
  Reflected geometry shares the source material with the primary view.

LEAN.BAT runs the lighter variant for 630 frames. Run 13 changes several
settings at once and measures a possible preset for a slower card.
FAST.BAT shows the full 630-frame combined experiment. The name is a
shortcut, not a prediction of performance. BENCH.EXE alone keeps the
normal settings and Extended range. Tuning switches are opt-in.

BENCH --preset 4 --range classic --opt all --profile
BENCH --preset 4 --range classic --opt lod --opt glow --profile
BENCH --preset 4 --range classic --opt base --profile

Repeat --opt to combine switches. Base clears previous switches. Profile
works on every flight. The optimizations target Sun Vault only. Sun and
bake require one resident set. Bake requires at least one lightmap.
The extra RGB565 textures are prepared from the original bank before
timing. They count towards the memory limit. Lighting, LOD, sun, glow
and texture choices may change the picture. Culling and sort costs may
exceed their benefit. Depth fill can be implemented by the driver in
software. Check DEPTH_FILL in RUN.LOG for a CPU fallback on rejection.

PROFILE.CSV contains per-frame host CPU elapsed milliseconds. It splits
geometry preparation, target binding, depth clear, state and RenderBegin,
sky, opaque drawing, detail and lightmaps, water and effects, title,
RenderEnd, completion and presentation. The last columns count draw
calls, state calls and faces rejected by the occlusion test. CPU time
includes blocking driver calls. A queued flip can delay the next frame.
Stage timings overlap the older RESULTS.CSV categories. Do not add
the two files together. Profiling adds timer reads and writes the CSV
after timing. Profiled captures follow all measured passes. Compare both
the official wall FPS and the rate through present in SUMMARY.TXT to
spot pauses outside frames. Keep profiling identical for A/B measurements.

FIRST RUN

1. Extract all files to a new writable directory, e.g. C:\SOLBENCH.
   Allow 64 MB free for the program and logs, more for optional captures.
   Start from a desktop of at least 640 x 480. Close other 3D programs.
2. Run BENCH.EXE for setup. S switches scenes. Up/Down select a row. Tab moves
   between columns. Left and Right change the selected value. Choose the
   profile FIRST. Loading a profile resets the other rows.
3. Press Enter and let the 630-frame flight finish. The screen goes black
   during the mode switch and texture loading. The flight is silent.
   Escape or loss of focus aborts between calls. Avoid Alt-Tab.
4. Press Enter on the report to exit. Each run creates a fresh log folder.
   Restart BENCH.EXE to change settings. The previous logs are retained.

For the first hardware test use FOUR.BAT even on an 8 MB board. Then try
RGB.BAT and DUAL.BAT. These show the selected profile
for three seconds and the report for 4.5 seconds, then close automatically.
For a longer run choose repeat (3 passes) or stress (10) in setup.
Save other work first. A driver hang can require a restart. If a profile
hangs, stop there and report the last visible scene and CURRENT.TXT.

Please return LOGS, CURRENT.TXT and LASTRUN.TXT with CPU, clock, chipset,
video card, local VRAM, AGP/PCI, OS and driver version. Mention artifacts,
missing effects or crashes. A phone photo of a visual issue also helps.
Check logs for machine details before posting publicly.

8 MB PROFILE

On an 8 MB card try EIGHT.BAT after FOUR.BAT and DUAL.BAT pass. DUAL.BAT
caps Eclipse at 256x256 for 4 MB cards. EIGHT.BAT requires 8 MB.
The full profile passed on a patched optimized 86Box build. Physical
hardware results are still needed. Avoid 8 MB Rage Pro emulation with
unpatched build 52414745. Its register mapping can freeze the emulator.

SCENES

FOUR.BAT runs Sun Vault. CITY.BAT runs Neon Rain with the same 4 MB profile.
SKY.BAT runs Skyline Express. DEEP.BAT runs Low Tide. Both use 4 MB.
Press R for Extended (default) or Classic (1.3 distances). The command
line accepts --range extended and --range classic. Use the same range
when comparing results and check OPTION --range in RUN.LOG.
Press S in setup to cycle through all five without changing your settings.
JUNGLE.BAT runs Jade Falls, a river flight through a flooded sanctuary.
Use BENCH --preset 4 --scene jungle. Keep JUNGLE.DAT beside BENCH.EXE.
River, Falls and Shrine are its three timed sections.
The new flights are scripted visual demos. There are no driving controls.
Skyline Express follows a courier and a partner cab along the rail line.
Low Tide descends through the underwater relay station.
BENCH --scene sky --preset 4 or BENCH --scene deep --preset 4 selects them.
Keep CITY.DAT together with SKY.DAT and DEEP.DAT. The last two files
replace artwork in memory before texture registration, using the same VRAM.
The three timed sections are Launch, Crossing and Sprint for Skyline
Express, or Airlock, Trench and Relay for Low Tide.
Each scene uses one texture bank. Choose a scene before comparing settings.
Neon Rain reports Market, Express and Beacon for the three flight sections.
Use BENCH --preset 4 --scene city --capture for eight untimed screenshots.
The default --scene vault uses the original Sun Vault camera and artwork.

PROFILES

4 MB / Zenith    640x480, VQ, high geometry, 100% particles, 27 maps.
8 MB / Eclipse   640x480, VQ, extreme geometry, 200% particles, 54 maps.
4 MB / RGB565    640x480, high geometry, 100% particles, 27 mixed maps.

All three use nine lightmaps, detail textures, full reflections, depth,
fog, mip filtering, perspective level 3 and opaque bias 8. The VQ set
contains twenty-one 512x512 and six 256x256 maps. RGB mixed uses six
256x256, nineteen 128x128 and two 64x64 maps from the original artwork.
The VQ 4 MB profile allocates about 1924.5 KiB in texture surfaces with
512-byte pitch. Eclipse rotates between two separately registered copies
of that same artwork, using about 3849 KiB. This exercises residency and
selection without changing the scene. It also raises geometry and particle
load. Use the controlled tests below to isolate the cost of each change.

SETTINGS

Mode             320x240, 400x300, 512x384, 640x480, 800x600 or 1024x768.
                 Always 16-bit. Availability depends on the driver.
Texture format   VQ or RGB565. The latter needs much more memory.
Texture cap      64, 128, 256 or 512 per side, or mixed. A cap never
                 enlarges the original. Lower caps start at a lower mip.
Mipmapping       On uses CIF filter 5. Off uses filter 2 and one level.
LOD bias         0 to 15 for opaque geometry. Layers reset to zero.
Perspective      CIF correction level 0 through 9, same projected geometry.
Geometry         Low, medium, high or extreme. Changes arch, ring and
                 cloth tessellation, trim and distant skyline detail.
                 In Neon Rain it changes traffic, cables, towers and rings.
Lightmaps        Off (0), 1, 3 or 9. Fewer maps reuse the selected maps
                 across surfaces. Zero omits the entire lightmap pass.
Detail textures  Toggle two close-range surface detail maps in Sun Vault.
                 For Neon Rain this controls metal detail and the solar disc.
Reflections      None, orrery only (reduced), or mirrored scene (full).
                 Neon Rain uses signs only for reduced reflections.
                 The two new flights use accent passes instead of a mirror.
                 Reduced and full both enable these glints and highlights.
Particles        Scales the 112 drifting motes from zero to 400 percent.
                 Zero also disables the three comet trails. Other light
                 glows, architectural highlights and the sun remain.
                 Neon Rain scales rain and road splashes instead.
Distance fog     Toggle CIF fog. Material shading remains enabled.
Resident sets    One or two. Each set holds all enabled materials.
Texture limit    Auto or a hard cap in KiB for local texture surfaces.
                 Reduce cap, sets or layers if the request exceeds it.
                 No automatic quality reductions or system RAM fallback.
Run mode         One pass, three passes, or ten passes. All are bounded.

The setup estimate adds three 16-bit buffers and a conservative 2 KiB per
VQ palette to the planned surfaces. The bar spans 8 MiB. Driver reserves,
pitch and fragmentation can still cause allocation failure. Palette
storage location is driver-dependent. The final report counts allocated
local texture surfaces only. Uploads are checked after timing.

COMMAND LINE

Run BENCH --help for option values. A profile resets all options to its
defaults, so pass it before overrides. BENCH --plan followed by
options prints a memory estimate without initializing graphics.
BENCH --go runs the defaults without setup. --demo shows timed panels.
Use --frames 30..10000 to resample the entire path, --repeats 1..20 for
an explicit count in single mode, --capture for eight untimed PPMs.
Use 630 frames for normal full-flight comparisons. Example controlled tests:

BENCH --preset 4 --geometry low
BENCH --preset 4 --geometry extreme
BENCH --preset 4 --lights 0 --detail off --reflection off
BENCH --preset 4 --format vq --size 128
BENCH --preset 4 --format rgb565 --size 128
BENCH --preset 4 --sets 2
BENCH --preset 4 --mode 800x600 --size 256
BENCH --preset 4 --run repeat --capture

The full two-set example requires 8 MB. Use identical settings except
for the variable being measured. Texture cap and format are independent.
The 4 MB RGB preset and 4 MB VQ preset test different resolution budgets.

READING THE RESULTS

SUMMARY.TXT has per-pass scores. RESULTS.CSV contains timings in ms.
Use positive trials only. Trial -1 is a two-frame warmup. Trial zero is
the final status. API_OK_UNVERIFIED means the API calls completed. It
does not certify correct pixels. Optional stills are outside timing.
FRAMES.CSV has no header. Columns are test ID, pass, zero-based frame,
milliseconds through presentation and submitted triangles incl. passes.
RUN.LOG contains settings, RAM, driver, resource sizes and API errors.

FPS uses total timed frames / elapsed wall time including the message
pump and periodic log flushes. The 1% low is 1000 divided by the mean
ms of the slowest ceil(N/100) frames. The other readouts include mean
wall ms/frame, worst frame, peak submitted triangles and triangles/s.
Arcade, Canal and Orrery divide the camera route into equal frame thirds.
Their FPS uses frame durations through presentation. Inter-frame logging
is excluded from these section timings and the 1% low. The on-screen
report pools completed passes. Individual pass values are kept on disk.
All measurements use CPU elapsed time including driver waits. Submission
includes scene preparation. No hardware GPU timestamps are available.
