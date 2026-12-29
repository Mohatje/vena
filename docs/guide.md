# Using Harepath

[Shortcuts](shortcuts.md) · [Download the newest release](https://github.com/Mohatje/harepath/releases/latest) · [Back to the project](https://github.com/Mohatje/harepath)

## Install

**Windows** · Open the MSI for a Start menu shortcut. For a portable copy, extract the ZIP and open `Harepath.exe`. The app uses Direct3D 12, DirectWrite, an AVX2-capable processor and the [Microsoft Visual C++ x64 runtime](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist?view=msvc-170). The installer and executable are unsigned. Try `Harepath.exe --software` to use WARP if graphics startup fails.

**Linux** · Run `sudo apt install ./Harepath-linux-x64.deb` in the download folder, then launch `harepath`. The tarball extracts to `Harepath/`. Keep its `lib/` beside `harepath`. This build requires x86-64-v3, Vulkan and desktop libraries compatible with Ubuntu 24.04. Install `wl-clipboard` or `xclip` for exchanging files with other apps. Without a clipboard helper Harepath keeps its own selection for pasting within the process.

**macOS** · Unzip and move `Harepath.app` to Applications. This build has an ad-hoc signature, without Developer ID or notarization. Gatekeeper may block it. Follow [Apple’s guidance for downloaded apps](https://support.apple.com/en-us/102445).

For an upgrade, close your windows and run the new installer or replace the extracted app. The latest release includes a `SHA256SUMS.txt` file. Compare the SHA-256 for the downloaded file with its entry using `Get-FileHash` in PowerShell, `sha256sum` on Linux, or `shasum -a 256` on macOS. The checksums help detect a damaged download.

Pass a folder or filename to the executable to open that location directly. No compiler or development tools are needed. Screenshots, recordings and sample photos stay out of app downloads. The [online README](https://github.com/Mohatje/harepath#readme) includes the walkthroughs.

## Upgrading from Vena

Harepath is the new name for Vena. Close Vena’s windows so the last changes to your workspace are saved. Keep your existing installation until you have the new download.

- **Windows installer** · Run the MSI directly. It removes the previous MSI, adds Harepath to Start and carries over Win+E if the installed copy owned it. Uninstalling Vena first removes its Win+E registration. If that happened, enable it again in Harepath with **Ctrl+comma**.
- **Portable Windows** · If you enabled Win+E in the portable copy, choose **Restore File Explorer** from Vena’s tray menu before moving it. Extract the new ZIP, open `Harepath.exe` and enable Win+E again if you want it.
- **Linux** · Installing the new Debian package with `apt` replaces the old `vena` package. Update any custom shortcuts or scripts to run `harepath`. For the tarball, extract the new directory as a unit.
- **macOS** · Move `Harepath.app` to Applications. It has a new bundle identifier, so you may need to grant folder access again. Once you’ve checked your setup, you can remove `Vena.app` and replace its Dock shortcut.

A fresh Harepath profile imports valid `settings.json` and `workspace.json` files from the neighboring `Vena` directory. This keeps your pins, appearance, per-folder view and sort, and any saved tabs and splits. Your original JSON files stay in place. Existing Harepath settings or a workspace take priority. See [preferences](#preferences) for the paths. When disk caching is enabled, Harepath tries to move a compatible thumbnail store into place without overwriting an existing one. If it can’t, thumbnails regenerate as you browse.

## Mac folder access

You can use Harepath without Full Disk Access. When you open or preview a protected folder such as Documents, macOS may ask to let Harepath read its contents. Choose **Allow** for folders you want to browse. To review a decision, open **System Settings → Privacy & Security → Files & Folders → Harepath**.

If you prefer broader access and trust this copy of Harepath, choose **Harepath → Settings…** (**⌘,**) and click **Full Disk Access…** at the bottom. You can also find the command with **⌘P**. This opens Apple's settings. Adding Harepath to the list and turning on the switch is up to you.

1. In **System Settings → Privacy & Security → Full Disk Access**, find Harepath. If it's missing, use **+** and select `Harepath.app` in Applications.
2. Authenticate if asked, enable Harepath and reopen it. Turn the same switch off to revoke access.

[Full Disk Access](https://support.apple.com/en-us/149699) includes private data from other apps. It’s separate from Gatekeeper’s first-launch check. This release has an ad-hoc signature, so macOS may ask again after an update.

## Win+E

To open a Harepath window with **Win+E**, press **Ctrl+comma** and turn on **Use Win+E for Harepath**. The switch is off on a fresh install. Enabling it starts a tray process for your account and registers it to run when you sign in. It works even with no Harepath windows open. Double-click the tray icon to open a window.

To switch back immediately, turn the option off or right-click Harepath’s tray icon and choose **Restore File Explorer**. This also removes the sign-in entry. Disable it before moving a portable copy or switching between portable and installed versions. It does not replace the Windows shell or change file associations. Other Win+E remappers may conflict.

The same controls work from the folder containing `Harepath.exe`. Run `.\Harepath.exe --enable-win-e`, `.\Harepath.exe --win-e-status` or `.\Harepath.exe --disable-win-e`. Use the tray or Appearance to see the current state when running the graphical executable. [Implementation and command exit codes](build.md#wine).

## First five minutes

1. Press **Ctrl+L**, type a path and use **Tab** to complete it. Try a relative folder, `..` or `~`. A file path selects the file in its folder.
2. Use **j/k** or the arrows. Press **27G** to jump to row 27. In Details, **h/l** go up or open. In a grid they move left and right. **Enter** opens, **Backspace** goes up and **Alt+Left** goes back in every view.
3. Use **/** for highlights, **f** to filter the list or **Ctrl+F** to search subfolders. Try `report *.pdf` for a recursive search. **F8** switches between Vim keys and typing to select.
4. Press **Ctrl+D** to split right or **Ctrl+Shift+D** to split down. Use **Ctrl+Alt+arrows** to focus any neighbor, or **Tab** to cycle. **Ctrl+Shift+Enter** zooms the active pane. Press it again to restore the layout.
5. Press **Ctrl+Shift+C** to copy selected paths as text for your editor or agent. **Ctrl+Shift+B** pins the current folder. **g 1** jumps to the first pin.

Press **?** or **Ctrl+P** for searchable commands. Point at a toolbar icon to see its action and shortcut in the status bar. [All shortcuts and mouse actions](shortcuts.md) are available offline.

## Drives on Linux

Press **Ctrl+B** to show Places. Under **Drives**, select a mounted disk, network share or cloud folder such as an rclone mount. The list follows Linux mount changes automatically. A bar shows used space and the label shows available space when the filesystem reports it.

**On demand** marks an automount under `/mnt`, `/media` or `/run/media`. Opening it asks Linux to mount it, which can take time if the device is disconnected. Harepath leaves mounting and ejecting to the system.

## Switch folders

Press **Ctrl+E** or, with Vim keys on, **g f**. Type a few letters in order. For example, `frm` finds **Frames**. Add a second word such as `archive frm` to pick the copy under Archive. Harepath checks open panes, pins, Places and the last 128 folders visited in this window. It works without indexing your drive.

- **Enter** goes to the existing pane when that folder is already open. Otherwise it opens the folder here.
- **Shift+Enter** opens here even if there’s another pane. **Ctrl+Enter** opens a new tab.
- Use the arrows to choose and **Esc** to leave. Use **Ctrl+F** instead to search for something you haven’t visited yet.

### Edit a path

Click a parent in the path bar to jump there, or **Ctrl+click** to open it in a new tab. Harepath shows the complete trail when there’s room. Press **Ctrl+L**, **F6** or **Alt+D** (Windows and Linux) to edit the path. On macOS use **Command+L**. Drag across text or Shift-click to extend the selection. **Tab** completes a name and **Shift+Tab** cycles backward.

Paste a quoted path or start with a variable pointing to an absolute folder, such as `%USERPROFILE%\Downloads` on Windows or `$HOME/Downloads` on Linux and macOS. Harepath expands only the first component and never runs a shell. If opening the path fails, the field stays open with the final part selected. Type a correction and press **Enter** again, or press **Esc** to stay where you were.

## Work across folders

Use the split button on the tab strip to create up to eight panes in a tab. Each has its own folder, history, scroll position and selection. Click a pane number to jump to a folder, drag a divider to resize or double-click to center it. **Ctrl+W** closes one pane. **Ctrl+Shift+W** closes the tab. When the window becomes too small to fit the layout, Harepath keeps the focused pane visible. Widen it again to restore the others.

Drag from empty space or the row numbers to select a rectangle. **Shift** adds to the selection, **Ctrl** toggles and **Esc** cancels the drag. Hold near an edge to scroll. **Space** marks files from the keyboard. **Shift+F5** copies to another pane and **Shift+F6** moves. With three or more open, Harepath asks you to choose the destination.

Press **Ctrl+Shift+A** or click the counter beside the last visible tab. Type part of a tab’s path and select it with the arrows and **Enter**. Press **Ctrl+Shift+T** to reopen a closed pane or tab. Harepath keeps the last 16 closures in this window. It rereads the folder, restores the view and tries to focus the same name. It leaves file marks clear. If the split layout has changed, the folder opens in a new tab.

## Save a selection

Type **/light** and press **Ctrl+Enter** to add all matching names to your marks. Repeat with another word to combine groups. If you already accepted the highlights with **Enter**, use **Ctrl+Shift+M**. **Ctrl+I** inverts the visible selection. **Ctrl+Shift+I** selects files with the same extension as the focused file, or all folders if you focus a folder. You can also use **… → Selection tools**.

Press **Ctrl+S** to save the marks, or the focused item if there are no marks. Come back to the same folder and press **Ctrl+Shift+S** to restore them. This replaces the current marks if any saved items still match. Check the count before acting. Harepath skips hidden, filtered, missing and changed entries using their names, sizes, modification times and attributes. An identical replacement can pass those checks.

Each folder or exact recursive search has one saved set. Saving again replaces it. Use **Forget saved selection** to clear it. Harepath keeps up to 16 sets in this window, with a combined estimated budget of 32 MiB. Older sets drop out first. Closing the window clears them.

## Restore a workspace

Open **Ctrl+comma** and turn on **Restore workspace on launch** in the window you want to keep. Close the window and start Harepath normally. Harepath restores the active tab and pane, other tabs, folders, split sizes, pane zoom and preview state. Other tabs load their folders when you switch to them. A search reopens at its starting folder. If a folder is unavailable, the pane tries Home. Reconnect the drive and use **Alt+Left** to retry.

Restore is off by default. When enabled, Harepath saves folder paths and layout in plain text in `workspace.json` beside [settings](#preferences). It updates the file periodically and on close. A workspace can contain up to 128 tabs with eight panes each, within 1 MiB. A launch with a path opens that location directly. Opening a second window, including through **Win+E**, leaves the first window’s workspace alone. To clear the saved layout, turn off restore in the window that saves it.

## Views and appearance

Use **Ctrl+1** for Details, **Ctrl+2** for Tiles, **Ctrl+3** for a multi-column list or **Ctrl+4** for a large gallery. Each folder remembers your view. Use the view button to reset one folder or choose a new default. Right-click a Details heading or press **Ctrl+Shift+comma** to choose columns. Drag headings to reorder and dividers to resize.

**Ctrl+comma** opens Appearance. Change themes or row density, toggle Places and preview, or adjust zoom from 75% to 160% as space allows. **Ctrl+wheel** and **Ctrl+plus/minus** also zoom. **Ctrl+0** resets it.

On Windows the tab strip doubles as the title bar. Right-click files, empty space, drives, pins and breadcrumbs for the classic shell menu, with a **Harepath** submenu. The **…** button keeps Harepath’s own folder actions close at hand. App and shortcut icons load for visible items. You can turn them off under Appearance.

Each folder remembers the most recent view and sorting choice made there. Click a heading once to sort and again to reverse. To return to name order, choose **Reset folder sort** from the view menu. This preserves the view choice. View and sort changes in a recursive search last for that search. **Make this the default** changes the app default and keeps the folder’s own saved view. Search results show a relative **Location** by default. A dot means the search root. Hide this column in a search without changing the columns in regular folders.

## Terminals

Use **Ctrl+Alt+T** or the **Open terminal here** command for the focused pane. On macOS use **Command+Option+T**. The Control or Command key with the backtick key also works. If your desktop assigns the shortcut to another app, use **Ctrl+P** and type `terminal`.

Right-click a folder, a pin, a drive or a breadcrumb to open a terminal there. On a file, the command uses the file’s parent. Windows lists it under **Harepath** in the shell menu. Harepath uses Windows Terminal with a Windows PowerShell fallback, Terminal on macOS, and `xdg-terminal-exec` or an installed terminal emulator on Linux. A profile that changes directory at startup can override the starting folder.

## Browsing media

In Tiles at 1200 × 750 you can see 48 thumbnails with the preview or 64 without it. **F3** gives the grid more room. Use **h/j/k/l** or the arrows to move between tiles, **Space** to mark files and **F5** to retry missing thumbnails.

Thumbnails appear as you browse. Harepath starts with visible items and looks ahead in the direction you move. To compare two folders side by side, split with **Ctrl+D** and set just one pane to Gallery with **Ctrl+4**.

### Keep thumbnails between visits

Tiles and Gallery save small previews on disk by default. Harepath generates thumbnails as you browse and reuses them when you return, even after you quit. It never imports your library or scans other folders in the background.

Open **Ctrl+comma → Cache thumbnails on disk** to check or change this preference. Turning it off clears saved previews and keeps new ones in memory only. If you upgrade from 0.6.0, Harepath respects the stored setting. That version could save “off” even if you never touched the switch. A profile without a saved choice starts with caching on.

- **Limit** — 1 GiB and 65,536 entries shared across folders. Higher zoom and larger displays can fill it sooner. Under pressure Harepath favors thumbnails that took more work to produce.
- **Privacy** — The cache contains recognizable images and video frames that may remain after you delete the originals. It is unencrypted. Harepath uses fingerprints of paths and file metadata for lookups. Turn caching off before browsing sensitive folders. Operating system preview services may keep their own copies.
- **Refresh** — Press **F5** if an editor changes an image without changing its size or timestamp. This invalidates Harepath’s saved entries for that folder.
- **Clear once** — Choose **Ctrl+P → Clear saved thumbnails** to empty the file without changing your preference. Visible pictures can stay in memory while the window is open. If another window is using the file, close it and try again. A busy or unavailable cache leaves browsing in memory.

Harepath uses `thumbnails-v1.bin` under `%LOCALAPPDATA%\Harepath` on Windows, `~/Library/Caches/Harepath` on macOS and `$XDG_CACHE_HOME/Harepath` or `~/.cache/Harepath` on Linux. On Windows only paths on fixed drives are eligible. On macOS and Linux Harepath skips common removable media paths under `/Volumes`, `/media` and `/run/media`. Other mount points may still be cached. Close Harepath before manually removing this file.

### Photos and video

For a 4K JPEG, a grid cell may need only the average of each 8 × 8 block. Harepath uses more detail for smaller reductions. It can also use camera previews inside JPEG, DNG, NEF, NRW, ARW, SR2, CR2, CR3, RAF, RW2 and ORF files. A RAW tile shows how the camera rendered the scene. The camera, its settings and the embedded preview determine whether one is available. The file stays untouched.

The standard Windows build uses Windows media services. The optional **Media** build is available from source and adds a local decoder for H.264 clips in supported containers. Extract its entire ZIP before opening `Harepath.exe`. The `HarepathVideo` folder must stay beside it to use the extra decoder. Long runs of similar HD clips can use an NVIDIA GPU and extra memory. To use the adapter on the CPU only, set `HAREPATH_VIDEO_CPU=1` before starting Harepath. [Build details](build.md#optional-windows-media-build) · [Earlier format limits](performance.md#media-support)

## Transfer history

Harepath checks for conflicting names before starting a copy or move. Choose **Keep both** (**K**) to add a number before the extension, or **Skip** (**S**) to leave both paths alone. **Space** toggles the choice for all remaining conflicts. **Esc** at this prompt cancels the entire batch before writing. A name that appears after the check can still cause an automatic numbered copy or a reported failure.

Use **Ctrl+J** or click **History** in the status bar. Left and right move between operations, up and down select a path. **Ctrl+C** copies the displayed report as text. **Ctrl+Shift+C** copies one item. The report includes full paths, so review it before sharing.

The last 16 operations in this window share a 4 MiB text budget. Totals cover the whole operation. Each report reserves room for changed names and problems, keeping up to 256 ordinary entries, up to 2,048 entries overall and up to 512 KiB of text. The footer indicates when details were omitted. A copied folder appears as one selected item. Transfer history and the undo stack are separate.

## File safety

Use disposable copies for your first transfers and keep backups. **Delete** opens a confirmation. Harepath requests the system trash and reports failures. There is no permanent delete command. Commands in an operating system’s own context menu or another app run outside Harepath’s undo history.

- Copy and move keep existing destinations intact. Choose a numbered sibling or skip. Rename and restore refuse collisions. Folder copies do not merge. A failed batch may have completed some items or left a partially copied directory.
- A pending pane transfer keeps its original source paths and destination choices. If a refresh changes the selection or the destination before choosing a destination, Harepath asks you to choose again. A late refresh preserves your current filter, focus and scroll position.
- For local rename, trash and pane transfers, Harepath checks the listed file type, modification time and file size again before acting. A mismatch skips the item. Review the refreshed selection and retry. This check cannot distinguish replacements with identical metadata or prevent a simultaneous change during an OS call.
- **Esc** in the list requests cancellation. A blocked operating system call may take time to return. **Ctrl+Z** attempts a guarded undo of the most recent batch in this session. Undoing a copy or creation sends the unchanged result to the trash. Undoing a move or rename checks file identity. Replaced or changed copies are left alone.
- Cross-volume moves copy first, recheck both trees, then request trash for the source. If that is unavailable, the source stays and the status bar reports it. Harepath checks identities, sizes and modification times. It does not hash every byte or guarantee preservation of ACLs, hard links and every platform-specific attribute. Use a dedicated migration tool for archival transfers.
- On a constrained Blood runtime with too few worker threads, Harepath can fall back to serial file work. A slow disk or network call can then temporarily block the interface.
- Directory copies stop at links. Recursive search skips linked directories and limits results to 25,000 matches and 150,000 directories. Linux names that cannot be represented as UTF-8 are reported and skipped during browsing. A folder copy encountering one stops.
- Windows recycling is limited to fixed local drives. Linux uses the freedesktop home trash on the same filesystem. Linux supports dragging within Harepath. For exchange with other applications use the clipboard. The **…** button and **Shift+F10** provide menus there.

## Preferences

Harepath starts with 20-point rows, Details, Vim keys and the system theme. Places and preview appear when space permits. Harepath saves pins, window size, hidden-file visibility, keyboard mode, appearance, Details columns and explicit view and sorting choices for up to 256 folders (128 KiB of paths). A saved grid preference from 0.1.1 becomes the default view. The optional [workspace](#restore-a-workspace) saves open tabs and split layouts separately. Recently closed panes, transfer reports, browsing history, saved selections, undo data and search queries stay in memory.

| Platform | Settings file |
| --- | --- |
| Windows | `%LOCALAPPDATA%\Harepath\settings.json` |
| Linux | `$XDG_CONFIG_HOME/Harepath/settings.json` or `~/.config/Harepath/settings.json` |
| macOS | `~/Library/Application Support/Harepath/settings.json` |

Start with `Harepath.exe --no-settings` on Windows or `harepath --no-settings` on Linux to browse without reading or writing preferences, a workspace or Harepath’s disk cache. Close Harepath and move the settings and workspace files aside to reset both. A damaged or unrecognized file is left untouched.
