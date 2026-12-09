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

## 2026-12-09: Op results carry warnings; caching lives outside ops

`Op::process` returns `OpResult { buffer, warnings }`. SPEC §4.3 returned a bare buffer, but
§5.4, §5.5 and §10 all need warnings to come back with it.
Denoise's STFT and profile cache lives in a `RenderCache` passed through `OpContext`, so ops stay
`const` and stateless as hard rule 3 requires.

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
