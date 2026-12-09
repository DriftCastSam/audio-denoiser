# Contributing

## Ground rules

- [SPEC.md](SPEC.md) is the source of truth. If you need to deviate from it, or it turns out to be
  wrong, write the problem and the proposed change in [docs/DECISIONS.md](docs/DECISIONS.md)
  first.
- `core/` never includes or links JUCE. A test (`core_has_no_juce`) and a configure-time check
  enforce it.
- Ops are pure: output depends only on the input buffer, the op's parameters and the
  `OpContext`. Anything cached goes through `RenderCache`.
- New third-party dependencies need an entry in `docs/DECISIONS.md` with license and reason, and
  must be pinned by tag or commit plus archive hash in `cmake/Dependencies.cmake`.

## Workflow

1. Branch from `main`.
2. Build and test with the presets (see the README):
   ```bash
   cmake --preset debug && cmake --build --preset debug && ctest --preset debug
   ```
   Run the `asan` preset before opening a PR that touches the core.
3. Format with `clang-format -i` (version 21, which CI pins). CI fails on unformatted code.
4. Open a PR. CI builds and tests on Ubuntu 22.04 and Windows Server 2022, plus an ASan/UBSan
   build on Linux. Keep PRs to one milestone task.

## Commits

One short line, prefixed with the area it touches: `[core] denoise mask smoothing`. Areas:
`[core]`, `[cli]`, `[ui]`, `[test]`, `[build]`, `[ci]`, `[docs]`, `[repo]`. One logical change
per commit.

## Code style

- C++20. `.hpp`/`.cpp`. Four-space indent, 100 columns, enforced by `.clang-format`.
- Core and CLI build with `-Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror` (`/W4 /WX`
  on MSVC). Fix warnings, don't silence them.
- Audio is `float`; filter state and accumulators are `double`.
- No exceptions out of the core's public API in the audio path. Ops report problems through
  `OpResult::warnings`.
- In the app, no allocation, locks or file I/O on the audio thread.
- Comments say what is surprising about the code (a numerical subtlety, an ordering constraint,
  a library quirk). They don't narrate history or restate the next line.

## Tests

- Every op and DSP block gets Catch2 tests in `tests/core/`, with fixtures generated in test code
  from a seeded RNG. Don't commit binary fixtures over 1 MB.
- Anything the GUI does should be reachable and testable through the core or the CLI.
- GUI behaviour is checked by hand with [docs/QA.md](docs/QA.md).

## Releases

Releases are cut by tagging `vX.Y.Z` on `main`. The release workflow (milestone M6) builds the
AppImage and the Windows installer and attaches them to a GitHub Release. Update `CHANGELOG.md`
before tagging.
