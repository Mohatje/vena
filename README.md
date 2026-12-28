# <img src="assets/brand/bend.svg" width="32" height="32" alt="" align="center"> Harepath

[**Download Harepath**](https://github.com/Mohatje/harepath/releases/latest) · [Keyboard and mouse](docs/shortcuts.md) · [Guide](docs/guide.md) · [Build from source](docs/build.md) · [![Build and release](https://github.com/Mohatje/harepath/actions/workflows/build.yml/badge.svg?branch=main)](https://github.com/Mohatje/harepath/actions/workflows/build.yml)

Harepath is a compact graphical file explorer for Windows, Linux and macOS, built in [Blood](https://github.com/anomalyco/blood). Browse with the mouse, use Vim keys or type to select. Open a photo folder beside your work, copy files across panes and check exactly where each one landed.

![Harepath showing the same photo folder in two panes. The list highlights four names containing “light” and the gallery shows previews.](assets/demo/workspace.png)

Harepath draws 32 rows in a 1200 × 750 window at the default zoom. Tiles and Gallery [save thumbnails between visits](docs/guide.md#keep-thumbnails-between-visits) by default. Change or clear the cache in **Ctrl+comma**.

## Install

**Upgrading from Vena?** Close its windows and install Harepath. A fresh profile imports your settings, pins, folder views and saved workspace. The Windows installer also keeps your Win+E choice. [Upgrade details for each platform](docs/guide.md#upgrading-from-vena)

| Desktop | Package | Portable |
| --- | --- | --- |
| Windows x64 | [Per-user installer](https://github.com/Mohatje/harepath/releases/latest/download/Harepath-windows-x64.msi) | [Windows ZIP](https://github.com/Mohatje/harepath/releases/latest/download/Harepath-windows-x64.zip) |
| Ubuntu 24.04 x64 | [Debian package](https://github.com/Mohatje/harepath/releases/latest/download/Harepath-linux-x64.deb) | [Linux tarball](https://github.com/Mohatje/harepath/releases/latest/download/Harepath-linux-x64.tar.gz) |
| macOS 15+, Apple silicon | [Harepath.app ZIP](https://github.com/Mohatje/harepath/releases/latest/download/Harepath-macos-arm64.zip) | Unzip into Applications |

- **Windows** — Run the MSI, then open Harepath from Start. The portable ZIP runs after extraction. Both builds are unsigned.
- **Ubuntu** — In the download folder, run `sudo apt install ./Harepath-linux-x64.deb`, then start `harepath`.
- **macOS** — Move `Harepath.app` into Applications. This build is ad-hoc signed and unnotarized. [Apple explains how to review a blocked app](https://support.apple.com/en-us/102445). You can grant [folder access](docs/guide.md#mac-folder-access) as you go or open **Harepath → Settings → Full Disk Access**.

See [requirements and troubleshooting](docs/guide.md#install) and [release notes and SHA-256 checksums](https://github.com/Mohatje/harepath/releases/latest). Harepath is early software. Try a disposable folder before moving important files.

**Want Win+E to open Harepath?** Press **Ctrl+comma** on Windows and enable **Use Win+E for Harepath**. The optional tray control starts at sign-in. Choose **Restore File Explorer** from its menu to switch back. [How it works](docs/guide.md#wine)

## Your first minute

Press **Ctrl+P** to find a command. Harepath starts with Vim keys. **F8** switches to typing a filename directly. On macOS, use **Command** for the primary modifier.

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

[![Walkthrough of splitting a pane, opening Gallery, zooming, reopening a pane and highlighting names](assets/demo/panes.gif)](https://github.com/Mohatje/harepath/raw/refs/heads/main/assets/demo/panes.mp4)

[Download the 18-second MP4](https://github.com/Mohatje/harepath/raw/refs/heads/main/assets/demo/panes.mp4) · [Pane shortcuts](docs/shortcuts.md#tabs-and-panes)

## Pick files by name

Type **/light** and press **Ctrl+Enter** to select all four matches. Save them with **Ctrl+S** and go elsewhere. When you return to the folder, **Ctrl+Shift+S** brings the selection back. Use **Ctrl+I** to invert or **Ctrl+Shift+I** to select by extension.

[![Walkthrough of selecting four photographs, leaving the folder and restoring the selection](assets/demo/selection.gif)](https://github.com/Mohatje/harepath/raw/refs/heads/main/assets/demo/selection.mp4)

[Download the 17-second MP4](https://github.com/Mohatje/harepath/raw/refs/heads/main/assets/demo/selection.mp4) · [Saving a selection](docs/guide.md#save-a-selection)

## Copy a batch and check the result

Drag from empty space or the row numbers to select files. **Shift+F5** copies to another pane and **Shift+F6** moves. If names collide, keep both or skip. Apply the choice once or to all remaining conflicts. **Ctrl+J** shows the paths, final names and errors. **Ctrl+Z** attempts a guarded undo.

[![Walkthrough of dragging a selection, resolving two name conflicts and checking the transfer report](assets/demo/copy.gif)](https://github.com/Mohatje/harepath/raw/refs/heads/main/assets/demo/copy.mp4)

[Download the 17-second MP4](https://github.com/Mohatje/harepath/raw/refs/heads/main/assets/demo/copy.mp4) · [File safety and limits](docs/guide.md#file-safety)

## Find the right version

If two folders have the same name, open **Ctrl+E** and add a parent name to your query. In this example, `frm` finds both copies of **Frames**. Type `archive frm` to pick the archived one. [More ways to switch folders](docs/guide.md#switch-folders)

![Harepath matching two Frames folders and showing which tab and parent directory each belongs to](assets/demo/folders.png)

For files you haven’t visited yet, use **Ctrl+F**. Search results put the filename first and show its folder under **Location**. Long names keep both ends visible. **Alt+Enter** takes you to the matching file in its folder.

![Harepath in light mode with long filenames, visible draft and approval suffixes, and a separate Location column](assets/demo/search.png)

## Performance and development

In a [Windows 11 test for 0.6.0](docs/preview.md#what-the-timer-measured), build `1daf087` generated and drew **50,000 fresh thumbnails in 6.11 seconds**. Vena 0.5.0 took 19.49 seconds on the same PC. We measured six visits per build in an open window with a warm OS file cache and saved thumbnails off. The first 48 thumbnails filled in 49 ms, down from 66 ms. The first individual image took about 3 ms longer.

[Time your own folder](docs/preview.md#time-a-folder-on-your-own-pc) · [Earlier Windows measurements](docs/validation.md) · [0.2.0 performance report](docs/performance.md) · [Offline report](https://github.com/Mohatje/harepath/releases/download/v0.2.0/Vena-benchmarks.zip)

Harepath uses Blood’s native `ui` and `image` packages. Build instructions and platform checks are in the [developer guide](docs/build.md). To [report a problem](https://github.com/Mohatje/harepath/issues/new), include the version, OS, view and steps to reproduce it. Please remove private paths and file contents.

## License and credits

Harepath’s original code is [MIT licensed](LICENSE). Dependencies retain their [own licenses](notices/README.md). Sample imagery comes from NASA’s Image and Video Library. [Image credits and demo sources](docs/demos.md)
