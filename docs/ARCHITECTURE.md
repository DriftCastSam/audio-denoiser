# Architecture

This is the map. [SPEC.md](../SPEC.md) has the details and is authoritative.

## Targets and dependencies

```
                 ┌──────────────────────┐
                 │  clipclean_core      │  C++20, no JUCE
                 │  ops, chain, dsp,    │  pocketfft, libebur128,
                 │  analysis, JSON      │  nlohmann/json
                 └──────────┬───────────┘
            ┌───────────────┼────────────────┬──────────────────┐
            │               │                │                  │
   ┌────────┴──────┐ ┌──────┴───────┐ ┌──────┴───────┐ ┌────────┴────────┐
   │ clipclean-cli │ │  ClipClean   │ │ core tests   │ │ plugin (M8,     │
   │ + JUCE audio  │ │  JUCE GUI    │ │ Catch2       │ │ shape undecided)│
   │   formats     │ │  app         │ │              │ │                 │
   └───────────────┘ └──────────────┘ └──────────────┘ └─────────────────┘
```

Arrows only point into the core. The core knows nothing about files, threads, JUCE or the UI.
File decoding and encoding happen in the CLI and the app, both through JUCE's
`AudioFormatManager`, so they read the same formats.

## Processing model

The core is whole-buffer and offline. A render takes the entire original clip and returns the
entire processed clip:

```
original AudioBuffer ──► Op 1 ──► Op 2 ──► ... ──► Op N ──► processed AudioBuffer
                          ▲        ▲                ▲
                          └────────┴── OpContext ───┘
                               noise regions (original frames)
                               cancel flag
                               RenderCache*
```

- Each op is a pure function of (input buffer, its params, `OpContext`). Running the same chain on
  the same input twice gives bit-identical output.
- Ops return `OpResult { buffer, warnings }`. Problems the user should see (no noise regions,
  ceiling limited the normalize gain) are warnings, not exceptions.
- Expensive intermediates that only depend on part of the input (Denoise's STFT and noise profile)
  live in a `RenderCache` owned by whoever calls `Chain::render`. Dropping the cache changes speed,
  never output. This is what makes dragging the Denoise reduction or sensitivity sliders cheap:
  only the mask and the inverse STFT are recomputed.
- Noise regions are stored in original-clip frames. Denoise learns its profile from its own input
  buffer, which is only valid while nothing before it changes the clip's length or timing. Trim is
  the only op that does, so Denoise refuses to run after a Trim and warns instead.

## Threads in the app

| Thread | Does | Must not |
|---|---|---|
| Message | UI, edits, undo snapshots | Render or decode |
| Render | `Chain::render`, spectrogram, analysis, waveform pyramid | Touch Components |
| Audio | Reads the current playback buffer | Allocate, lock, do file I/O, free buffers |
| Batch pool | One file per job | Share a `RenderCache` between jobs |

The render result is published to the audio thread by an atomic `shared_ptr` swap. The buffer
it replaces is handed back to the message thread to be freed, so the audio thread never runs a
destructor that frees memory.

Parameter changes are debounced (120 ms). A newer edit cancels the render in progress through
the cancel flag, which ops check at least once per STFT block or every ~64k samples.

## Persistence

- **Preset:** chain only, JSON (`"format": "clipclean-chain"`). From M5 a preset can also carry a
  shared noise profile learned from several clips, for batch denoising.
- **Sidecar:** chain + noise regions for one source clip, stored in the app data folder and keyed
  by a hash of the clip's audio content. Nothing is written next to source files.
- Unknown fields are ignored on load. Unknown op types are kept as opaque JSON and written back on
  save.

## Plugin later

The plugin is planned for after the desktop app. Whether it becomes a realtime insert or an
offline/ARA-style processor is still open (SPEC.md §13), and the two lead to different core APIs:

- Offline/ARA could reuse the whole-buffer `Chain` as it is.
- A realtime insert would need a block-based streaming interface next to it, with latency
  reporting. DC Remove (zero-phase), Normalize, Trim and Fade can't stream, so only a subset of
  ops would be available.

Until that's decided, the core keeps only the whole-buffer API and stays free of JUCE.
