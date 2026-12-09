# Performance

Target (SPEC §11.3): 60 s stereo 48 kHz clip through the full default chain with Denoise enabled,
in under 1 s, release build.

Run with `build/release/cli/clipclean-cli bench` (best of 3 renders, Denoise and Normalize
enabled in its default peak mode).

| Date | Commit | Machine | Time | Notes |
|---|---|---|---|---|
| 2026-12-09 | M1 (uncommitted) | Ryzen 9 7900X, Linux, GCC 15 | 251 ms | Single-threaded, no render cache |
| 2026-12-09 | M1b (uncommitted) | Ryzen 9 7900X, Linux, GCC 15 | 293 ms | Denoise report added (floor percentiles, totals) |
