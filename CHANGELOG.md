# Changelog

Format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/). Versions follow
[Semantic Versioning](https://semver.org/).

## [Unreleased]

### Added

- M0: CMake project with `debug`, `release` and `asan` presets, pinned dependencies (JUCE 9.0.7,
  pocketfft, libebur128, nlohmann/json, Catch2).
- M0: empty core library, `clipclean-cli --version`, ClipClean app opening an empty window.
- M0: CI on Ubuntu 22.04 and Windows Server 2022, ASan/UBSan job, formatting check.
- M1: core DSP: gain, DC remove, parametric EQ (6 band kinds, Butterworth cuts up to 48 dB/oct),
  spectral denoise from marked noise regions, normalize (peak, RMS, LUFS with true peak ceiling),
  trim (silence, selection, manual), fades (linear, equal power, exponential), analysis.
- M1: chain presets as JSON, with clamping on load and unknown ops preserved.
- M1: `clipclean-cli analyze`, `render`, `batch`, `noise-profile` and `bench`; WAV 16 (TPDF
  dither), 24 and 32-bit float output.
- Denoise `knee_db` setting (default 1 dB).
- M1b: Denoise layers with their own noise and keep regions, a per-layer report, Spot fix for
  one-off sounds, and rendering of what an op removed (`render --removed`).
