# Vena keyboard reference

Press the keys in sequence for commands with spaces, such as **g d**. A plus sign means hold the keys together. On macOS, use Command for the primary modifier where the desktop allows it.

## Navigate

| Keys | Action |
| --- | --- |
| j / k, ↓ / ↑ | Move down or up. j and k keep marks. Arrows start a fresh selection. |
| h, Backspace, Alt+↑ | Go to the parent folder |
| l, Enter | Open the folder or launch the file in its default application |
| ← / → | Parent / open in details, adjacent tile in grid |
| Alt+← / Alt+→ | Back / forward, with selection and filter |
| Home, g g / End, G | First / last item |
| 12j, 5k, 27G | Move 12 rows down, 5 up, or jump to item 27 |
| Page Up / Page Down | Move by a screen |
| Ctrl+L, F6 | Edit the path. Tab completes, Shift+Tab cycles backward. |
| g h / g d / g e | Home / Downloads / Desktop |
| Ctrl+D, g 1 through g 9 | Pin or unpin the current folder, jump to a pin |
| F5, Ctrl+R | Read the current folder again |

Entering a filename with **Ctrl+L** selects it in its folder. A directly addressed hidden file becomes visible in that pane without changing the general hidden-file preference. You can paste a quoted path from Windows.

## Find and arrange

| Keys | Action |
| --- | --- |
| / or f | Filter visible names in memory. Up and Down choose a result. Enter opens it. Tab keeps the filter and returns focus to the list. Esc cancels edits. |
| Ctrl+F or s | Search filenames below the current folder. Space-separated words must all match. An extension term like `*.md` matches the suffix. |
| Alt+Enter | Show the current result in its containing folder |
| . or Ctrl+H | Toggle hidden entries |
| , n / , t / , m / , s | Sort by name / type / modified / size. Repeat to reverse. Folders stay first. |
| Ctrl+1 / Ctrl+2 | Details / thumbnail grid |
| F3 | Toggle the preview. From split view, keep the active side and show its preview. |
| Ctrl+B | Toggle places |
| ?, Ctrl+P, Ctrl+K, F1 | Search commands and settings |
| Shift+F10 | Actions for the selection, or the folder if empty |
| Esc | Back out of a field, stop work, clear marks or filter, or leave search |

In the grid, use the four arrow keys to select adjacent tiles. **F3** expands or hides the inspector, and **F5** forces a thumbnail refresh even if an editor kept the file size and modification time. Long tile names keep both ends visible. The preview header and status bar show the selected name and path. See [media support](media.md) for codec and size limits.

The list renders only complete rows. Places and preview make room for the list when the window narrows. The preview loads on demand after movement settles. It shows a limited text excerpt, a bounded image or video preview, or up to 96 folder entries. Scroll the preview separately. Select a child folder to enter it, or a child file to reveal it.

Search stops at 25,000 matches and queues up to 150,000 directories. It skips linked and offline folders. **F5** reruns the search. Use **Alt+Enter** on a result to return to the ordinary folder list at that file.

## Tabs and panes

| Keys | Action |
| --- | --- |
| Ctrl+T or t | New tab at the current path |
| Ctrl+Enter | Open the selected folder in a new tab |
| Ctrl+W | Close the current tab. The last tab closes the app. |
| [ / ], Ctrl+Shift+Tab / Ctrl+Tab | Previous / next tab |
| Alt+1 through Alt+9 | Jump to a numbered tab |
| F4 or Ctrl+\ | Toggle split. Closing the split keeps the active side. |
| Tab | Switch panes, or advance to the next tab when unsplit |
| Shift+F5 / Shift+F6 | Copy / move the selection into the other pane |

## Change files

| Keys | Action |
| --- | --- |
| Space | Mark or unmark and advance |
| Shift+arrows, Ctrl+A | Extend the selection, select all visible rows |
| Ctrl+N or a | Create an empty file |
| Ctrl+Shift+N or A | Create a folder |
| F2 or r | Rename one item. The extension stays outside the initial selection. |
| Ctrl+C / Ctrl+X / Ctrl+V | Copy / cut / paste files |
| y / x / p | Same file clipboard actions |
| Ctrl+Shift+C or Y | Copy paths as newline-separated text |
| Delete or d | Confirm moving the selection to system trash |
| Ctrl+Z or u | Attempt to undo the most recent file operation |
| Esc during a transfer | Request cancellation. Review completed items in the status bar. |

Marks take precedence over the cursor for batch actions. Changing a filter clears marks to keep hidden targets out of bulk operations. Selection size counts marked files and excludes directory contents.

## Mouse

Double-click to open. Shift-click selects a range and Ctrl-click toggles individual items. Click a column to sort, a breadcrumb to jump, a tab to switch or **…** for folder actions. Drag the scrollbar thumb for long jumps.

On Windows, right-click for actions, then choose **Windows menu…** for shell extensions. The middle button opens folders in new tabs or closes a tab. Mouse side buttons navigate history. Drag into a folder or the other pane to copy. Hold Shift while dropping to request a move. An external destination controls its own drop behavior.
