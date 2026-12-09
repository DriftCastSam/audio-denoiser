# Changelog

Format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/). Versions follow
[Semantic Versioning](https://semver.org/).

## [Unreleased]

### Added

- M0: CMake project with `debug`, `release` and `asan` presets, pinned dependencies (JUCE 9.0.7,
  pocketfft, libebur128, nlohmann/json, Catch2).
- M0: empty core library, `clipclean-cli --version`, ClipClean app opening an empty window.
- M0: CI on Ubuntu 22.04 and Windows Server 2022, ASan/UBSan job, formatting check.
