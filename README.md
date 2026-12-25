# Vena

Vena is a compact graphical file explorer built with Blood 0.0.22 and Anomaly’s native `ui` and `image` packages. It starts in your home folder with the file list focused. Open a path directly by passing a folder or filename to the executable.

This is version 0.1.1 of the daily-use trial. Vena leaves system file associations alone. There is no account, release popup, update service, telemetry, plug-in manager or background index. Closing the last window ends the process after active operations finish.

## Run it

**Windows x64** · Extract the Windows zip and open `Vena.exe`. The app also runs by itself. It is unsigned. It uses Direct3D 12, DirectWrite and the Microsoft Visual C++ x64 runtime. The tested toolchain targets AVX2-capable processors. Pass `--software` to try the Windows WARP renderer if GPU startup is slow.

**Linux x64** · Extract the tarball and run `./vena` from its folder. Keep the included `lib` directory beside the binary. This build targets x86-64-v3 and Ubuntu 24.04 or compatible systems, with Vulkan, Fontconfig, FreeType, HarfBuzz, Wayland, XCB, XCB RandR and xkbcommon. Use `xdg-open` for opening files and `wl-clipboard` or `xclip` for the file clipboard. Without a working clipboard helper Vena keeps its own file selection for pasting within the process.

**macOS on Apple silicon** · Source and a local app bundle script are included. The Blood target compiles to ARM64 object files. AppKit integration still requires a real macOS build and desktop test. Treat it as experimental.

## First five minutes

1. Press **Ctrl+L**, type a path and use **Tab** to complete it. Try a relative folder, `..` or `~`. A file path selects the file in its folder.
2. Move with **j/k** or the arrow keys. Press **27G** to jump to row 27. Use **l** or Enter to open, **h** to go up, **Alt+Left** to go back.
3. Press **/**, type a fragment, and use **Tab** to keep the filtered list. **Esc** clears it. **Ctrl+F** searches subfolders. Try `report *.pdf`.
4. Press **F4** to split. Navigate in the right pane, then use **Tab** to switch sides. Mark files with **Space** and move between them with **j/k**. **Shift+F5** copies to the opposite pane. **Shift+F6** moves.
5. Press **Ctrl+Shift+C** to copy selected paths as text for your editor or agent. **Ctrl+D** pins the current folder. **g 1** jumps to the first pin.

Press **?** or **Ctrl+P** for searchable commands. Point at a toolbar icon to see its action and shortcut in the status bar. [All shortcuts and mouse actions](docs/shortcuts.md) are available offline.

## Browsing media

Use **Ctrl+2** for the thumbnail grid, **F3** to give it more room and **Ctrl+1** to return to details. At 1200 × 750 you can see 48 thumbnails with the inspector or 64 without it. Arrow keys move by tile, **Space** marks files and **/** filters the current folder. **F5** also retries missing thumbnails.

Vena requests visible media first and looks one row ahead and behind. Decoded images stay in memory during the session. There is no library import, thumbnail database or background scan of your drive. Format availability varies with the platform. The [thumbnail report](docs/media.md) covers the 50,000-file benchmark, 4K stress tests, supported types and limits.

## Before using it on important files

Use disposable copies for your first transfers and keep backups. **Delete** opens a confirmation. Vena requests the system trash and reports failures. There is no permanent delete command. Commands in an operating system’s own context menu or another app run outside Vena’s undo history.

- Copy and move preserve an existing destination by using a numbered sibling. Rename and restore refuse collisions. Folder copies do not merge. A failed batch may have completed some items or left a partially copied directory.
- For local rename, trash and pane transfers, Vena checks the listed file type, modification time and file size again before acting. A mismatch skips the item. Review the refreshed selection and retry. This check cannot distinguish replacements with identical metadata or prevent a simultaneous change during an OS call.
- **Esc** in the list requests cancellation. A blocked operating system call may take time to return. **Ctrl+Z** attempts a guarded undo of the most recent batch in this session. Undoing a copy or creation sends the unchanged result to the trash. Undoing a move or rename checks file identity. Replaced or changed copies are left alone.
- Cross-volume moves copy first, recheck both trees, then request trash for the source. If that is unavailable, the source stays and the status bar reports it. Vena checks identities, sizes and modification times. It does not hash every byte or guarantee preservation of ACLs, hard links and every platform-specific attribute. Use a dedicated migration tool for archival transfers.
- On a constrained Blood runtime with too few worker threads, Vena can fall back to serial file work. A slow disk or network call can then temporarily block the interface.
- Directory copies stop at links. Recursive search skips linked directories and limits results to 25,000 matches and 150,000 directories. Linux names that cannot be represented as UTF-8 are reported and skipped during browsing. A folder copy encountering one stops.
- Windows recycling is limited to fixed local drives. Linux uses the freedesktop home trash on the same filesystem. Linux supports dragging within Vena. For exchange with other applications use the clipboard. The **…** button and **Shift+F10** provide menus there.

## Preferences

The defaults are 20-point rows, details view, places and preview when space permits, with the system theme. Search commands for “compact”, “theme”, “sidebar” or “preview”. Pins, appearance, hidden-file visibility, view and window size persist. Open tabs, navigation history, undo data and search queries stay in memory.

| Platform | Settings file |
| --- | --- |
| Windows | `%LOCALAPPDATA%\Vena\settings.json` |
| Linux | `$XDG_CONFIG_HOME/Vena/settings.json` or `~/.config/Vena/settings.json` |
| macOS | `~/Library/Application Support/Vena/settings.json` |

Close Vena and move the settings file aside to reset it. A damaged or unrecognized file is left untouched.

## Development

[Build and test](docs/build.md) · [0.1.1 media tests](docs/media.md) · [0.1.0 validation](docs/validation.md) · [Third-party notices](notices/README.md)

The native window loop and frame tests draw on Anomaly’s [Crypt client](https://github.com/anomalyco/crypt/blob/e9cec3b9b033ab17ec856e20486af1d9de0af93d/client/host.blood) and [bterm](https://github.com/anomalyco/blood/blob/v0.0.22/apps/bterm/main.blood). Vena draws its own toolbar, icons, tabs, file list, panes and prompts directly in Blood. The source archive includes the earlier research and HTML sketch for design history.
