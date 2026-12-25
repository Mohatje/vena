# Vena

[![Build and release](https://github.com/Mohatje/vena/actions/workflows/build.yml/badge.svg)](https://github.com/Mohatje/vena/actions/workflows/build.yml) · [Download Vena](https://github.com/Mohatje/vena/releases/latest) · [Shortcuts](docs/shortcuts.md) · [Performance](docs/performance.md)

A compact graphical file explorer built in [Blood](https://github.com/anomalyco/blood) with Anomaly’s native `ui` and `image` packages. Press **; g** to jump to a name beginning with G, or **/report** and **Enter** to highlight names and move through them with **n** and **N**. The first screen fits 32 rows at 1200 × 750.

Vena 0.3.1 is a daily-use trial. It leaves file associations alone and has no updater, account, telemetry, plug-in manager or background index. Closing the window ends the file manager after active operations finish. The optional [Win+E tray control](#wine-on-windows) stays available until you turn it off.

![Vena showing a dense file list, marked files and a code preview](https://github.com/Mohatje/vena/blob/main/assets/vena.png?raw=true)

In the [0.2.0 Windows comparison](docs/performance.md), Vena opened a 100,000-file folder in 29.5 ms inside a running window. The first 48 thumbnails in a 50,000-file mixed library took 70 ms. Drawing every page took 22.2 seconds on the same PC. [Download the interactive benchmark report](https://github.com/Mohatje/vena/releases/download/v0.2.0/Vena-benchmarks.zip) to inspect individual runs.

## Install

| Desktop | Package | Portable |
| --- | --- | --- |
| Windows x64 | [Per-user installer](https://github.com/Mohatje/vena/releases/latest/download/Vena-windows-x64.msi) | [Windows ZIP](https://github.com/Mohatje/vena/releases/latest/download/Vena-windows-x64.zip) |
| Ubuntu 24.04 x64 | [Debian package](https://github.com/Mohatje/vena/releases/latest/download/Vena-linux-x64.deb) | [Linux tarball](https://github.com/Mohatje/vena/releases/latest/download/Vena-linux-x64.tar.gz) |
| Apple silicon, macOS 15+ | [Vena.app ZIP](https://github.com/Mohatje/vena/releases/latest/download/Vena-macos-arm64.zip) | |

**Windows** · Open the MSI for a Start menu shortcut. For a portable copy, extract the ZIP and open `Vena.exe`. The app uses Direct3D 12, DirectWrite, an AVX2-capable processor and the [Microsoft Visual C++ x64 runtime](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist?view=msvc-170). The installer and executable are unsigned. Try `Vena.exe --software` to use WARP if graphics startup fails.

**Linux** · Run `sudo apt install ./Vena-linux-x64.deb` in the download folder, then launch `vena`. The tarball extracts to `Vena/`. Keep its `lib/` beside `vena`. This build requires x86-64-v3, Vulkan and desktop libraries compatible with Ubuntu 24.04. Install `wl-clipboard` or `xclip` for exchanging files with other apps. Without a clipboard helper Vena keeps its own selection for pasting within the process.

**macOS** · Unzip and move `Vena.app` to Applications. This build has an ad-hoc signature, without Developer ID or notarization. Gatekeeper may block it. Follow [Apple’s guidance for downloaded apps](https://support.apple.com/en-us/102445).

Use [the release page](https://github.com/Mohatje/vena/releases/latest) for updates and SHA-256 checksums. Sign in with an account that has access to this repository. For example, with the authenticated GitHub CLI you can run `gh release download --repo Mohatje/vena --pattern Vena-windows-x64.msi`. Pass a folder or filename to the executable to open that location directly.

## Win+E on Windows

To open a Vena window with **Win+E**, press **Ctrl+comma** and turn on **Use Win+E for Vena**. The switch is off on a fresh install. Enabling it starts a tray process for your account and registers it to run when you sign in. It works even with no Vena windows open. Double-click the tray icon to open a window.

To switch back immediately, turn the option off or right-click Vena’s tray icon and choose **Restore File Explorer**. This also removes the sign-in entry. Disable it before moving a portable copy or switching between portable and installed versions. It does not replace the Windows shell or change file associations. Other Win+E remappers may conflict.

The same controls work from the folder containing `Vena.exe`. Run `.\Vena.exe --enable-win-e`, `.\Vena.exe --win-e-status` or `.\Vena.exe --disable-win-e`. Use the tray or Appearance to see the current state when running the graphical executable. [Implementation and command exit codes](docs/build.md#wine).

## First five minutes

1. Press **Ctrl+L**, type a path and use **Tab** to complete it. Try a relative folder, `..` or `~`. A file path selects the file in its folder.
2. Use **j/k** or the arrows. Press **27G** to jump to row 27. In Details, **h/l** go up or open. In a grid they move left and right. **Enter** opens, **Backspace** goes up and **Alt+Left** goes back in every view.
3. Use **/** for highlights, **f** to filter the list or **Ctrl+F** to search subfolders. Try `report *.pdf` for a recursive search. **F8** switches between Vim keys and typing to select.
4. Press **Ctrl+D** to split right or **Ctrl+Shift+D** to split down. Use **Ctrl+Alt+arrows** to focus any neighbor, or **Tab** to cycle. **Ctrl+Shift+Enter** zooms the active pane. Press it again to restore the layout.
5. Press **Ctrl+Shift+C** to copy selected paths as text for your editor or agent. **Ctrl+Shift+B** pins the current folder. **g 1** jumps to the first pin.

Press **?** or **Ctrl+P** for searchable commands. Point at a toolbar icon to see its action and shortcut in the status bar. [All shortcuts and mouse actions](docs/shortcuts.md) are available offline.

## Work across folders

Use the split button on the tab strip to create up to eight panes in a tab. Each has its own folder, history, scroll position and selection. Click a pane number to jump to a folder, drag a divider to resize or double-click to center it. **Ctrl+W** closes one pane. **Ctrl+Shift+W** closes the tab. When the window becomes too small to fit the layout, Vena keeps the focused pane visible. Widen it again to restore the others.

Drag from empty space or the row numbers to select a rectangle. **Shift** adds to the selection, **Ctrl** toggles and **Esc** cancels the drag. Hold near an edge to scroll. **Space** marks files from the keyboard. **Shift+F5** copies to another pane and **Shift+F6** moves. With three or more open, Vena asks you to choose the destination.

![Split view with two folders stacked beside a third](https://github.com/Mohatje/vena/blob/main/assets/panes.png?raw=true)

## Views and appearance

Use **Ctrl+1** for Details, **Ctrl+2** for Tiles, **Ctrl+3** for a multi-column list or **Ctrl+4** for a large gallery. Each folder remembers your view. Use the view button to reset one folder or choose a new default. Right-click a Details heading or press **Ctrl+Shift+comma** to choose columns. Drag headings to reorder and dividers to resize.

**Ctrl+comma** opens Appearance. Change themes or row density, toggle Places and preview, or adjust zoom from 75% to 160% as space allows. **Ctrl+wheel** and **Ctrl+plus/minus** also zoom. **Ctrl+0** resets it.

On Windows the tab strip doubles as the title bar. Right-click files, empty space, drives, pins and breadcrumbs for the classic shell menu, with a **Vena** submenu. The **…** button keeps Vena’s own folder actions close at hand. App and shortcut icons load for visible items. You can turn them off under Appearance.

## Browsing media

In Tiles at 1200 × 750 you can see 48 thumbnails with the preview or 64 without it. **F3** gives the grid more room. Use **h/j/k/l** or the arrows to move between tiles, **Space** to mark files and **F5** to retry missing thumbnails.

Vena usually loads the screen and one extra row on either side. In a watched folder it can prepare three rows as you scroll or up to two pages as you page through. If you scroll faster than videos can decode, Vena gives the incoming edge a head start. Thumbnails stay in memory during the session. No library import, thumbnail database or background scan of your drive is needed. See [measurements and format limits](docs/performance.md).

## Before using it on important files

Use disposable copies for your first transfers and keep backups. **Delete** opens a confirmation. Vena requests the system trash and reports failures. There is no permanent delete command. Commands in an operating system’s own context menu or another app run outside Vena’s undo history.

- Copy and move preserve an existing destination by using a numbered sibling. Rename and restore refuse collisions. Folder copies do not merge. A failed batch may have completed some items or left a partially copied directory.
- A pending pane transfer keeps its original source paths and destination choices. If a refresh changes the selection or the destination before confirmation, Vena asks you to choose again. A late refresh preserves your current filter, focus and scroll position.
- For local rename, trash and pane transfers, Vena checks the listed file type, modification time and file size again before acting. A mismatch skips the item. Review the refreshed selection and retry. This check cannot distinguish replacements with identical metadata or prevent a simultaneous change during an OS call.
- **Esc** in the list requests cancellation. A blocked operating system call may take time to return. **Ctrl+Z** attempts a guarded undo of the most recent batch in this session. Undoing a copy or creation sends the unchanged result to the trash. Undoing a move or rename checks file identity. Replaced or changed copies are left alone.
- Cross-volume moves copy first, recheck both trees, then request trash for the source. If that is unavailable, the source stays and the status bar reports it. Vena checks identities, sizes and modification times. It does not hash every byte or guarantee preservation of ACLs, hard links and every platform-specific attribute. Use a dedicated migration tool for archival transfers.
- On a constrained Blood runtime with too few worker threads, Vena can fall back to serial file work. A slow disk or network call can then temporarily block the interface.
- Directory copies stop at links. Recursive search skips linked directories and limits results to 25,000 matches and 150,000 directories. Linux names that cannot be represented as UTF-8 are reported and skipped during browsing. A folder copy encountering one stops.
- Windows recycling is limited to fixed local drives. Linux uses the freedesktop home trash on the same filesystem. Linux supports dragging within Vena. For exchange with other applications use the clipboard. The **…** button and **Shift+F10** provide menus there.

## Preferences

Vena starts with 20-point rows, Details, Vim keys and the system theme. Places and preview appear when space permits. Vena saves pins, window size, hidden-file visibility, keyboard mode, appearance, Details columns and explicit view overrides for up to 256 folders (128 KiB of paths). A saved grid preference from 0.1.1 becomes the default view. Tabs, split layouts, history, undo data and search queries stay in memory.

| Platform | Settings file |
| --- | --- |
| Windows | `%LOCALAPPDATA%\Vena\settings.json` |
| Linux | `$XDG_CONFIG_HOME/Vena/settings.json` or `~/.config/Vena/settings.json` |
| macOS | `~/Library/Application Support/Vena/settings.json` |

Start with `Vena.exe --no-settings` on Windows or `vena --no-settings` on Linux to try the defaults without reading or writing preferences. Close Vena and move the settings file aside to reset it. A damaged or unrecognized file is left untouched.

## Development

[Build and test](docs/build.md) · [Performance and verification](docs/performance.md) · [0.1.1 media tests](docs/media.md) · [0.1.0 validation](docs/validation.md) · [Third-party notices](notices/README.md)

The native window loop and frame tests take design cues from Anomaly’s [Crypt client](https://github.com/anomalyco/crypt/blob/e9cec3b9b033ab17ec856e20486af1d9de0af93d/client/host.blood) and [bterm](https://github.com/anomalyco/blood/blob/v0.0.22/apps/bterm/main.blood). Vena draws its own toolbar, icons, tabs, file list, panes and prompts directly in Blood. The source archive includes the earlier research and HTML sketch for design history.

## License

Vena’s original code uses the [BSD Zero Clause License](LICENSE) (`0BSD`). You can use, change and redistribute it, including commercially, without attribution. See [third-party notices](notices/README.md) for Blood, wgpu-native and optional system libraries.
