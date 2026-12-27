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

The compiler rasterizes static opaque triangles offline. Each pixel gets a depth bound for each of four setups. These use the unrounded projection at pixel centers, the integer sample grid, and quarter-pixel coordinates with both nearest and truncated rounding. Scan conversion includes the left and top boundaries and excludes the opposite edges. The most distant bound wins across setups, so a hole in any setup prevents that sample from hiding geometry.

For each candidate, the compiler checks every triangle in the clipped fan. It expands the edges by a pixel and accounts for depth slope on both the occluder and candidate. This allows adjacent faces to cover a target together while excluding irrelevant empty corners of a bounding rectangle. The compiler emits a skip bit only when all triangles pass. No per-frame raster simulation is required on the guest.

The old route rejection uses bit 15. Bit 14 marks the extra 640x480 rejection. The route includes 56 bytes per view for up to 448 motes. This adds 79,520 bytes on disk and in system memory. No depth field or additional texture is uploaded to the graphics card.

Particle order matters. The original glow code searches the preceding twelve halos for possible merges. Preserve that behavior until there are twelve independent motes at the end of the queue. Subsequent motes have distinct integer depths over that window and cannot overlap within the merge threshold. They can bypass the merge search and skip invisible particles before calculating their positions and billboard corners.

## Host validation

The default route test samples a 160x120 grid. Set CL=/DFULL_DEPTH before running tools/test_route.cmd to check every 640x480 pixel center as well. These grids have different sample positions. The test compares procedural and indexed geometry, checks retained triangles byte for byte in order, rejects omitted triangles visible against the retained depth field and compares the final opaque depth fields.

The host counts prepared triangles before the sky, detail, title and other render passes. The guest counts submitted triangles. Keep the two quantities separate.

The standard test also reruns four edge cases with integer edge equations on a quarter-pixel vertex grid. Set CL=/DQUARTER_DEPTH to exercise the full route with this grid. These sample conventions model the development target. A different card or driver still requires the on-device comparison.

## Edge regression

The first aggressive prototype removed 144,200 of 1,408,216 prepared triangles per route. In Win98 it changed nine pixels in the 630-frame flight and one in the 72-frame flight. The whole-pixel fallback removed 65,549 triangles. The revised compiler removes 153,236, including 145,234 static and 8,002 effects triangles. All counts cover the 630 long, 72 short and eight capture views of a single range. At long-flight frame 8 the count falls from 2,993 to 2,199.

The guest logged the first changed coordinate per view and a total mismatch count. An independent host depth comparison with rounded quarter-pixel vertices reproduced the following locations. The new masks retained the reference depth at all of them.

| Route index | Zero-based flight frame | Depth mismatches in first prototype | Coordinates |
| --- | --- | ---: | --- |
| 18 | Long 18 | 4 | (157,277) and (226,286 through 288) |
| 422 | Long 422 | 4 | (324 through 327,18) |
| 554 | Long 554 | 1 | (383,246) |
| 696 | Short 66 | 1 | (506,199) |

The compiler has no frame-specific exceptions. Only the regression test selects these indices.

## Win98 results

Run SOLN18H on optimized 86Box 52414745 used Win98, 640x480x16, a 4 MB Rage Pro and ATI3DCIF 4.10.2628. All 1,038 RGB565 frame pairs matched exactly. This includes the 638-view extended Accelerated comparison and five 80-view classic comparisons covering the individual masks, their combination and 400% particles on Accelerated and Showcase. Eight saved views matched the earlier indexed build. The hardware and driver on a physical system still need separate checks.

| Mask | Submitted triangles per frame | Median guest FPS |
| --- | ---: | ---: |
| Base | 2068.82 | 73.20 |
| Geometry | 1862.06 | 80.05 |
| Particles | 2057.38 | 74.75 |
| Both | 1850.61 | 81.79 |

These are three 72-frame extended Accelerated trials with blitting. FPS uses the frame spans in RUN.LOG. The conservative compiler in SOLN18G reached 76.92 under the same settings. Classic flipping at 100% particles measured 58.57 to 60.78 FPS and at 400% measured 53.33 to 58.69, each a single trial. The wall-time report also includes between-frame logging.

Full-resolution host tests with 400% particles eliminated 179,642 prepared triangles from 1,644,342 with no depth mismatches. The compiled route uses the same storage as the conservative version.

## Remaining work candidates

The combined blit run averaged around 5.28 ms preparing geometry, 4.99 ms submitting opaque surfaces and 1.39 ms in water and effects. A separate material diagnostic measured about 653 triangles per frame for material 1 and 362 for additive effects. Per-stage timings include instrumentation overhead and driver waits.

A host estimate on the 72-frame extended Accelerated route grouped prepared triangles by source. In the rounded quarter-pixel depth model, 12,403 of 64,209 static triangles, 4,793 of 23,132 orrery triangles and 3,114 of 7,163 reflection triangles covered no samples or remained behind opaque geometry. These are candidates for investigation only. The next experiments should preserve individual triangle order and repeat the pixel checks, especially for reflections and additive passes.
