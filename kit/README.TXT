SOLSTICE   /   BENCHMARK EDITION   1.10
Five flights  |  Windows 98  |  ATI3DCIF  |  DirectDraw

Start with PULSE.BAT, then VEIL.BAT and DAWN.BAT if time permits.
Keep LOGS and the matching .TXT reports, including failed runs.

PULSE   /   LIVE GEOMETRY PREPARATION

Extract all files to a fresh folder. Run FLYPULSE.BAT for 630 frames.
PULSE.BAT times Veil and Pulse for three short trials each with captures,
checks Veil against itself, then compares Pulse against Veil. It continues
after failures. Return PULSE.TXT and every new LOGS folder.
Use the same settings as Veil. Keep ROUTE.DAT and VEIL.DAT with BENCH.EXE.

VEIL   /   OPAQUE AND WATER VISIBILITY

Extract the entire ZIP to a fresh folder. Keep VEIL.DAT with BENCH.EXE.
Run FLYVEIL.BAT for the full 630-frame accelerated Sun Vault flight.
Run VEIL.BAT to time Dawn, Stone (opaque), Tide (water and effects)
and Veil (both) with three short trials each. The last four runs check
Dawn against itself and each change against Dawn. Keep all LOGS folders,
including failures. A self-check difference means the baseline varies.
Use 640x480, high geometry, reflections on and 100 percent particles.
The extra visibility table uses system RAM. Texture residency is unchanged.

DAWN   /   SKY OPTIMIZATION

Extract to a fresh folder. Keep BENCH.EXE and ROUTE.DAT together.
Run FLYDAWN.BAT for the optimized 630-frame Sun Vault flight.
Run DAWN.BAT for a short comparison. It times Swift and Dawn first
(three trials and eight captures each), then compares Swift to itself
and Dawn to Swift. Image differences stop the affected check only.
Keep LOGS and DAWN.TXT. A time alone does not verify the image.
The full 1.10 battery below retains its original Swift reference.

TEST110.BAT   /   SUN VAULT

Extract to a fresh writable folder with 128 MB free. Use your installed
ATI3DCIF driver. Keep the window focused and run TEST110.BAT once.
This is a long unattended test. Brief black screens between runs are
normal. Each 72-frame trial covers the entire route regardless of FPS.
The slow backbuffer checks happen BEFORE timing. Let them finish.

41 flights run in separate processes. A returned error is recorded in
TEST110.TXT and the next flight starts. Escape ends the current flight.
A driver hang can still require manual recovery. TEST110.TXT lists
process errors. Image differences are reported in LOGS, not as crashes.
To repeat just one case use BENCH.EXE --fill walls in a fresh folder.
Do not mix --fill with other options. See BENCH.EXE --help for case names.

Please send the whole LOGS folder and TEST110.TXT zipped, plus CPU,
clock, card, bus, VRAM, driver and refresh rate. Include CURRENT.TXT and
LASTRUN.TXT for failures. Review machine details before sharing.
You do not need Python on the Win98 PC.

On a modern PC with Python 3.9 or newer use either command
  python RANK110.PY LOGS
  python RANK110.PY results.zip
This writes RANK110.CSV. Use one battery per report. Missing or failed
flights are retained and the tool returns a nonzero status for them.

  1-4   Swift repeatability, locked Z clear, dither off, extra readback
  5-8   Within-material depth sort, cross-material bands, big triangles
        first and a depth prepass using destination-preserving blending
  9-12  Crop glow borders, tighter corners, offscreen and hidden sprites
  13    Split large wall triangles only when a child can be rejected
  14-20 Bilinear, point, mip-linear, effects, water, walls, affine effects
  21-26 Locked and CPU depth clears, flip, water depth writes off,
        screen blending for glows, dithering off
  27-36 CIF perspective settings 0 through 9, including the level 3 control
  37    Crop plus mip-linear filtering
  38-39 Material timings and forced pass waits, excluded from rankings
  40-41 Original renderer at matched 128 texture caps, VQ and RGB565

The reference is Swift (Weld + Trim), Accelerated 640x480x16, blit,
extended range. Three timed trials per case except the two profiling
diagnostics. 80 paired backbuffers per check. The format pair has
separate captures and timings because it uses a different renderer.

Exact means zero changed pixels on all tested views and a clean Swift
self-check. Rank is by median FPS. A failed control withholds exact
rankings. Quality tiers use measured FPS and mean absolute RGB error
on a 0-255 scale. Tier 1 has no other changed-image case at least as
fast and as accurate with one strict improvement. Peel off that tier
and repeat. Check peak error and changed counts too. Low average error
can hide visible seams. Delta is percent FPS versus the Swift control.
Report data is specific to this machine and driver.

