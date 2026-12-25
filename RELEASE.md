## Vena 0.4.0

This release adds per-folder sorting, **Open terminal here**, tab and pane recovery, and a transfer report that stays available after you change folders.

- **Recognize long filenames.** Details and List keep the start, ending and extension visible. Recursive search sorts by filename and shows **Location** separately. **Alt+Enter** reveals a result in its folder.
- **Remember folder layouts.** Views and sort order are saved together. Set Downloads to newest first and leave your projects sorted by name. Existing 0.3 preferences carry forward.
- **Return to your work.** Click the tab counter or press **Ctrl+Shift+A** to search tabs by folder or path. **Ctrl+Shift+T** reopens the last closed tab or pane.
- **Open a terminal.** Press **Ctrl+Alt+T** for the focused folder, or use the context menu on a folder, breadcrumb, drive or file. On macOS use **Command+Option+T**.
- **Review a batch.** On conflicts, keep both or skip, individually or for all remaining names. **Ctrl+J** shows results, renamed copies, skipped paths, errors and undo attempts. **Ctrl+C** copies the report.

[Watch the walkthroughs](https://github.com/Mohatje/vena/tree/v0.4.0#work-in-two-places) · [Keyboard reference](https://github.com/Mohatje/vena/blob/v0.4.0/docs/shortcuts.md) · [File safety](https://github.com/Mohatje/vena/blob/v0.4.0/docs/guide.md#file-safety)

### Install

- **Windows x64** · [Install for this user](https://github.com/Mohatje/vena/releases/download/v0.4.0/Vena-windows-x64.msi) or extract the [portable ZIP](https://github.com/Mohatje/vena/releases/download/v0.4.0/Vena-windows-x64.zip) and open `Vena.exe`. Requires AVX2, Direct3D 12 and the Microsoft Visual C++ x64 runtime. Both the installer and the app are unsigned.
- **Ubuntu 24.04 x64** · Download the [Debian package](https://github.com/Mohatje/vena/releases/download/v0.4.0/Vena-linux-x64.deb) and run `sudo apt install ./Vena-linux-x64.deb`. To use the [portable tarball](https://github.com/Mohatje/vena/releases/download/v0.4.0/Vena-linux-x64.tar.gz), extract it and start `Vena/vena`. Requires x86-64-v3 and Vulkan.
- **macOS 15+ on Apple silicon** · Extract the [app ZIP](https://github.com/Mohatje/vena/releases/download/v0.4.0/Vena-macos-arm64.zip) and move Vena.app to Applications. This is an ad-hoc signed build without Developer ID or notarization. Gatekeeper may block it.

### Upgrading

Close Vena windows before installing. The Windows MSI keeps your preferences and an existing Win+E opt-in. On a new install the shortcut is off. Press **Ctrl+comma** to enable it, or use **Restore File Explorer** in the tray to turn it off.

Vena’s original code is now licensed under [MIT](https://github.com/Mohatje/vena/blob/v0.4.0/LICENSE). [Third-party notices](https://github.com/Mohatje/vena/blob/v0.4.0/notices/README.md) ship with the packages. Earlier releases keep their original license.
