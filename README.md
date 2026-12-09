# ClipClean

Offline desktop tool for cleaning up short audio clips (SFX, foley, voice takes) before they go
into a game engine. Load a clip, mark a stretch that contains only noise, and the noise is removed
everywhere in the clip. EQ, gain, normalize, trim and fades round out the chain. Chains save as
presets and can be applied to a whole folder.

Linux (x86_64) and Windows 10/11 (x64). Nothing is sent anywhere, and source files are never
modified.

**Status:** early development, milestone M0 (scaffolding). Nothing usable yet. See
[SPEC.md](SPEC.md) for what is planned and [CHANGELOG.md](CHANGELOG.md) for what exists.

## Building

Requires CMake 3.22+, Ninja and a C++20 compiler (GCC 11+, Clang 14+, or Visual Studio 2022).
Dependencies (JUCE, pocketfft, libebur128, nlohmann/json, Catch2) are downloaded by CMake at
configure time.

### Linux

```bash
sudo apt install build-essential cmake ninja-build libasound2-dev libjack-jackd2-dev \
  libfreetype-dev libfontconfig1-dev libx11-dev libxcomposite-dev libxcursor-dev libxext-dev \
  libxinerama-dev libxrandr-dev libxrender-dev libxi-dev libgl1-mesa-dev
```

```bash
cmake --preset release
cmake --build --preset release
ctest --preset release
```

The app is `build/release/app/ClipClean_artefacts/Release/ClipClean`, the command-line tool is
`build/release/cli/clipclean-cli`.

### Windows

Install Visual Studio 2022 with the "Desktop development with C++" workload, then run the same
three commands from a "x64 Native Tools Command Prompt for VS 2022" (it puts CMake and Ninja on
`PATH`).

### Presets

| Preset | Use |
|---|---|
| `debug` | Day-to-day development |
| `release` | Benchmarks and packaging |
| `asan` | Debug build with AddressSanitizer and UBSan (Linux only) |

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md) and [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

## License

AGPL-3.0-only. See [LICENSE](LICENSE). ClipClean is built on [JUCE](https://juce.com), used under
its AGPLv3 license.
