## Vena 0.6.1

Vena now saves thumbnails as you browse Tiles and Gallery. Reopen a folder after quitting and Vena can reuse the previews it already drew. There’s no background scan.

**Upgrading from 0.6.0?** Vena keeps your saved setting. That version could save “off” even if you never touched the switch. Check **Ctrl+comma → Cache thumbnails on disk** to turn it on. New profiles and older settings files without a cache preference start with it on.

- **Limit** · Vena uses up to 1 GiB across folders. It creates the cache on demand.
- **Privacy** · The previews are unencrypted and can outlive the originals. Turn off **Cache thumbnails on disk** for memory-only browsing and to clear saved previews. Resizing an older window now respects the saved choice.
- **Clear once** · **Ctrl+P → Clear saved thumbnails** empties the cache without changing your preference. [Storage locations and controls](https://github.com/Mohatje/vena/blob/v0.6.1/docs/guide.md#keep-thumbnails-between-visits)

Use **Command** in place of **Ctrl** on macOS, including **Command+L** for the path.

[Watch the walkthroughs](https://github.com/Mohatje/vena/tree/v0.6.1#work-in-two-places) · [Keyboard reference](https://github.com/Mohatje/vena/blob/v0.6.1/docs/shortcuts.md) · [File safety](https://github.com/Mohatje/vena/blob/v0.6.1/docs/guide.md#file-safety)

### Install

- **Windows x64** · [Install for this user](https://github.com/Mohatje/vena/releases/download/v0.6.1/Vena-windows-x64.msi) or extract the [portable ZIP](https://github.com/Mohatje/vena/releases/download/v0.6.1/Vena-windows-x64.zip) and open `Vena.exe`. Requires AVX2, Direct3D 12 and the Microsoft Visual C++ x64 runtime. Both the installer and the app are unsigned.
- **Ubuntu 24.04 x64** · Download the [Debian package](https://github.com/Mohatje/vena/releases/download/v0.6.1/Vena-linux-x64.deb) and run `sudo apt install ./Vena-linux-x64.deb`. To use the [portable tarball](https://github.com/Mohatje/vena/releases/download/v0.6.1/Vena-linux-x64.tar.gz), extract it and start `Vena/vena`. Requires x86-64-v3 and Vulkan.
- **macOS 15+ on Apple silicon** · Extract the [app ZIP](https://github.com/Mohatje/vena/releases/download/v0.6.1/Vena-macos-arm64.zip) and move Vena.app to Applications. This is an ad-hoc signed build without Developer ID or notarization. Gatekeeper may block it.

### Upgrading

Close Vena windows before installing. The Windows MSI keeps your preferences and an existing Win+E opt-in. On a new install the shortcut is off. Press **Ctrl+comma** to enable it, or use **Restore File Explorer** in the tray to turn it off.

Vena’s original code is licensed under [MIT](https://github.com/Mohatje/vena/blob/v0.6.1/LICENSE). [Third-party notices](https://github.com/Mohatje/vena/blob/v0.6.1/notices/README.md) ship with the packages. Earlier releases keep their original license.
