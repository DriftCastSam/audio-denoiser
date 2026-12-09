# Decisions

Newest at the bottom. Each entry: date, decision, reason, alternatives considered.

## 2026-12-09: License is AGPL-3.0-only

The project is open source on GitHub and uses JUCE under its AGPLv3 option.
Alternatives: JUCE commercial or starter license with a closed or permissively licensed project.
Not needed since the project is open source.

## 2026-12-09: JUCE 9.0.7 instead of JUCE 8

SPEC originally said JUCE 8. The 8.x line now only gets `-security` point releases (latest
`8.0.18-security`), and 9.x is the maintained line. 9.x has the same AGPLv3/commercial licensing
and the same CMake API. JUCE 9 also ignores `JUCE_DISPLAY_SPLASH_SCREEN`, so that flag was dropped.
Alternative: pin `8.0.18-security`. Reverting is a one-line change in `cmake/Dependencies.cmake`.
Awaiting owner confirmation (SPEC.md §13).

## 2026-12-09: Repository root is the project root

SPEC §3 showed a `clipclean/` subfolder. The repo itself is the project, so there is no extra
nesting level.

## 2026-12-09: Dependencies are pinned by archive URL and SHA256

`FetchContent` downloads release tarballs (or a commit tarball for pocketfft, which has no tags)
and checks the hash. Faster than git clones, especially JUCE, and a moved tag can't change the
build silently.
Versions: JUCE 9.0.7, nlohmann/json 3.12.0, libebur128 1.2.6, Catch2 3.16.1, pocketfft `cpp`
branch at `2b80f5e`.
Note: pocketfft's header is `pocketfft_hdronly.h`, not `.hpp` as SPEC §2 wrote.

## 2026-12-09: libebur128 compiled directly, not through its CMake

Its CMake build adds install rules and a `sys/queue.h` probe. We compile `ebur128.c` as a
static library and always use the bundled `queue.h` (Windows has no `sys/queue.h`).

## 2026-12-09: CLI reads files through juce_audio_formats

`dr_libs` can't read OGG or AIFF, so a `dr_libs` CLI couldn't read everything the app reads.
The JUCE module sources are compiled in a separate static library (`clipclean_juce_formats`) with
its include paths marked SYSTEM, so the CLI keeps `-Werror` without JUCE's own warnings
breaking it.

## 2026-12-09: Sidecars live in the app data folder, keyed by content hash

Source assets are often under version control, and a JSON file next to every WAV would end up in
changelists. Hashing the audio content means sidecars survive renames and moves.
Cost: sidecars don't travel with the files to another machine.
Alternative: next to the source file, with app data as fallback (the original spec).

## 2026-12-09: Denoise learns its profile from its own input

The main workflow is "select noise, remove it everywhere". If the profile came from the original
clip, a gain or EQ placed before Denoise would make the profile wrong for the signal actually
being gated. Learning from Denoise's input keeps it correct. Regions stay in original-clip frames,
which is only valid while no length-changing op (Trim) runs before Denoise; in that case Denoise
passes through and warns.
Alternatives: learn from the original (wrong after gain/EQ), or remap regions through every
length-changing op (more code for an unusual chain order).

## 2026-12-09: Op results carry warnings

`Op::process` returns `OpResult { buffer, warnings, cancelled }`. SPEC §4.3 returned a bare
buffer, but §5.4, §5.5 and §10 all need warnings to come back with it.

## 2026-12-09: Normalize defaults to peak mode and gains an RMS mode

Typical clips are footsteps and impacts, often shorter than the 400 ms that integrated LUFS
needs. Peak (−1 dBFS) is the default; `rms` and `lufs` are available. To be revisited once the
tool is in real use.

## 2026-12-09: Batch denoise uses a shared profile stored in the preset (M5)

Batch denoise with only per-file sidecars would do nothing on unmarked files. A profile learned
from noise regions in 5 to 10 clips of a batch is saved into the preset and used for every file
without its own regions.
Alternatives: automatic noise detection from the quietest frames (possible later), or
sidecar-only (the original spec).

## 2026-12-09: Plugin shape left open

The owner wants the desktop app first and plugins for common audio editors later. A realtime
insert and an offline/ARA processor need different core APIs. v1 keeps only the whole-buffer API
and doesn't build anything speculative for either. See SPEC.md §13.

