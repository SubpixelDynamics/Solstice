SOLSTICE   /   BENCHMARK EDITION   1.0
The Sun Vault  |  Windows 98  |  ATI3DCIF  |  DirectDraw

This is the standalone, non-playable flight. No game files are required.
Target hardware is a Rage Pro AGP with a working 16-bit DirectDraw mode
and ATI3DCIF.DLL. The development guest uses ATI3DCIF 4.10.2628.
Use your installed driver. The archive includes no driver or system DLLs.

FIRST RUN

1. Extract all files to a new writable directory, e.g. C:\SOLBENCH.
   Allow 32 MB free for the program and logs, more for optional captures.
   Start from a desktop of at least 640 x 480. Close other 3D programs.
2. Run BENCH.EXE for the setup panel. Up and Down select a row. Tab moves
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
Lightmaps        Off (0), 1, 3 or 9. Fewer maps reuse the selected maps
                 across surfaces. Zero omits the entire lightmap pass.
Detail textures  Toggle the two close-range surface detail maps.
Reflections      None, orrery only (reduced), or mirrored scene (full).
Particles        Scales the 112 drifting motes from zero to 400 percent.
                 Zero also disables the three comet trails. Other light
                 glows, architectural highlights and the sun remain.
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
local texture surfaces only. Uploads are checked before warmup.

COMMAND LINE

Run BENCH --help for option values. A profile resets all options to its
defaults, so pass it before overrides. BENCH --plan followed by
options prints a memory estimate without initializing graphics.
BENCH --go runs the defaults without setup. --demo shows timed panels.
Use --frames 30..10000 to resample the entire path, --repeats 1..20 for
an explicit count in single mode, --capture for eight untimed PPMs.
Leave frames at 630 when comparing results. Example controlled tests:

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
