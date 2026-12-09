# Instructions for coding agents

Read [SPEC.md](SPEC.md) fully before starting, then [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)
and [docs/DECISIONS.md](docs/DECISIONS.md). Everything in [CONTRIBUTING.md](CONTRIBUTING.md)
applies to you too.

## Working

- Work one milestone at a time, in the order of SPEC.md §12. Don't start the next milestone with
  failing tests.
- When the spec is ambiguous, pick the simplest option that satisfies the acceptance criteria and
  log it in `docs/DECISIONS.md` (date, decision, reason, alternatives).
- When a spec requirement looks wrong or impossible, stop and write the problem and a proposed
  change in `docs/DECISIONS.md`. Don't deviate silently.
- Never add a dependency that SPEC.md §2 doesn't list without logging it in `docs/DECISIONS.md`.
- Keep the core free of JUCE. Put logic in the core or in testable non-UI classes (such as
  `RenderEngine`), not in Components.

## Building and testing

Use the presets, always:

```bash
cmake --preset debug && cmake --build --preset debug && ctest --preset debug
```

Run the full suite after every meaningful change. Use the `asan` preset for core changes. Run
`clang-format -i` on files you touch.

You usually can't see the GUI. Verify behaviour through core tests and the CLI, and when you
report back, keep what you ran separate from what you reasoned about. If something only a human
can check (audio playback, drag and drop, visual smoothness) is involved, say so and add it to
`docs/QA.md`.

## Writing

- Commit messages: one short line prefixed with the area (`[core] trim silence detection`), as
  listed in CONTRIBUTING.md. No body, no trailers.
- Comments describe the code as it is now. Only comment what a reader who knows C++ and DSP would
  find surprising. No history, no plans, no restating the next line.
- Don't commit, push or tag unless asked.
