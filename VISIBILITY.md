# Visibility and particle checks

This experiment applies to the fixed Sun Vault camera at 640x480 with high geometry and Accelerated or Showcase. The route has 630 long-flight views, 72 short-flight views and eight capture positions per range. The comparison baseline is the indexed route from e8dc18e, including its earlier static and sky rejection. Other modes retain their existing visibility paths.

## Reproduction

Run CULL.BAT in the development kit on Win98. Use a fresh folder and keep the complete LOGS directory. On the analysis machine run

    python tools/report17.py LOGS cull.csv --suite cull

The six flights use flipping and the classic range. They isolate the previous route, additional static rejection, particle skipping and both together. The last pair uses 400% particles. The comparison renders are separate from warmup and the measured flight. A single different RGB565 word fails the check. Look for PIXEL_DIFF in RUN.LOG for the first changed pixel of each affected view. PIXEL_CHECK includes the extra eight capture views, so its count differs from the trial frame count.

For a longer check use

    BENCH.EXE --renderer accelerated --frames 630 --profile --checkpixels

To compare throughput with less interference from queued flips, use the same presentation method on every run. For example, repeat the following command with base, geometry, particles and both as the last argument.

    BENCH.EXE --renderer accelerated --frames 72 --profile --repeats 3 --present blit --pvs base

Blitting changes display behavior and can tear. Compare backbuffer contents separately from display quality.

## Offline visibility

The route compiler projects static opaque faces and computes a depth bound at each covered pixel. Each occluder must cover the entire pixel plus a margin. The compiler intersects the inward-shifted edges of a convex fan and biases depth away from the camera for slope, nonplanarity and quantization. A target is removed only when the bound is nearer than the closest target vertex over its whole padded screen rectangle. A less conservative center-only test was rejected after it changed pixels in 86Box.

The old route rejection uses bit 15. Bit 14 marks the extra 640x480 rejection. The route includes 56 bytes per view for up to 448 motes. This adds 79,520 bytes on disk and in system memory. No depth field or additional texture is uploaded to the graphics card.

Particle order matters. The original glow code searches the preceding twelve halos for possible merges. Preserve that behavior until there are twelve independent motes at the end of the queue. Subsequent motes have distinct integer depths over that window and cannot overlap within the merge threshold. They can bypass the merge search and skip invisible particles before calculating their positions and billboard corners.

## Host validation

The default route test samples a 160x120 grid. Set CL=/DFULL_DEPTH before running tools/test_route.cmd to check every 640x480 pixel center as well. These grids have different sample positions. The test compares procedural and indexed geometry, checks retained triangles byte for byte in order, rejects omitted triangles visible against the retained depth field and compares the final opaque depth fields.

The host counts prepared triangles before the sky, detail, title and other render passes. The guest counts submitted triangles. Keep the two quantities separate.

## Development validation

The optimized 86Box 52414745 VM ran Win98, ATI3DCIF 4.10.2628 and a 4 MB Rage Pro at 640x480x16. Run SOLN18G produced 1,038 equal frame pairs, including 638 on the extended Accelerated route and five 80-view classic comparisons. Those five tested geometry alone, particles alone, both and both at 400% on Accelerated, plus Showcase at 400%. The eight saved views also matched the previous development executable. These checks compare 318,873,600 pixel pairs. They cover the selected driver and settings only.

The earlier center-only prototype failed one pixel on the 72-frame route and nine pixels on the long route. The final compiler requires whole-pixel coverage by one face.

| Extra culling | Submitted triangles/frame | Median guest FPS |
| --- | ---: | ---: |
| None | 2068.82 | 73.20 |
| Static only | 1984.08 | 75.56 |
| Particles only | 2060.46 | 74.43 |
| Both | 1975.72 | 76.92 |

These are three 72-frame extended Accelerated trials with blitting and 100% particles, using FRAME_TIME in RUN.LOG. The classic range with flipping went from 58.62 to 60.11 FPS at 100% and 53.17 to 56.36 FPS at 400%, each measured once. The report script includes between-frame logging in wall time and will give slightly different results. No physical speed claim follows from emulator timings.

Across 710 host views, the new masks removed 59,715 static triangles and 5,834 effects triangles from 1,408,216 prepared triangles. At 400% particles, effects savings rose to 23,742. Full-resolution depth and triangle order checks passed for both ranges and both indexed renderers. The route uses 79,520 more bytes of system memory.
