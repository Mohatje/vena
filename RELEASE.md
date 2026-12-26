## Vena 0.6.0

This release speeds up browsing large photo folders, repeating searches and copying trees of small files. Your existing settings still work.

- **Open a gallery.** Press **Ctrl+2** for Tiles or **Ctrl+4** for Gallery. Vena loads visible pictures first and reads ahead as you page. It can use embedded camera previews for JPEGs and supported RAW files.
- **Keep previews between visits.** In **Ctrl+comma**, turn on **Cache thumbnails on disk**. The cache is off by default. It can hold up to 1 GiB of recognizable images, including previews of files you later delete. Use **Ctrl+P → Clear saved thumbnails** to empty it. [Storage and privacy](https://github.com/Mohatje/vena/blob/v0.6.0/docs/guide.md#keep-thumbnails-between-visits)
- **Search again.** Press **Ctrl+F** and try another name or extension. On Windows, Vena can reuse a complete search for up to 20 seconds while it watches the tree for changes. **F5** requests a fresh listing.
- **Copy folders.** Vena can copy small files from different branches in parallel. It still checks for conflicts at each destination.

In a Windows 11 test during development, build `1daf087` generated and drew all 50,000 thumbnails in **6.11 seconds**, down from **19.49 seconds** in 0.5.0. Those are medians of six visits per build on one PC with a warm OS file cache and saved thumbnails off. The first full screen arrived sooner, though the first individual image took a little longer in the smaller window. [Timings, tradeoffs and raw data](https://github.com/Mohatje/vena/blob/v0.6.0/docs/preview.md#what-the-timer-measured)

Use **Command** in place of **Ctrl** on macOS, including **Command+L** for the path.

[Watch the walkthroughs](https://github.com/Mohatje/vena/tree/v0.6.0#work-in-two-places) · [Keyboard reference](https://github.com/Mohatje/vena/blob/v0.6.0/docs/shortcuts.md) · [File safety](https://github.com/Mohatje/vena/blob/v0.6.0/docs/guide.md#file-safety)

### Install

- **Windows x64** · [Install for this user](https://github.com/Mohatje/vena/releases/download/v0.6.0/Vena-windows-x64.msi) or extract the [portable ZIP](https://github.com/Mohatje/vena/releases/download/v0.6.0/Vena-windows-x64.zip) and open `Vena.exe`. Requires AVX2, Direct3D 12 and the Microsoft Visual C++ x64 runtime. Both the installer and the app are unsigned.
- **Ubuntu 24.04 x64** · Download the [Debian package](https://github.com/Mohatje/vena/releases/download/v0.6.0/Vena-linux-x64.deb) and run `sudo apt install ./Vena-linux-x64.deb`. To use the [portable tarball](https://github.com/Mohatje/vena/releases/download/v0.6.0/Vena-linux-x64.tar.gz), extract it and start `Vena/vena`. Requires x86-64-v3 and Vulkan.
- **macOS 15+ on Apple silicon** · Extract the [app ZIP](https://github.com/Mohatje/vena/releases/download/v0.6.0/Vena-macos-arm64.zip) and move Vena.app to Applications. This is an ad-hoc signed build without Developer ID or notarization. Gatekeeper may block it.

### Upgrading

Close Vena windows before installing. The Windows MSI keeps your preferences and an existing Win+E opt-in. On a new install the shortcut is off. Press **Ctrl+comma** to enable it, or use **Restore File Explorer** in the tray to turn it off.

Vena’s original code is licensed under [MIT](https://github.com/Mohatje/vena/blob/v0.6.0/LICENSE). [Third-party notices](https://github.com/Mohatje/vena/blob/v0.6.0/notices/README.md) ship with the packages. Earlier releases keep their original license.
