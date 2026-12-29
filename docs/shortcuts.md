# Harepath keyboard reference

Press the keys in sequence for commands with spaces, such as **g d**. A plus sign means hold the keys together. On macOS, use Command for the primary modifier where the desktop allows it.

Vim keys are on by default. Press **;** and then **g** to jump to the next name beginning with G. Press **Enter** to open it. Only one letter goes to the jump, so **; j** selects a J name and the next **j** moves down. Repeat **; g** to cycle through G names. Press **Esc** to cancel a pending jump.

Press **F8** or click **Vim keys** in the status bar to switch to type-to-select. The setting persists. In this mode, ordinary letters select a name directly, a repeated initial cycles through matches, and a quickly typed prefix narrows the jump. **Backspace** edits a live prefix. A pause of 1.25 seconds ends it. For commands bound to plain letters use their modified shortcuts or **Ctrl+P**.

## Mac shortcuts

Use the **File**, **Edit**, **View** and **Go** menus for common actions. Right-click or Control-click a file, an empty area, a sidebar folder or a breadcrumb for its own menu.

| Keys | Action |
| --- | --- |
| ⌘, | Open Settings, including optional [Full Disk Access](guide.md#mac-folder-access) |
| ⌘O, ⌘↓ or Return | Open the selected item |
| ⌘↑ | Go to the enclosing folder |
| ⌘L | Edit the path. ⇧⌘G also works when there’s no active name match. |
| ⌥⌘R | Show the selection in Finder |
| ⇧⌘P / ⇧⌘. | Toggle Preview / hidden items. ⌘H hides Harepath. |
| ⌘C, then ⌘V or ⌥⌘V | Copy items, then paste a copy or move the originals here |
| ⌥⌘C | Copy paths |
| ⌘Delete | Ask to move selected items to the Trash |
| Control+Tab / Control+Shift+Tab | Next / previous tab. ⇧⌘] and ⇧⌘[ also work. |
| ⌘W / ⇧⌘W | Close the focused split or tab / close the window |

## Navigate

| Keys | Action |
| --- | --- |
| j / k, ↓ / ↑ | Move down or up. j and k keep marks. Arrows start a fresh selection. |
| h / l, ← / → | In Details, parent / open. In Tiles, List and Gallery, one cell left / right. |
| Backspace, Alt+↑ | Go to the parent folder in any view |
| Enter | Open the current folder or launch the current file in its default application |
| Alt+← / Alt+→ | Back / forward, with selection and filter |
| Home, g g / End, G | First / last item |
| 12j, 5k, 27G | Move 12 rows down, 5 up, or jump to item 27 |
| Page Up / Page Down | Move by a screen |
| Ctrl+E, g f | Switch folders. Type part of a name or parent, then choose with ↑ / ↓. |
| Enter in the folder switcher | Focus an open pane for this folder if possible, otherwise open here |
| Shift+Enter / Ctrl+Enter in the switcher | Open here / in a new tab |
| Ctrl+L, F6, Alt+D (Windows and Linux) | Edit the path. Tab completes, Shift+Tab cycles backward. |
| Ctrl+Alt+T or Ctrl+backtick | Open a terminal in the focused folder. On macOS use Command+Option+T. |
| g h / g d / g e | Home / Downloads / Desktop |
| Ctrl+Shift+B, g 1 through g 9 | Pin or unpin the current folder, jump to a pin |
| F5, Ctrl+R | Read the current folder again |

Entering a filename with **Ctrl+L** selects it in its folder. A directly addressed hidden file becomes visible in that pane without changing the general hidden-file preference. Paste a quoted path or start with `%USERPROFILE%` on Windows or `$HOME` on Unix. When opening fails, type over the selected last part and retry. [Paths and the folder switcher](guide.md#switch-folders)

## Find names

| Keys | Action |
| --- | --- |
| ; then one character | Jump by initial. Matching ignores case, starts after the cursor and wraps. |
| / then text | Highlight matching names in place as you type. All rows and marks stay visible. |
| ↑ / ↓ while finding | Visit the previous or next match |
| Enter while finding | Keep the highlights. A second Enter opens the focused item. An empty query repeats the previous find. |
| Ctrl+Enter while finding, Ctrl+Shift+M after accepting | Add all matches to the selection |
| n / N | Next / previous highlighted name. Counts work, including **3n**. You can also use **Ctrl+G** and **Ctrl+Shift+G**. |
| Esc | Cancel the current find and restore the previous cursor. After accepting, clear the highlights. |
| f or Ctrl+Shift+F | Filter the list to matching rows. Use ↑ / ↓ to choose, Enter to open, Tab to keep the filter or Esc to undo your edit. |
| Ctrl+F or s | Search filenames below the current folder. All space-separated words must match. A term like `*.md` matches the suffix. |
| Alt+Enter | Show a result in its containing folder |

For example, type **/report**, press **Enter**, then use **n** and **N** to move between reports without losing sight of neighboring files. The status bar shows your position among the matches and has buttons to step or clear. Each pane keeps its own highlights. Sorting and refreshing rebuild the matches in display order. [See the highlighted rows in Harepath](https://github.com/Mohatje/harepath/blob/main/assets/demo/workspace.png).

## View and appearance

| Keys | Action |
| --- | --- |
| Ctrl+1 / Ctrl+2 / Ctrl+3 / Ctrl+4 | Details / Tiles / Multi-column list / Large gallery |
| Ctrl+comma | Open Appearance. Choose zoom, theme, row density, sidebar, preview, keyboard behavior, [thumbnail caching](guide.md#keep-thumbnails-between-visits) and [workspace restore](guide.md#restore-a-workspace). On Windows, manage app icons and the optional Win+E tray control. |
| Ctrl+plus / Ctrl+minus / Ctrl+0 | Zoom in / out / reset. Ctrl+wheel also zooms. |
| Ctrl+Shift+comma | Edit Details columns. Also available by right-clicking a heading. |
| , n / , t / , m / , s | Sort by name / type / modified / size. Repeat to reverse. Folders stay first. |
| . or Ctrl+H | Toggle hidden entries |
| F3 | Toggle the focused pane’s preview while keeping other panes open. |
| Ctrl+B | Toggle Places |
| ?, Ctrl+P, Ctrl+K, F1 | Search commands and settings |
| Shift+F10 | Actions for the selection, or the folder if empty |
| Esc | Back out of a field, stop work, clear marks or filter, or leave search |

The view button in each path bar offers **Use default view** to clear that folder’s choice and **Make this the default** for folders without a saved choice. Harepath remembers each folder’s sort column and direction separately. **Reset folder sort** restores name order without changing the view. View and sort changes in recursive results are temporary. Density, zoom, column widths and column order apply throughout the app.

In the columns menu, use ↑ / ↓ to choose a field, **Space** or **Enter** to toggle it, ← / → to change its width, and **Shift+← / →** to change its position. You can also drag a heading or its divider. **Name** fills the available space. **Narrow** means a checked column will return when space permits. You can select Type, Modified, Size, Extension, Bytes, Attributes and Location. The attributes are directory (D), read-only (R), hidden (H), system (S), archive (A), compressed (C), link (L) and offline (O), where the platform reports them.

**F5** forces a thumbnail refresh even if an editor kept the file size and modification time. Long filenames keep both ends visible when space allows. See [media support](performance.md#media-support) for codec and size limits.

The list renders only complete rows. Places and preview make room for the list when the window narrows. The preview loads on demand after movement settles. It shows a limited text excerpt, a bounded image or video preview, or up to 96 folder entries. Scroll the preview separately. Select a child folder to enter it, or a child file to reveal it.

Recursive search sorts by filename and shows **Location** separately in Details. A dot means the folder you searched. Toggle Location in the search columns menu to hide it just in results. Search stops at 25,000 matches and queues up to 150,000 directories. It skips linked and offline folders. **F5** reruns the search. Use **Alt+Enter** on a result to return to the ordinary folder list at that file.

## Tabs and panes

| Keys | Action |
| --- | --- |
| Ctrl+T or t | New tab at the current path |
| Ctrl+Enter | Open the selected folder in a new tab |
| Ctrl+W | Close the focused pane. If unsplit, close the current tab. |
| Ctrl+Shift+W | Close the entire tab, including its splits. Closing the last tab closes this window. |
| Ctrl+Shift+T | Reopen the last closed tab or pane in this window. Repeat to go back up to 16 closures. |
| Ctrl+Shift+A | Search the open tabs by path. Use the arrows and Enter to switch. |
| [ / ], Ctrl+Shift+Tab / Ctrl+Tab | Previous / next tab |
| Alt+1 through Alt+9 | Jump to a numbered tab |
| Ctrl+D / Ctrl+Shift+D | Split right / down. Repeat on any pane, up to eight panes per tab. |
| Ctrl+Alt+arrows | Focus the neighboring pane in that direction |
| Ctrl+[ / Ctrl+] | Previous / next pane. When unsplit, navigate back / forward. |
| Tab / Shift+Tab | Next / previous pane in layout order. Cycle tabs if unsplit. |
| Ctrl+Alt+Shift+arrows | Move the nearest corresponding divider |
| Ctrl+Alt+= or Ctrl+Alt+0 | Equalize pane sizes |
| Ctrl+Shift+Enter | Zoom the active pane or restore the existing layout |
| F4 or Ctrl+\ | Create a pair or collapse a pair to the active folder. With more panes, toggle zoom. |
| Shift+F5 / Shift+F6 | Copy / move the selection to the other pane. Choose a destination if three or more panes are open. |

On macOS, **Command+D** and **Command+Shift+D** create splits. Use **Command+Option+arrows** to focus, **Command+Control+arrows** to resize and **Command+Control+=** to equalize.

Click the tab counter to see all tabs when the strip runs out of space. A reopened pane returns to its former split if the surrounding layout is intact. Otherwise it opens in another tab. Reopening refreshes the folder and leaves file marks clear.

Click the split icon for pane actions or the number beside a path to switch by folder. The focused pane has a colored border and number. Drag any divider to resize, double-click it to center or press **Esc** during the drag to restore its position. If the window is too small, the focused pane fills the area. The other panes remain available with Tab. The full layout returns when there is room.

## Change files

| Keys | Action |
| --- | --- |
| Space | Mark or unmark and advance |
| Shift+arrows, Ctrl+A | Extend the selection, select all visible rows |
| Ctrl+I | Invert the visible selection |
| Ctrl+Shift+I | Select all visible files with the same extension, or all folders from a folder |
| Ctrl+S / Ctrl+Shift+S | [Save / restore marks](guide.md#save-a-selection) for this folder or search in this window |
| Ctrl+N or a | Create an empty file |
| Ctrl+Shift+N or A | Create a folder |
| F2 or r | Rename one item. The extension stays outside the initial selection. |
| Ctrl+C / Ctrl+X / Ctrl+V | Copy / cut / paste files |
| y / x / p | Same file clipboard actions |
| Ctrl+Shift+C or Y | Copy paths as newline-separated text |
| Delete or d | Confirm moving the selection to system trash |
| Ctrl+Z or u | Attempt to undo the most recent file operation |
| Esc during a transfer | Request cancellation. Review completed items with Ctrl+J. |
| Ctrl+J | Open transfer history for this window. |

When a name is taken, choose **K** to keep both with a numbered copy or **S** to skip. **Space** toggles the choice for all remaining conflicts. **Esc** at the prompt cancels before any copies or moves start.

In [transfer history](guide.md#transfer-history), **← / →** change batches. Use **↑ / ↓** or **j / k** to select a path. **Ctrl+C** copies the report, **Ctrl+Shift+C** copies the selected item and **Esc** closes history.

Marks take precedence over the cursor for batch actions. Typing a new filter clears marks to keep hidden targets out of bulk operations. Esc in the filter field restores the previous visible selection. Clicking the × on a saved filter keeps the current marks. Toggling hidden items only drops marks that are no longer visible. Selection size counts marked files and excludes directory contents.

## Mouse

Double-click to open. Shift-click selects a range and Ctrl-click toggles individual items. Choose **Open terminal here** on a folder, pin, drive or breadcrumb to use that path, or on a file to use its parent. Click a heading to sort, a breadcrumb to jump, a tab to switch or **…** for folder actions. Ctrl-click a parent breadcrumb to open a new tab. In a text field drag to select, or Shift-click to extend. Drag the scrollbar thumb for long jumps.

Drag from whitespace, a row number, an unused part of a row or a tile edge to select a rectangle. **Ctrl+drag** toggles the items inside the rectangle. **Shift+drag** adds to the original marks. The box stays in its starting pane. Hold near the top or bottom to scroll and press **Esc** before releasing to cancel. To drag files, start on a name, icon or selected item. Add Shift after you start dragging to request a move.

On Windows, right-click a file, selection, empty area, breadcrumb, tab, preview child, sidebar folder or drive for the classic shell menu. **Shift+right-click** requests extended commands. The **Harepath** submenu contains app actions for that target. Shell extensions vary by installation. If the shell cannot supply a menu, Harepath can fall back to its own actions. Commands run directly by the shell have their own confirmation and undo behavior.

The Windows title bar shares the tab row. Drag a free area to move the window, double-click to maximize or restore, and use the standard window buttons at the right. Middle-click a folder for a new tab or a tab to close it. Mouse side buttons navigate history. Drag into a folder or the other pane to copy. Hold Shift while dropping to request a move. An external destination controls its own drop behavior.
