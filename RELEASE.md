## Vena 0.6.2

This release focuses on Mac. Vena now measures the red, yellow and green window buttons and keeps the sidebar toggle and first tab clear of them, including when you resize the window or change zoom.

- **Menus** · Find file actions under File, Edit, View and Go. Right-click or Control-click a file, folder or sidebar location for its native context menu.
- **Keyboard** · Open with **⌘O**, toggle the preview with **⇧⌘P** and switch tabs with **Control+Tab**. After copying files, **⌘V** pastes a copy and **⌥⌘V** moves the originals.
- **Trackpad** · Precise scrolling follows the distance you move and the height of the rows. Context clicks and drops use the current zoom.

### Mac folder permissions

Vena can ask for individual folders when you browse or preview them. If you prefer broader access, **Vena → Settings… → Full Disk Access…** opens System Settings. You control the switch. Read [what that permission includes](https://github.com/Mohatje/vena/blob/v0.6.2/docs/guide.md#mac-folder-access) before enabling it.

[Watch the walkthroughs](https://github.com/Mohatje/vena/tree/v0.6.2#work-in-two-places) · [Keyboard reference](https://github.com/Mohatje/vena/blob/v0.6.2/docs/shortcuts.md) · [File safety](https://github.com/Mohatje/vena/blob/v0.6.2/docs/guide.md#file-safety)

### Install

- **Windows x64** · [Install for this user](https://github.com/Mohatje/vena/releases/download/v0.6.2/Vena-windows-x64.msi) or extract the [portable ZIP](https://github.com/Mohatje/vena/releases/download/v0.6.2/Vena-windows-x64.zip) and open `Vena.exe`. Requires AVX2, Direct3D 12 and the Microsoft Visual C++ x64 runtime. Both the installer and the app are unsigned.
- **Ubuntu 24.04 x64** · Download the [Debian package](https://github.com/Mohatje/vena/releases/download/v0.6.2/Vena-linux-x64.deb) and run `sudo apt install ./Vena-linux-x64.deb`. To use the [portable tarball](https://github.com/Mohatje/vena/releases/download/v0.6.2/Vena-linux-x64.tar.gz), extract it and start `Vena/vena`. Requires x86-64-v3 and Vulkan.
- **macOS 15+ on Apple silicon** · Extract the [app ZIP](https://github.com/Mohatje/vena/releases/download/v0.6.2/Vena-macos-arm64.zip) and move Vena.app to Applications. This is an ad-hoc signed build without Developer ID or notarization. Gatekeeper may block it.

### Upgrading

Close Vena windows before installing. The Windows MSI keeps your preferences and an existing Win+E opt-in. On a new install the shortcut is off. Press **Ctrl+comma** to enable it, or use **Restore File Explorer** in the tray to turn it off.

Vena’s original code is licensed under [MIT](https://github.com/Mohatje/vena/blob/v0.6.2/LICENSE). [Third-party notices](https://github.com/Mohatje/vena/blob/v0.6.2/notices/README.md) ship with the packages. Earlier releases keep their original license.
