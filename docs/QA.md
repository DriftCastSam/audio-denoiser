# Manual QA checklist

Run before closing a milestone, on Linux and Windows. Record the date, commit and OS next to each
run. Add items as milestones land.

## M0

- [ ] App launches and shows an empty dark window.
- [ ] Window resizes, minimizes and closes cleanly (no crash or leak report on exit in a debug
      build).
- [ ] `clipclean-cli --version` prints the version.

## Later milestones

Load, select, noise region, A/B, export, batch, undo, drag and drop, unicode path. Expanded into
concrete steps as each feature lands.
