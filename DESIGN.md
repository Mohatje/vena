# A small desktop file explorer in Blood

Research and proposed first build · 24 December 2026

Open the requested folder on launch. Put the keyboard focus in the list. When the user comes back from a subfolder, the same item should still be under their cursor, even if the parent contains 100,000 files.

## What exists

- [Opah](https://github.com/regueiroangel/opah) is a Blood port of RustyFiles. It ships for Windows, Linux and macOS. Its [0.1.1 test notes](https://github.com/regueiroangel/opah/blob/main/docs/status.md) distinguish real Windows file tests from GUI tests in Wine. The macOS window was untested by hand. The project already includes a dock, converters and media playback. Its [compact listing and natural sort](https://github.com/regueiroangel/opah/blob/main/docs/architecture.md#lists) are worth studying.
- [blood-fm](https://github.com/kwm3354/blood-fm) is close to the desired scope. The author tested Ubuntu with X11 and warns that slow drives can freeze the window because directory reads run on the UI thread.
- [Rune Explorer](https://github.com/p4cs-974/rune-explorer) describes a macOS and Linux Blood rewrite. [eda](https://github.com/ashaney/eda) and [blooder](https://github.com/iGusky/blooder) are terminal file managers.

## The first build

Start a small project with one Blood codebase. Pin the [compiler release](https://github.com/anomalyco/blood/releases/tag/v0.0.22) and matching packages. [Blood is pre-alpha](https://github.com/anomalyco/blood#readme). Test a real [Windows x64 window](https://github.com/anomalyco/blood/blob/dev/docs/windows-bootstrap.md) first, then run the same read-only workflows on Linux and Apple silicon macOS before enabling writes.

1. **Browse.** Combine a compact places sidebar, clickable path, back, forward, up and one sortable details list. Type `/` to filter the current folder. Escape clears the filter. Enter opens the selection. Preserve the filter, selected entry and scroll position in navigation history.
2. **Stay responsive.** Read directories on bounded workers. Show names in batches, draw visible rows with [Blood’s virtual list](https://github.com/anomalyco/blood/blob/dev/pkg/ui/README.md), and defer extra metadata until needed. Let Back take effect immediately. Discard results from any superseded request, even if the OS is still finishing a blocked read. Keep selection tied to an entry, never a row number.
3. **Fit each desktop.** Test opening files with the default app, shell clipboard exchange, drag and drop, and native trash on each OS. Keep these integrations separate from the shared browsing code. [Blood’s desktop package](https://github.com/anomalyco/blood/blob/dev/pkg/ui/desktop/README.md) currently uses a stub on Linux.
4. **Handle writes carefully.** Add new folder, rename, copy, move and trash using disposable test fixtures first. Test existing destinations, locked files, broken links, case-only renames, full disks, interrupted cross-volume moves and disconnected shares. Never overwrite silently, remove a move source before the destination is complete, or silently fall back to permanent deletion.

## How to decide whether it is fast

[Opah reports](https://github.com/regueiroangel/opah/blob/main/docs/benchmarks.md) 42.2 ms to list and sort 97,369 items versus 182.4 ms for the RustyFiles core. The visible difference was smaller. Rows appeared after 293 ms versus 344 ms in three warm runs on one Fedora machine. [RustyFiles 1.3.4](https://github.com/gelenmedya/rustyfiles/releases/tag/v1.3.4) has since changed the UI. Recheck both applications on the same machine before making any speed claim.

These are proposed targets for a reference machine with an SSD. Measure the 95th percentile across at least 30 warm runs per case.

| Action | Target |
|---|---|
| Launch into 1,000 local entries, first selectable rows | Under 200 ms |
| Navigate into 100,000 entries, first selectable rows | Under 100 ms |
| Filter 100,000 names already in memory, keystroke to paint | Under 30 ms |
| Back from a stalled share to a cached folder | Under 100 ms, no late replacement |

Record cold starts separately. Also measure time to the complete sorted list, dropped frames while scrolling, idle CPU, process memory and GPU memory. Confirm the final filenames and ordering agree with the test fixtures.

## Keeping it small

Accept a feature when it shortens a frequent file task or prevents data loss, and measure its effect on startup and idle cost. Prefer the system’s default apps for viewing and editing. Leave out desktop replacement, add-ons, an always-on index and a resident updater. Use the OS package manager or a manual update command. Keep release notes on the release page. Closing the last window should exit the app once file jobs have finished.