SUBMIT.BAT AND RECHECK.BAT

Run SUBMIT.BAT to compare Lean against Trim (fewer state changes),
Weld (shared ring lighting and faster ring fronts) and Swift (both).
The last two flights profile Lean by material and with pass boundaries.
Run RECHECK.BAT for Base/Base and Turbo/Turbo repeatability checks,
then independent timings of Base, Turbo, Indexed, x87, Sprint, Lean
and Swift. These independent timings do not certify image accuracy.
Both batches continue after errors. Keep LOGS and the matching .TXT.
The short test covers the entire camera route in only 72 frames.
Use --frames 630 for smoother motion at the same measured FPS.

LIVE5.BAT

Run LIVE5.BAT for eight 72-frame Accelerated flights, three trials each.
Use a fresh folder. Keep LOGS and CURRENT.TXT if anything stops.
  1  Sprint reference      2  Core     moving crystal occlusion
  3  Thin     sample gaps  4  Rim      shared ring projections
  5  Fan      clipped fans 6  Dense    interior static faces
  7  Lean     Rim + Fan + Dense
  8  Rush     all five
Flights 2-8 check 80 views against Sprint before timing. For a long run
use BENCH.EXE --renderer accelerated --present blit --frames 630
with --profile --path rush --checkpixels on the same line.
These experimental paths are opt-in. TEST19.BAT still compares to Turbo.

LEGACY   /   SUN VAULT 1.9

Extract into a new writable Win98 folder with 128 MB free on disk.
Run TEST19.BAT on a 4 MB or 8 MB Rage Pro and keep the benchmark focused.
Allow the untimed pixel checks to finish. Each of four 72-frame flights
uses 640x480x16, Accelerated, extended range, blit and three timed trials.
  1  Turbo reference     2  Indexed triangles
  3  x87 transforms      4  Sprint
Flights 2-4 compare all 80 views against Turbo before timing. A single
changed pixel stops the batch. Save LOGS including captures, CURRENT.TXT
and LASTRUN.TXT. Include CPU, clock, card, VRAM, bus, driver and refresh
rate. Review the machine details before sharing logs.
Run SPRINT.BAT for the long 630-frame comparison against Turbo's pixels.
Use separate folders for optional suites. The checks take time on Win98.

SEVEN.BAT runs the Turbo baseline and ten live variants, three trials
each. Each variant uses --checkpixels against Turbo before timing.
Save LOGS and CURRENT.TXT, including any failed flight. No playback data
is used by this suite. All modes use Turbo's standard texture set.
  indexed     share two corners in each eligible pair of triangles
  batch       gather and transform unique interior vertices per frame
  light       evaluate identical static lighting expressions once per frame
  topology    look up polygon clipping operations from vertex signs
  materials   specialize static lit and unlit surfaces
  x87         use assembly for the static camera transform
  six         combine the above six with triangle submission
  sprint      build pointer lists during emission, use x87 and material loops
  quads       use native CIF quads on constant-texel additive sprites
  seven       combine all seven
Native quads run last with mandatory pixel checks. General textured
quads changed pixels in the emulator, so these modes restrict native
submission to constant-texel additive sprites. They require an eligible
sprite and zero changed pixels before timing. If a check fails, the
batch stops. Sprint also uses a depth check during halo merging.
No new mode is enabled by default.
The on-disk route is unchanged. The default path remains base.

CLIP.BAT tests seven real-time modes on the short Accelerated flight.
It runs three timed trials per mode. Keep the entire LOGS directory.
base and live provide the reference points. The remaining modes add
these changes to live, with no precomputed vertex playback.
  interior    skip plane tests for faces completely inside the view
  edges       interior plus the ordered clipping planes for boundary faces
  mirror      skip reflected faces that produce no triangles
  compact     filter the command list once at load time
  turbo       combine edges, mirror and compact
Only the recorded Sun Vault camera positions support these shortcuts.
Use the same settings described below for --path. A mismatch stops the batch.

PATHS.BAT runs seven 72-frame Accelerated tests at 640x480 with blit.
Keep the entire LOGS folder. The default --path base uses the previous
renderer. triangles and reflections remove occluded geometry. rings
reuses matching orrery meshes. sprites specializes unclipped particles.
live combines those four. packed precomputes live geometry in system RAM,
verifies decompression and times playback separately. Setup is excluded.
The stream limit is 112 MiB. Use a short run first on low-memory machines.
Do not rank packed playback against real-time geometry generation.

--checkpixels in PATHS.BAT and CLIP.BAT compares with base at identical
settings before timing. A single differing 16-bit pixel fails the run.
Use Accelerated or Showcase with high geometry, --pvs both, 640x480
and 72 or 630 frames. Leave adaptive and --diag off for these paths.

