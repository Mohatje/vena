# Vena

[**Download Vena**](https://github.com/Mohatje/vena/releases/latest) · [Keyboard and mouse](docs/shortcuts.md) · [Guide](docs/guide.md) · [Build from source](docs/build.md) · [![Build and release](https://github.com/Mohatje/vena/actions/workflows/build.yml/badge.svg?branch=main)](https://github.com/Mohatje/vena/actions/workflows/build.yml)

Vena is a compact graphical file explorer for Windows, Linux and macOS, built in [Blood](https://github.com/anomalyco/blood). Browse with the mouse, use Vim keys or type to select. Open a photo folder beside your work, copy files across panes and check exactly where each one landed.

![Vena showing the same photo folder in two panes. The list highlights four names containing “light” and the gallery shows previews.](assets/demo/workspace.png)

Vena draws 32 rows in a 1200 × 750 window at the default zoom. Thumbnails load as you browse. The development build can also [save previews between visits](docs/guide.md#keep-thumbnails-between-visits) for folders you reopen often.

## Install

| Desktop | Package | Portable |
| --- | --- | --- |
| Windows x64 | [Per-user installer](https://github.com/Mohatje/vena/releases/latest/download/Vena-windows-x64.msi) | [Windows ZIP](https://github.com/Mohatje/vena/releases/latest/download/Vena-windows-x64.zip) |
| Ubuntu 24.04 x64 | [Debian package](https://github.com/Mohatje/vena/releases/latest/download/Vena-linux-x64.deb) | [Linux tarball](https://github.com/Mohatje/vena/releases/latest/download/Vena-linux-x64.tar.gz) |
| macOS 15+, Apple silicon | [Vena.app ZIP](https://github.com/Mohatje/vena/releases/latest/download/Vena-macos-arm64.zip) | Unzip into Applications |

- **Windows** — Run the MSI, then open Vena from Start. The portable ZIP runs after extraction. Both builds are unsigned.
- **Ubuntu** — In the download folder, run `sudo apt install ./Vena-linux-x64.deb`, then start `vena`.
- **macOS** — Move `Vena.app` into Applications. This build is ad-hoc signed and unnotarized. [Apple explains how to review a blocked app](https://support.apple.com/en-us/102445).

See [requirements and troubleshooting](docs/guide.md#install) and [release notes and SHA-256 checksums](https://github.com/Mohatje/vena/releases/latest). Vena is early software. Try a disposable folder before moving important files.

**Want Win+E to open Vena?** Press **Ctrl+comma** on Windows and enable **Use Win+E for Vena**. The optional tray control starts at sign-in. Choose **Restore File Explorer** from its menu to switch back. [How it works](docs/guide.md#wine)

## Your first minute

Press **Ctrl+P** to find a command. Vena starts with Vim keys. **F8** switches to typing a filename directly. On macOS, use **Command** for the primary modifier.

| Try this | What happens |
| --- | --- |
| **Ctrl+E**, type a few letters | Jump to a recent folder, pin, Place or open pane. **Ctrl+Enter** opens a new tab. |
| **Ctrl+L**, type a path, **Tab** | Complete a path. Try `%USERPROFILE%\Downloads` on Windows or `$HOME/Downloads` on Linux and macOS. |
| **;** then **g**, **Enter** | Open the next name starting with G. |
| **/light**, **Enter**, then **n** or **N** | Highlight matches, then step forward or back with the other files still visible. |
| **f** / **Ctrl+F** | Use **f** to filter this list. Use **Ctrl+F** to search subfolders too. |
| **Ctrl+1** through **Ctrl+4** | Choose Details, Tiles, List or Gallery. Each folder remembers its view and sort. |
| **Ctrl+Alt+T** | Open a terminal in the focused folder. Also available from the folder menu. |
| **Ctrl+Shift+C** | Copy the selected paths as text for your editor or agent. |

## Work in two places

Split right with **Ctrl+D** or down with **Ctrl+Shift+D**. Use **Tab** or **Ctrl+Alt+arrows** to focus a pane. **Ctrl+Shift+Enter** zooms it. **Ctrl+Shift+T** reopens the last closed tab or pane. To keep this layout for next time, open **Ctrl+comma** and turn on [Restore workspace on launch](docs/guide.md#restore-a-workspace).

[![Walkthrough of splitting a pane, opening Gallery, zooming, reopening a pane and highlighting names](assets/demo/panes.gif)](https://github.com/Mohatje/vena/raw/refs/heads/main/assets/demo/panes.mp4)

[Download the 18-second MP4](https://github.com/Mohatje/vena/raw/refs/heads/main/assets/demo/panes.mp4) · [Pane shortcuts](docs/shortcuts.md#tabs-and-panes)

## Pick files by name

Type **/light** and press **Ctrl+Enter** to select all four matches. Save them with **Ctrl+S** and go elsewhere. When you return to the folder, **Ctrl+Shift+S** brings the selection back. Use **Ctrl+I** to invert or **Ctrl+Shift+I** to select by extension.

[![Walkthrough of selecting four photographs, leaving the folder and restoring the selection](assets/demo/selection.gif)](https://github.com/Mohatje/vena/raw/refs/heads/main/assets/demo/selection.mp4)

[Download the 17-second MP4](https://github.com/Mohatje/vena/raw/refs/heads/main/assets/demo/selection.mp4) · [Saving a selection](docs/guide.md#save-a-selection)

## Copy a batch and check the result

Drag from empty space or the row numbers to select files. **Shift+F5** copies to another pane and **Shift+F6** moves. If names collide, keep both or skip. Apply the choice once or to all remaining conflicts. **Ctrl+J** shows the paths, final names and errors. **Ctrl+Z** attempts a guarded undo.

[![Walkthrough of dragging a selection, resolving two name conflicts and checking the transfer report](assets/demo/copy.gif)](https://github.com/Mohatje/vena/raw/refs/heads/main/assets/demo/copy.mp4)

[Download the 17-second MP4](https://github.com/Mohatje/vena/raw/refs/heads/main/assets/demo/copy.mp4) · [File safety and limits](docs/guide.md#file-safety)

## Find the right version

If two folders have the same name, open **Ctrl+E** and add a parent name to your query. In this example, `frm` finds both copies of **Frames**. Type `archive frm` to pick the archived one. [More ways to switch folders](docs/guide.md#switch-folders)

![Vena matching two Frames folders and showing which tab and parent directory each belongs to](assets/demo/folders.png)

For files you haven’t visited yet, use **Ctrl+F**. Search results put the filename first and show its folder under **Location**. Long names keep both ends visible. **Alt+Enter** takes you to the matching file in its folder.

![Vena in light mode with long filenames, visible draft and approval suffixes, and a separate Location column](assets/demo/search.png)

## Performance and development

The [development preview](docs/preview.md) generated and drew **50,000 fresh thumbnails in 6.89 seconds** on one Windows 11 PC. The same seven-run test took 20.20 seconds on 0.5.0. That’s the median time to visit every page in an open window with a warm OS file cache and saved thumbnails off. [See the setup, tradeoffs and commands to repeat it](docs/preview.md#what-the-timer-measured).

In the [original Windows test](docs/validation.md#thumbnails), Vena 0.5.0 visited all 1,042 pages of a 50,000-file photo and video folder in a median of **24.29 seconds**, down from 32.37 seconds in 0.4.0. That’s three runs per version with a warm disk cache. The [4K test](docs/validation.md#a-dense-4k-grid) still missed the frame budget and used more memory. The [earlier paired benchmark](docs/performance.md) includes methods, raw data and an [offline report](https://github.com/Mohatje/vena/releases/download/v0.2.0/Vena-benchmarks.zip).

Vena uses Blood’s native `ui` and `image` packages. Build instructions and platform checks are in the [developer guide](docs/build.md). To [report a problem](https://github.com/Mohatje/vena/issues/new), include the version, OS, view and steps to reproduce it. Please remove private paths and file contents.

## License and credits

Vena’s original code is [MIT licensed](LICENSE). Dependencies retain their [own licenses](notices/README.md). Sample imagery comes from NASA’s Image and Video Library. [Image credits and demo sources](docs/demos.md)
