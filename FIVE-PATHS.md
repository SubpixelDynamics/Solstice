# Sun Vault renderer experiments

Local development branch perf/five-paths, reference 253ffbb. No public release.
Run PATHS.BAT from the unpacked kit in Win98. Save the LOGS directory.
On the host, run `python tools/report_paths.py LOGS` for a CSV summary.
The batch runs each mode once. For the measurements below the VM ran
each short Accelerated mode with --repeats 3, then two stress flights and
one long replay. The VM harness continued on error to collect diagnostics.
The hardware batch stops on the first error.

## Measured results

SOLN18K, optimized 86Box 7.0, 4 MB Rage Pro AGP, Windows 98.
These timings come from the guest clock. Physical hardware remains untested.
Sun Vault Accelerated, extended, 640x480x16, blit, 72 frames, 100% particles.
Median FPS of three trials and median of per-trial mean preparation times.

| --path | Guest FPS | Prepare ms | Triangles/frame | Extra triangles removed across 80 checks |
| --- | ---: | ---: | ---: | ---: |
| base | 81.734 | 5.299 | 1850.61 | reference |
| triangles | 82.052 | 5.300 | 1835.60 | 1202 |
| reflections | 81.675 | 5.301 | 1850.28 | 28 |
| rings | 81.742 | 5.268 | 1850.61 | 0 |
| sprites | 82.235 | 5.184 | 1850.61 | 0 |
| live | 83.019 | 5.161 | 1835.26 | 1230 |
| packed playback | 130.817 | 0.760 | 1835.26 | 1230 |

Live combines all four real-time changes. Its 1.57% gain is small.
Sprites reduced preparation time most. Reflection masks saved very little,
and the ring and reflection FPS deltas are too small to call a win.
Base remains the default for comparability. The new route adds 227,200
bytes of system data. Texture and framebuffer requirements are unchanged.

Packed playback uses the live path to precompute the flight before timing.
It stores full-precision vertices and reuses two vertices of adjacent fan
triangles where byte-identical. It verifies every decoded material buffer
before the timed trials. Short playback took 1.186 s to set up and used
11,334,304 stream bytes. The 630-frame flight plus eight capture views
took 8.790 s to set up and used 90,197,364 bytes (86.0 MiB) from 134,114,160
raw bytes. Playback reached 130.91 guest FPS in one long trial. Figures
exclude allocator overhead, workspace and the rest of the application.
This mode is useful for isolating draw costs. It cannot follow a free camera.
For a single flight its setup cost exceeds the time saved.

Showcase, classic, flip, 400% particles, 72 frames, one trial each, reached
59.98 FPS live and 60.67 FPS packed. Presentation differs from the blit tests.

## Correctness

- The host compared all material vertex streams in base with the previous
  source and route under VC6, across 710 camera indices, two renderers and
  two ranges. All 2,840 matched byte for byte. Two full-resolution depth
  tests (floating point and quarter-pixel setup) passed the same matrix.
- Per 710 views, 10,659 additional triangles were removed from partially
  visible fans and 216 from reflections. The total removed rises from
  153,236 to 164,111 of 1,408,216 triangles (11.65%).
- The guest compared each selected path against base at matching settings
  using the entire 16-bit backbuffer before timing. Six short Accelerated
  tests plus two stress tests checked 80 views each. Long packed playback
  checked 638. All 392,601,600 pixel pairs matched. The long playback test
  also verified decoded vertices against live. Only packed received the
  long guest flight. The individual switches received short flights.
- Eight nonblank captures each from base, live and packed also matched
  the prior SOLN18H Accelerated reference captures. That earlier run used
  classic range and flip. The same-settings pixel checks above are primary.
- The first pilot SOLN18J used an earlier build and exceeded its launcher
  timeout. All figures here use the corrected executable in SOLN18K, which
  exited normally and restored the offline VM setup.

Tested executable SHA256
`003a04da0d3f725534679aad67ce4fbe27b3a4a1de8f2bd2aef7127014f81188`

Emulator SHA256
`d05970be43519f31d37374831fe341b2e695a4667f3e351c1356f073b890150b`