This is a standalone, non-playable benchmark. No game files are required.
Target hardware is a Rage Pro AGP with a working 16-bit DirectDraw mode
and ATI3DCIF.DLL. The development guest uses ATI3DCIF 4.10.2628.
Use your installed driver. The archive includes no driver or system DLLs.

VISIBILITY TEST   /   DEVELOPMENT BUILD

Run CULL.BAT in a fresh folder. Six short Accelerated flights compare
the previous indexed route, extra static culling, particle culling and
both optimizations, followed by the baseline and both with 400% motes.
The default presentation is flip. Keep LOGS and any CURRENT.TXT.

--pvs base, geometry, particles or both selects the extra culling.
These masks apply only to the 640x480 high geometry indexed Sun Vault
path with Accelerated or Showcase and 72 or 630 frames. Other modes
keep the previous behavior. Base retains the original route culling.

--checkpixels renders each view twice before warmup, including eight
capture views. It compares the two 16-bit backbuffers, logs PIXEL_CHECK
and fails on any difference. Progress goes to RUN.LOG every 32 views.
This can take longer than the timed pass. It tests the current driver
and settings only. For the long check use

 BENCH.EXE --renderer accelerated --frames 630 --checkpixels --profile

PRESENTATION TEST   /   DEVELOPMENT BUILD

Run BIND.BAT in a fresh writable folder. All four flights use Accelerated
at 640x480, classic range, 72 frames. The first pair captures eight views
before presentation and times normal flipping followed by blitting.
Check for tearing or other display artifacts by eye. Captures cannot
show tearing. Blitting adds a framebuffer copy and may be slower.

The second pair adds --tracebind. BIND.CSV logs the front buffer's
GetFlipStatus result just before the backbuffer lock, then query, lock,
unlock and CIF target setup times in ms. 8876021C means still drawing.
Other nonzero values can indicate unsupported queries or errors.
Use these two runs for diagnosis only. Keep LOGS from all four runs.
--present flip is the default. Use --present blit to try copying.
Do not combine --present with the legacy --opt blit.

LEGACY TEST18 SUITE   /   SUN VAULT 1.8

Extract the entire ZIP into a fresh writable folder. Stay in Windows 98
and leave the benchmark focused. Dark screens while loading are normal.
Allow 128 MB of free disk space for the kit, captures and logs.

For the previous suite, run TEST18.BAT in a fresh folder. Leave it
focused for eight 72-frame flights at 640x480x16, Classic range, 4 MB.
Send the LOGS folder, including captures, and your hardware and driver
details. On failure keep CURRENT.TXT and LASTRUN.TXT too.

 1-5   Original, Single, Hybrid, Accelerated (async), Showcase
 6     Accelerated with locked Z clears. Compare with flight 4.
 7     Accelerated CPU breakdown. Exclude this run from FPS rankings.
 8     Accelerated with 400% particles. Compare with flight 4.

Flights 4 and 6 save eight matching views each after timing. Report any
flashing or stale geometry. For an individual check use
 BENCH.EXE --renderer accelerated --profile --frames 72 --zclear lock
Replace lock with async for the default. Both use DirectDraw depth fill
when available. Async checks the first fill and skips later Z locks only
when the pitch matches. Lock checks every fill. Original needs --opt clear
to request DirectDraw. RUN.LOG ZCLEAR counts actual CPU, locked and async
clears per trial. CPU fallback makes this comparison inconclusive.

Open BENCH.EXE and press F1, F2, F3 or F4 to load a Sun Vault preset.
R toggles Classic and Extended range. Enter starts. Esc cancels between
driver calls. F1 restores the original setup controls. The other scenes
still use the original renderer. Single from 1.6 remains available.

 F1 ORIGINAL.BAT   Original multipass reference
 F2 HYBRID.BAT     Prelit with nearby detail and reflected piers
 F3 ACCEL.BAT      Indexed static geometry, cached lighting, visibility,
                   clipped reflections, sky masks and a VQ effects atlas
 F4 SHOWCASE.BAT   Accelerated plus warm and cool pillar and floor tiles

FOUR17.BAT runs all four in order, 630 frames each at 640x480x16 Classic.
Use TEST17.BAT for the diagnostic sequence below. Keep logs separate.
AUTO17.BAT selects resolution between flights. It tries 72-frame
Accelerated pilots at 640x480, 512x384 and 400x300. The first to reach
20 FPS gets the full flight. Otherwise it tries a full 320x240 flight.
A driver error stops selection. The 20 FPS target is not guaranteed.

