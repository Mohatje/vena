## Vena 0.3.1

**Upgrade from 0.3.0 before your next transfer.** A refresh arriving while a menu was open could cause an action to apply to the entry that took the previous item's place. Vena now checks the original selection and destination before committing a pane transfer. Reopen the menu if either has changed.

- F5 keeps a filter, focus or scroll adjustment made while the directory was loading. Cancelling a filter restores surviving marks. Clearing a saved filter leaves active transfers alone.
- Tab and Shift+Tab cycle pane choices. Closing a tab refreshes the tab revealed underneath. Esc can leave a search copied to a new split.
- Folders with only hidden items offer to show them. Folder previews count up to 96 visible children, with a bound on hidden entries scanned.

This release includes the nested panes, drag selection, live window resizing, caption hover fixes and optional Win+E support introduced in 0.3.0.

### Install

- **Windows x64** · [Install for this user](https://github.com/Mohatje/vena/releases/download/v0.3.1/Vena-windows-x64.msi) or extract the [portable ZIP](https://github.com/Mohatje/vena/releases/download/v0.3.1/Vena-windows-x64.zip) and open `Vena.exe`. Requires AVX2, Direct3D 12 and the Microsoft Visual C++ x64 runtime. Both the installer and the app are unsigned.
- **Ubuntu 24.04 x64** · Download the [Debian package](https://github.com/Mohatje/vena/releases/download/v0.3.1/Vena-linux-x64.deb) and run `sudo apt install ./Vena-linux-x64.deb`. To use the [portable tarball](https://github.com/Mohatje/vena/releases/download/v0.3.1/Vena-linux-x64.tar.gz), extract it and start `Vena/vena`. Requires x86-64-v3 and Vulkan.
- **macOS 15+ on Apple silicon** · Extract the [app ZIP](https://github.com/Mohatje/vena/releases/download/v0.3.1/Vena-macos-arm64.zip) and move Vena.app to Applications. This is an ad-hoc signed build without Developer ID or notarization. Gatekeeper may block it.

### Work across folders

- **Ctrl+D** splits right. **Ctrl+Shift+D** splits down. Split any active pane up to eight panes per tab. Click the split button for a menu or click a pane number to jump to a folder.
- **Ctrl+Alt+arrows** move focus. Add **Shift** to move a divider. Drag a divider with the mouse or double-click to center it. **Ctrl+Alt+=** equalizes the layout.
- **Ctrl+Shift+Enter** zooms the active pane and restores the layout. **Ctrl+W** closes that pane. **Ctrl+Shift+W** closes the tab. **Ctrl+Shift+B** now pins a folder.
- On macOS, use **Command** for Ctrl and **Option** for Alt. **Command+Control+arrows** resize and **Command+Control+=** equalizes the layout.
- **Shift+F5** copies to another pane and **Shift+F6** moves. With three or more panes, choose the destination by folder. **F3** keeps the split while showing a preview when space permits.

### Select with the mouse

Drag from empty space, a row number, unused row space or a tile edge. Hold **Shift** to add items or **Ctrl** to toggle them. Keep dragging near the top or bottom to scroll. **Esc** restores the original selection. Drag the icon or filename for a file transfer.

### Optional Win+E

In **Appearance** (**Ctrl+comma**), turn on **Use Win+E for Vena**. A small tray process handles the shortcut and starts again when you sign in. To return to File Explorer, clear the option or right-click Vena’s tray icon and choose **Restore File Explorer**. Disable it before moving a portable copy. Installation alone leaves Win+E and file associations unchanged.

[Keyboard and mouse reference](https://github.com/Mohatje/vena/blob/v0.3.1/docs/shortcuts.md) · [File safety and settings](https://github.com/Mohatje/vena/blob/v0.3.1/README.md) · [SHA-256 checksums](https://github.com/Mohatje/vena/releases/download/v0.3.1/SHA256SUMS.txt) · [Source](https://github.com/Mohatje/vena/releases/download/v0.3.1/Vena-source.zip) · [0BSD](https://github.com/Mohatje/vena/blob/v0.3.1/LICENSE) · [Third-party notices](https://github.com/Mohatje/vena/blob/v0.3.1/notices/README.md)
