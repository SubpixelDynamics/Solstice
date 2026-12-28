# Sun Vault clipping and transformation tests

Development branch perf/fast-clip. Reference e28f9c5. Run CLIP.BAT on a
Win98 installation with ATI3DCIF support. Keep the LOGS directory.
Run `python tools/report_paths.py LOGS` on the host for a CSV summary.

## Results

SOLN18L ran in the pinned optimized 86Box build on a private desktop.
The guest used a 4 MB Rage Pro, 640x480x16, Accelerated, extended range,
100% particles, blit and 72 frames. Each mode had three timed trials.
FPS and mean per-frame preparation time are medians across trials.
Results describe the guest clock. Physical hardware remains untested.

| Path | Guest FPS | Preparation ms | Change from live |
| --- | ---: | ---: | ---: |
| base | 81.62 | 5.316 | -1.34% |
| live, previous combined renderer | 82.74 | 5.177 | reference |
| interior | 82.27 | 5.207 | -0.56% |
| edges | 82.90 | 5.171 | +0.20% |
| mirror | 84.18 | 4.960 | +1.75% |
| compact | 82.94 | 5.152 | +0.25% |
| turbo | 84.59 | 4.927 | +2.24% |

Turbo trials were 84.5894, 84.3278 and 84.5976 FPS. The single 630-frame
turbo run reached 84.76 FPS. In the separate Showcase stress test at
400% particles, classic range and flip, live and turbo measured 58.46 and
58.38 FPS in one trial each. Preparation fell from 6.093 to 5.836 ms.
There was no measured stress-test throughput gain.

Keep the default base pending physical measurements. The most useful
physical comparison is live versus mirror versus turbo. Mirror alone
delivers most of the observed savings. Interior alone cost time.

## Implementation

All five new paths build on live and transform the vertices at runtime.
The hints apply to the fixed Sun Vault route. No texture changes or packed
vertex playback are involved.

- Interior tags fully visible static quads with a bit in the surface index.
  Boundary faces go directly to the clipper. The compiler limits the surface
  table to 4,096 entries and rejects overflow. The route uses 2,609.
- Edges includes interior. The compiler records the actual cutting planes
  in the full ordered clip walk. Each range has 49,503 boundary faces,
  including 5,421 that use multiple planes. Intersections and UVs are
  calculated live.
- Mirror skips 76,572 reflected face calls per 710 views after recording
  any ring data needed by the main view. These faces formerly emitted no
  triangles. The new mask avoids their CPU work. It adds to the existing
  occlusion masks.
- Compact filters 1,807,182 route commands down to 754,522 across both
  ranges using spare capacity in the existing array. Setup took 37.6 ms
  for short turbo and is excluded from FPS. The original list remains
  available for verification. The final route asset grew by 96,128 bytes.
- Turbo combines edges, mirror and compact. All five submitted the same
  triangles as live, averaging 1,835.26 per frame in the short tests.

## Validation

The VC6 build passed 147 option settings and 55 rejection cases. Rebuilding
the route produced identical files. The host compared the previous live
source and route with the new live reference at all 710 views in Accelerated
and Showcase with both ranges. The 2,840 material stream comparisons matched
byte for byte. The checked-in route test compares all five modes to live at
the same views and exercises the existing depth and seam tests.

The VM ran the seven CLIP.BAT workloads plus two stress flights and one long
flight. Each non-base flight compared its 16-bit backbuffer with base before
timing. Eight checks of 80 views plus one of 638 views yielded zero differences
across 392,601,600 pixel pairs. Eight saved images each from base, live and
turbo matched the previous run's live captures. The ZIP executable and scene
files matched the files collected from Win98. The guest exited normally.

Executable SHA256
`0cd4f3a49c4ae47aedf610d166f519f8e9b68f01f7f723205e13a4e9bdc4308f`

Emulator SHA256
`d05970be43519f31d37374831fe341b2e695a4667f3e351c1356f073b890150b`
