# Submission and repeatability experiments

Local branch based on 32c48da. No new visibility data, frame replay or video surfaces.
The executable retains the 1.9 version string. Tested SHA-256
`fdc53f0360f431b7e20e58cdd3475008e409316e0c84cf88c33c82fbba0e2bb4`.

## Physical observations from the 46-log archive

TEST19 flight 1 uses Accelerated, extended range, 640x480, blit, --path turbo,
72 frames and three trials. A trial traverses the entire camera spline regardless
of sample count. The eight Turbo trials in four runs took 4.81 to 4.85 seconds each.
Accelerated Base in the same configuration produced 14.66 and 14.70 FPS.
Turbo produced 14.84 to 14.96. The 00:52:20 run averaged 5.84 ms preparation,
36.87 ms opaque, 13.01 ms water/effects, 5.21 ms sky, 3.16 ms layers, 2.20 ms
RenderEnd and 0.05 ms final readback synchronization. Calls can block internally.

Two Turbo runs (00:04:58 and 00:52:20) differed by 29 pixels across eight matching
PPM pairs. Two Base runs (00:21:09 and 00:23:32) differed by 10. The Indexed
comparison reported 325 changed pixels across 80 views and stopped before timing.
The long Sprint check was aborted after 24 views. The archive has no x87 run.
Separate captures cannot identify the cause of an in-process mismatch.

Run RECHECK.BAT for strict same-path checks and separate unchecked timings.
Run SUBMIT.BAT for checked variants and Lean diagnostics. Both retain errors and
continue. Use a fresh folder, save LOGS and both batch TXT files. Run
`python tools/report_submit.py LOGS` or supply a ZIP to generate CSV.
Only matched rows certify a comparison. Self checks measure repeatability.
The direct pointer path now contributes to MATERIAL.CSV. FENCES.CSV deliberately
breaks the command stream with RenderEnd, a blocking read and RenderBegin.

## Optimized 86Box 52414745, Win98, 4 MB

SOLN19D varied Lean batch sizes from 48 to 1536 vertices. Calls fell from
122.86 to 16.22 per frame. Median FPS stayed between 87.08 and 87.21.
Pass readbacks averaged 0.009 ms, final sync about 0.017 ms. These figures
cannot isolate GPU execution from driver waits inside submission.
SOLN19E rejected flat ring shading (4,451 changed pixels). Flat additive
sprites showed no benefit. Neither experimental mode is in the kit.

SOLN19F ran 19 commands, including the 15 benchmark commands from both batches.
The Lean material profile measured 6.47 ms in draw calls and 0.41 ms in state
calls per frame. Material 1 accounted for 2.25 ms and effects 6 for 1.28 ms.
The short three-trial median was 86.86 FPS for Lean, 86.98 for Trim (avoid
temporary state), 88.17 for Weld (ring endpoint lighting and direct front
emission), 87.70 for Swift (both). Full 630-frame single trials measured
87.15 and 88.18 FPS for Lean and Swift. Showcase classic with 400% particles
measured 59.88 and 59.40 FPS respectively. Small differences require repeats.

All 958 comparisons against Lean and 160 self comparisons matched. Both sets
of eight captures matched the previous Lean build. Accelerated used 420,864
texture bytes, 1,905,792 free. Showcase used 508,928 with 1,817,472 free.
The full flight still needs about 1.34 ms per frame to reach 100 FPS.