EXTENDED DIAGNOSTICS   /   TEST17.BAT   /   21 RUNS OF 72 FRAMES

  1-4    Original, Hybrid, Accelerated, Showcase
  5      Prepare only. No rendering or presentation.
  6      Replay projected lists from RAM. Includes copying and drawing.
  7-8    Solid geometry only, untextured then textured. No sky or effects.
  9      Disable depth. Expect broken occlusion. Sky moves to the start.
 10-11   Disable the rejection list, then generate the scene live.
 12      Draw the full sky first. Compare 9 against 12 for depth cost.
 13      Time materials and estimate submitted screen area.
 14-16   Batches of 48, 192 and 1536 vertices. Run 3 uses 768.
 17-18   Perspective correction 0 and 9. Run 3 uses 3.
 19-21   512x384, 400x300 and 320x240, compared with 640x480 in run 3.

Runs 5-13 are diagnostic only. Use elapsed milliseconds, not scores.
Runs 3, 4, 10 and 11 each write eight untimed PPM views. Compare 3 with
10 and 11 to check visibility and lighting. Different perspective settings
can change image quality. Rendering times include CPU and driver waits.
TL17.BAT and MESH17.BAT are optional separate driver tests. Each requests
an alternate vertex or submission API. Check the pictures even if all
calls succeed. These paths may be unsupported on your driver.

Zip the new LOGS folders and include CPU, clock speed, card, VRAM, bus,
driver version and refresh rate. If it stops, copy CURRENT.TXT and
LASTRUN.TXT before retrying and note the flight number. Inspect logs for
machine details before sharing. Each BENCH.EXE line can run independently.

BENCH --renderer accelerated --range classic --frames 72 --profile
BENCH --renderer showcase --batch 768 --capture
BENCH --renderer accelerated --frames 72 --diag replay

The compiled route supports High geometry for the standard 630 and 72
frames and eight captures at either range. Other geometry or frame counts
use live generation. RUN.LOG records ROUTE_MODE. Keep ROUTE.DAT,
VAULT17.DAT, PRELIT.DAT and QUALITY.DAT beside BENCH.EXE.
The prelit requirements below also apply to Accelerated and Showcase.
--batch accepts 48, 192, 768 or 1536 vertices. --target accepts 20 or 30
and returns exit code 4 if a completed run falls below the target.
Replay is limited to 72 frames with a 32 MiB system RAM ceiling.

LEGACY SUN VAULT   /   VERSION 1.6

Extract the complete ZIP to a fresh writable folder. Run PAIR.BAT for two
630-frame Classic flights at 640x480x16. Original runs first. Both flights
use the same camera positions. Keep the window focused.
For a shorter physical test run TEST16.BAT instead. It does not depend on
the 1.5 combined test. Copy CURRENT.TXT before retrying a failed run.

  ORIGINAL.BAT    Original multipass renderer (default), Extended range
  SINGLE.BAT      Prelit VQ surfaces, Extended range
  HYBRID.BAT      Nearby detail, sharper dial and flares, reflected piers

Use BENCH --renderer original, --renderer single or --renderer hybrid.
The new modes require QUALITY.DAT and PRELIT.DAT, Sun Vault, one set,
VQ, mipmaps, default 512 cap and nine source lights. Omit --opt.
Textures use individual caps. The 512 setting retains the title.
Baked lighting approximates nine lightmaps with repeating material tiles.
Moving orrery reflections use geometry. Surrounding reflections are an
animated approximation. Use --reflection off to disable both.
Single pass refers to solid surfaces. Sky, translucency, glows and title
are still separate. Expect different lighting, texture sharpness and halos.

TEST16.BAT   /   NINE FLIGHTS OF 72 FRAMES EACH   /   CLASSIC
  1-3   Original, Single, Hybrid at 640x480 (Hybrid saves eight views)
  4-5   Material timing and projected area, Single then Original
  6-7   Single with pass fences, then CPU timing
  8-9   Single at 512x384 and 320x240

Exclude 4-7 from FPS comparisons. Send the nine new LOGS folders, the
card and CPU details and any visual issues. If a run stops, also include
CURRENT.TXT from the benchmark directory. To repeat a test, copy its
BENCH.EXE line from TEST16.BAT. Add --capture to save eight untimed views.

LEGACY PHYSICAL CARD TEST   /   VERSION 1.5 SEQUENCE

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
and emission (material setup, list assembly and culling). On indexed
routes cache_ms covers shared vertex lookup and filling missing entries,
including their transforms, clip codes, lighting and projection. Those
costs are excluded from the separate stage columns. For a cached quad,
project_ms includes copying projected values and applying UVs. CPU_CLOCK in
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
