## Vena 0.5.0

Press **Ctrl+E** and type a few letters of a folder name. Vena searches recent visits in this window, pins, Places and open panes. **Enter** focuses an existing pane if possible. **Shift+Enter** opens here and **Ctrl+Enter** opens a new tab. No background index is required.

- **Edit a path.** Breadcrumbs use the available width. Press **Ctrl+L** or **Alt+D** on Windows and Linux. Try `%USERPROFILE%\Downloads` on Windows or `$HOME/Downloads` on Linux and macOS. Selection tracks the glyphs as you zoom, drag or Shift-click. A mistyped path stays editable with the last component selected.
- **Select a batch.** Type `/light` and press **Ctrl+Enter** to add all matches. **Ctrl+I** inverts the selection. **Ctrl+Shift+I** selects files with the same extension, or all folders when the cursor is on a folder. **Ctrl+S** saves a selection for this folder in the current window. **Ctrl+Shift+S** restores it after a detour.
- **Reopen your workspace.** Enable **Restore workspace on launch** in **Ctrl+comma**. Vena remembers folders, active tabs and panes, split sizes and pane zoom. Other tabs load on demand. This is off by default. Turning it off clears the saved layout.
- **Browse large folders.** Sorting skips shared filename prefixes. On Windows, grids with at least 48 slots can upload several complete thumbnail rows together. A full pass through our 50,000-file library took 24.29 seconds on Windows, down from 32.37 seconds in 0.4.0 (medians of three runs). The dense 4K test still missed its frame budget and used more memory. [Measurements and limitations](https://github.com/Mohatje/vena/blob/v0.5.0/docs/validation.md)

Use **Command** in place of **Ctrl** on macOS, including **Command+L** for the path.

[Watch the walkthroughs](https://github.com/Mohatje/vena/tree/v0.5.0#work-in-two-places) · [Keyboard reference](https://github.com/Mohatje/vena/blob/v0.5.0/docs/shortcuts.md) · [File safety](https://github.com/Mohatje/vena/blob/v0.5.0/docs/guide.md#file-safety)

### Install

- **Windows x64** · [Install for this user](https://github.com/Mohatje/vena/releases/download/v0.5.0/Vena-windows-x64.msi) or extract the [portable ZIP](https://github.com/Mohatje/vena/releases/download/v0.5.0/Vena-windows-x64.zip) and open `Vena.exe`. Requires AVX2, Direct3D 12 and the Microsoft Visual C++ x64 runtime. Both the installer and the app are unsigned.
- **Ubuntu 24.04 x64** · Download the [Debian package](https://github.com/Mohatje/vena/releases/download/v0.5.0/Vena-linux-x64.deb) and run `sudo apt install ./Vena-linux-x64.deb`. To use the [portable tarball](https://github.com/Mohatje/vena/releases/download/v0.5.0/Vena-linux-x64.tar.gz), extract it and start `Vena/vena`. Requires x86-64-v3 and Vulkan.
- **macOS 15+ on Apple silicon** · Extract the [app ZIP](https://github.com/Mohatje/vena/releases/download/v0.5.0/Vena-macos-arm64.zip) and move Vena.app to Applications. This is an ad-hoc signed build without Developer ID or notarization. Gatekeeper may block it.

### Upgrading

Close Vena windows before installing. The Windows MSI keeps your preferences and an existing Win+E opt-in. On a new install the shortcut is off. Press **Ctrl+comma** to enable it, or use **Restore File Explorer** in the tray to turn it off.

Vena’s original code is licensed under [MIT](https://github.com/Mohatje/vena/blob/v0.5.0/LICENSE). [Third-party notices](https://github.com/Mohatje/vena/blob/v0.5.0/notices/README.md) ship with the packages. Earlier releases keep their original license.
