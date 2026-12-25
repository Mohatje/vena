## Vena 0.2.0

Vena is a compact graphical file explorer built in Blood. This release adds Vim-style find, per-folder views and a single title bar on Windows. Vena leaves file associations alone. There is no updater or background index, and the app needs no account.

### Install

- **Windows x64** · [Install for this user](https://github.com/Mohatje/vena/releases/download/v0.2.0/Vena-windows-x64.msi) or extract the [portable ZIP](https://github.com/Mohatje/vena/releases/download/v0.2.0/Vena-windows-x64.zip) and open `Vena.exe`. Requires AVX2, Direct3D 12 and the Microsoft Visual C++ x64 runtime. Both the installer and the app are unsigned.
- **Ubuntu 24.04 x64** · Download the [Debian package](https://github.com/Mohatje/vena/releases/download/v0.2.0/Vena-linux-x64.deb) and run `sudo apt install ./Vena-linux-x64.deb`. To use the [portable tarball](https://github.com/Mohatje/vena/releases/download/v0.2.0/Vena-linux-x64.tar.gz), extract it and start `Vena/vena`. Requires x86-64-v3 and Vulkan.
- **macOS 15+ on Apple silicon** · Extract the [app ZIP](https://github.com/Mohatje/vena/releases/download/v0.2.0/Vena-macos-arm64.zip) and move Vena.app to Applications. This is an ad-hoc signed build without Developer ID or notarization. Gatekeeper may block it.

Press **?** for shortcuts, **Ctrl+L** for a path, **Ctrl+2** for thumbnails and **F4** for a second pane. Use `--no-settings` to try the defaults without changing your preferences. For a first trial, use disposable copies for transfers. Read the [installation and file safety notes](https://github.com/Mohatje/vena/blob/v0.2.0/README.md) before relying on undo.

### Navigation and appearance

- **Vim keys** are on by default. Press `;` and then `g` to jump to the next name beginning with G. **Enter** opens it. Repeat `;g` to cycle. **F8** switches to direct typing and saves your choice.
- **/** [highlights names in place](https://github.com/Mohatje/vena/blob/v0.2.0/assets/find.png) as you type. Press **Enter** to keep the highlights, **n** or **N** to move between them, and **Esc** to clear. **f** narrows the list. **Ctrl+F** searches subfolders.
- **Ctrl+1** through **Ctrl+4** switch between Details, Tiles, List and Gallery. Each folder remembers its view. In grid views **h/j/k/l** move like the arrow keys. Right-click a Details heading to choose columns. Drag to resize or reorder.
- **Ctrl+comma** opens Appearance. Adjust zoom with **Ctrl+wheel** and reset with **Ctrl+0**. Change row density, theme, preview and sidebar settings.
- Windows now has one combined title and tab strip. Right-click an item, empty space, a drive or a pinned folder for the classic shell menu with a Vena submenu. Visible applications and shortcuts can show their own icons.

[Keyboard and mouse reference](https://github.com/Mohatje/vena/blob/v0.2.0/docs/shortcuts.md) · [Settings and upgrade notes](https://github.com/Mohatje/vena/blob/v0.2.0/README.md#preferences)

### Performance changes

- File changes in watched folders wake the window. Bursts of edits share a refresh.
- Large folders keep a natural name order and sort other columns using a small index. Clean, watched folders can reopen without another scan. **F5** always reads the directory again.
- The grid matches the display scale and prepares upcoming tiles as you scroll or page through a folder. Slow video clips get a head start at the incoming edge. Windows reads decoded H.264 frames directly when possible and limits concurrent work by frame size.
- Recursive search and small file copies can share work across cores. File creation still refuses to replace an existing destination.

### Windows measurements

Median times on one Ryzen 7 7800X3D PC with an RTX 3090 and a local NVMe drive. Each pair alternates execution order. Windows could reuse cached file data. The 67-action and external edit tests use instrumented builds. Other rows use the application executables.

| Task | 0.1.1 | 0.2.0 | Speedup |
| --- | ---: | ---: | ---: |
| Open a folder with 100,000 files | 62.1 ms | 29.5 ms | 2.11× |
| 67 actions with a rendered result after each | 752 ms | 135 ms | 5.55× |
| Reverse name order in a 100,000-entry folder | 67 ms | 1.61 ms | 41.58× |
| Show an external edit in a 1,000-entry folder | 195 ms | 5.79 ms | 33.76× |
| Show an external edit in a 50,000-entry folder | 216 ms | 14.8 ms | 14.62× |
| Display 675 photo and video thumbnails at 4K | 539 ms | 248 ms | 2.17× |
| Render every page of 50,000 mixed files | 43.1 s | 22.2 s | 1.94× |
| Render every page of 20,000 HD video clips | 37 s | 13.2 s | 2.81× |
| Render every page of 1,000 UHD video clips | 11.2 s | 5.9 s | 1.88× |

Some individual commands exceeded 10×. The full 67-action sequence improved by 5.55×. The 48-tile mixed grid finished sooner after scrolling in 39 of 40 pairs across two runs. Frame p95 during scrolling went from 6.15 ms to 5.77 ms in the first comparison and from 3.09 ms to 3.75 ms in the repeat. UHD video uses more memory during decoding. Fast scrolling can still outrun the decoders.

[Full results and limits](https://github.com/Mohatje/vena/blob/v0.2.0/docs/performance.md) · [Offline report and raw data](https://github.com/Mohatje/vena/releases/download/v0.2.0/Vena-benchmarks.zip) · [SHA-256 checksums](https://github.com/Mohatje/vena/releases/download/v0.2.0/SHA256SUMS.txt) · [Source](https://github.com/Mohatje/vena/releases/download/v0.2.0/Vena-source.zip) · [0BSD](https://github.com/Mohatje/vena/blob/v0.2.0/LICENSE) · [Third-party notices](https://github.com/Mohatje/vena/blob/v0.2.0/notices/README.md)
