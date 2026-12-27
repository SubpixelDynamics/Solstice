# Sun Vault frame timing on the 4 MB development VM

Win98 ran ATI3DCIF 4.10.2628 on the optimized 86Box build 52414745. All tests used Accelerated, 640x480x16, classic range, 72 timed frames. These numbers describe guest elapsed time, including driver waits. They cannot predict physical Rage Pro throughput or the number of distinct frames shown on a monitor.

## Repeated runs

The table uses the median of three trial frame rates from RUN.LOG. Each stage is the median of the three trial means in milliseconds per frame. P95 uses all 216 frame spans. Disk logging between frames is excluded. The standard Python suite report uses wall time and will differ slightly.

| Build | Presentation | Guest FPS | P95 ms | Prepare | Bind | Opaque | Water and effects |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Public 1.8 | Flip | 56.98 | 24.62 | 6.54 | 3.17 | 5.82 | 1.43 |
| Improved static visibility | Blit | 71.36 | 18.98 | 6.33 | 0.018 | 5.68 | 1.43 |
| Plus dynamic quad changes | Blit | 72.90 | 18.58 | 6.03 | 0.019 | 5.69 | 1.43 |
| Plus dynamic quad changes | Flip | 58.63 | 18.95 | 6.03 | 3.35 | 5.68 | 1.43 |

The second and third rows isolate clipping and dynamic quad emission changes. The final two isolate presentation. All three development runs matched the public build in eight nonblank backbuffer captures each. These samples cannot detect tearing or prove equivalence at other viewpoints.

## Where the wait occurs

In an instrumented flight before the dynamic quad changes, 54 of 72 front buffer status queries reported DDERR_WASSTILLDRAWING. The following backbuffer lock averaged 4.234 ms in those frames and 0.0068 ms in the other 18. Unlock and CIF target state setup each averaged about 0.006 ms. Blitting produced 72 ready queries. A separate experimental run that skipped presentation entirely measured 71.29 guest FPS against 71.25 with blitting. The no-presentation control is excluded from the kit.

Keep the lock. The target address can change after a flip. Keep flipping as the default until a physical test measures copy bandwidth and visual behavior. A full 640x480x16 copy reads and writes about 1.17 MiB per frame.

## Other costs

With the final blit path, sky averaged 0.311 ms and additional layers 0.099 ms. Z clear, state setup, title, end, completion and present each averaged under 0.06 ms. A short asynchronous clear call may defer work to a later stage.

Earlier single-flight diagnostics on the same route found the following.

- Material 1 averaged 755 triangles and 2.59 ms of draw calls per frame. Additive effects averaged 373 triangles and 1.30 ms. Texture 9 alone projected about 0.74 screens of triangles per frame. Projected area includes overlap and hidden pixels.
- Submission batches of 192, 768 and 1536 vertices yielded roughly 42, 19 and 16 draws per frame. Opaque elapsed time stayed between 5.68 and 5.70 ms. Keep 768.
- Forcing completion between passes added about 0.008 ms in lock time per boundary. The instrumented material pass attributed about 0.41 ms per frame to CIF state calls. Profiling adds overhead.
- Replaying prepared geometry cut preparation from 6.34 to 0.52 ms but raised flip-mode binding to 8.31 ms. Speeding up CPU work alone can move time into the display wait.

With blitting, triangle count and whole-frame time had Pearson correlation 0.996. Frames 0 through 2 and 50 were the slowest in the first trial. Focus future geometry experiments on those views. Physical 1.5 logs showed much heavier opaque and multipass work than this VM. Repeat measurements on current hardware before changing defaults.

## Reproduce the presentation comparison

Run BIND.BAT in a fresh development kit. Watch for tearing and verify that each flight moves normally. Keep the entire LOGS folder. On the host run the following command.

    python tools/report17.py LOGS bind.csv --suite bind

The first pair measures ordinary frame delivery. The second pair writes BIND.CSV and reports status counts and component times. The extra status query perturbs timing. Use TEST18.BAT separately for the renderer comparison.