## 2026-12-09: CI uses Visual Studio's bundled Ninja on Windows

`ilammy/msvc-dev-cmd` sets up the MSVC environment, which also puts the Ninja that ships with
Visual Studio on `PATH`. This avoids installing Ninja separately.
Formatting is checked with clang-format 21.1.8 from PyPI through `pipx`, so CI and local
formatting agree regardless of the runner's system clang-format.

## 2026-12-09: No render cache in v1

SPEC §5.4 asked for the STFT and noise profile to be cached so that tweaking sensitivity or
reduction only redoes the mask and inverse STFT. Measured without any cache, the full default
chain with Denoise and Normalize renders 60 s of stereo 48 kHz in 251 ms (release, Ryzen 9
7900X). A cached STFT of a 10-minute stereo clip would take close to 1 GB, and the profile alone
costs a few FFTs. Denoise instead streams frames through a ring buffer sized by the time
smoothing kernel, so its memory doesn't grow with clip length.
Revisit if M3's ~200 ms preview target is missed on long clips.

## 2026-12-09: LUFS normalize on clips shorter than 400 ms

Integrated loudness needs at least one 400 ms block. For shorter clips, Normalize measures the
K-weighted loudness of the whole clip without gating (libebur128's loudness over a window the
length of the clip) and warns. Same weighting as integrated loudness, just no gate, so short and
long clips land on comparable levels.
Alternatives: momentary max (undefined below 400 ms), plain RMS (no K-weighting).

## 2026-12-09: Exponential fade curve

`(10^(3t) - 1) / 999`: linear in dB over 60 dB, offset so that it starts at exactly zero and
ends at exactly one. The spec didn't define it.

## 2026-12-09: Smoothing kernels and widths

Denoise uses box kernels for both frequency and time smoothing (the spec allowed box or
triangular). A width of W Hz or ms becomes a radius of round(W / bin or frame size / 2), so the
defaults are 7 bins (164 Hz at 48 kHz, fft 2048) by 5 frames (53 ms). Near the edges the box
averages only the bins or frames that exist.

## 2026-12-09: Trim silence detection

A 5 ms RMS window slides one sample at a time. The kept range runs from the first window
position whose loudest channel reaches the threshold to the end of the last such window, plus
`pad_ms` on each side. The start can therefore land up to one window (5 ms) before the first
audible sample, within the tolerance in SPEC §11.1.

## 2026-12-09: Denoise soft knee is a user setting, default 1 dB

Problem: with the spec's defaults (sensitivity 1.5, 3 dB knee, 120 Hz / 40 ms smoothing,
12 dB reduction) the noise-only parts of the §11.1 synthetic test come down 8.7 dB, short of the
required 10 dB. The sigmoid knee gives bins well below the threshold a non-zero mask (a bin at
the noise RMS level gets m of about 0.12), and noise bins carry most of the noise energy.

Measured on the §11.1 signal (noise reduction / tone change at 440 Hz):

| knee | sensitivity 1.0 | sensitivity 1.5 | sensitivity 2.0 |
|---|---|---|---|
| 3 dB (spec) | 6.9 / −0.19 | 8.7 / −0.35 | 10.1 / −0.61 |
| 1.5 dB | 7.6 / −0.08 | 9.9 / −0.20 | 11.3 / −0.47 |
| 1 dB | 7.9 / −0.06 | 10.3 / −0.16 | 11.6 / −0.42 |
| 0 (hard gate) | 8.1 / −0.06 | 10.8 / −0.12 | 11.8 / −0.38 |

Raising the default sensitivity doesn't fix it: with the 3 dB knee, sensitivity 2.0 reaches
10.1 dB but takes 0.61 dB off the tones (limit 0.5).

Decision: `knee_db` is a Denoise parameter (0 to 6 dB, 0 is a hard gate), default 1 dB. 1 dB
passes both requirements at the default sensitivity and stays soft enough to avoid most of the
on/off flicker that causes musical noise. A hard gate passes with more margin but is more prone
to musical noise, which the synthetic test can't hear. The default is provisional until it has
been compared by ear on real recordings; `examples/presets/` has a pair of presets for that.

## 2026-12-09: CLI details

- `batch` has no noise regions in v1 (sidecars arrive with the app in M5), so Denoise passes
  through with a warning per file. Exit code is 3 if any file failed, 0 otherwise; files with
  warnings still count as processed.
- Outputs are written to a temporary file and moved into place, so a failed write never leaves a
  truncated file. Output paths that match an input file are refused.
- `wav16` is dithered (TPDF, fixed seed, so output is reproducible) in the core and handed to
  JUCE as integers. `wav24` and `wavf32` are written from float without dither.
- Chain files and the CSV dump go through `juce::File`, and on Windows the arguments are read with
  `CommandLineToArgvW`, so non-ASCII paths work. The Windows argument path builds in CI but has
  not been run on Windows yet.
- `bench` is a CLI subcommand that synthesizes its own 60 s signal.

## 2026-12-09: Declick op, and what it leaves for later

The first real recording (a voice clip, room tone around -60 dBFS) had three kinds of bumps that
survived Denoise and became more audible once the hiss was gone:

- A 3 ms click at 1.18 s, 15 dB above the room tone and much brighter than it (first-difference
  energy 10 dB higher relative to the signal than the room tone's). A textbook click.
- Softer events of 10 to 20 ms at 0.32, 0.42, 0.80 and 1.64 s, 4 to 6 dB above the room tone.
- A burst over the first ~150 ms, likely the recorder starting (not confirmed).

Denoise keeps all of them by design: they rise above its threshold for a few milliseconds, and a
stationary-noise profile has no way to tell them from wanted sound.

Decision: add a `declick` op (SPEC §5.9, milestone M1b) for the first kind. Detection uses linear
prediction error against a robust (median-based) scale; repair is least-squares AR interpolation,
the standard approach for clicks up to a few milliseconds. Defaults are conservative because game
SFX are full of legitimate transients: the op is disabled in the default chain, events longer
than 5 ms are skipped, and only clicks with a quiet background on both sides are touched, which
keeps footstep and impact attacks out of reach.
Alternatives: median filtering (smears transients, audible on bright material), spectral
interpolation (better for longer gaps, much more code).

Not decided: the softer 10 to 20 ms bumps. Options are a gate/expander after Denoise or a manual
"attenuate region" op (SPEC §13). The start-of-recording burst is a Trim or fade job.

## 2026-12-09: Layered denoise, keep regions, Spot fix and removed audio

The owner wants to work in passes: mark noise, remove it, listen, mark what's left, add another
pass, and be able to hear exactly what each pass took out, so something wanted can be put back.

- Regions moved from the clip into the ops. Each Denoise op is a layer with its own noise and keep
  regions, learning from its own input, so layer 2 learns from what layer 1 left. The UI edits a
  layer's regions on that layer's input. Presets drop regions; sidecars keep them.
- Keep regions pass the layer's input through, with 5 ms ramps, for sounds the gate would take
  that the user wants.
- `Chain::render` can return what one op removed (input minus output). That's the "listen to what
  was removed" feature, and the quickest way to catch a layer eating wanted sound.
- Denoise returns a report (floor before and after, per-octave change, share of bins gated, the
  learned profile). Per-band numbers are collected while gating; measuring them with separate STFT
  passes cost about 120 ms per minute of stereo.
- One-off sounds aren't a pattern, and marking one as noise makes a layer cut anything that loud in
  those frequencies across the clip. Spot fix (manual, turns a marked region down to the level
  around it, never boosts) handles those. Short noise selections get a warning that points to it.
- Declick stays specced but unscheduled.

## 2026-12-09: Noise profile spread floored at 5.57 dB

Found by the layer test: a steady 3 kHz whine marked as noise for a second layer was only taken
down about 8 dB with 12 dB of reduction. A pure tone's level barely varies, so its measured spread
is near zero and `mean + sensitivity * std` puts the threshold right on it; the gate ends up about
half open. The spread is now floored at 5.57 dB, the spread of the dB magnitude of Gaussian noise
((pi / sqrt(6)) * (10 / ln 10)). Random noise measures about that anyway, so nothing changes for
it; steady tones and hum get removed like any other noise (11.5 dB on the same test).
