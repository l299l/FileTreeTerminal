# File Tree — Konsole plugin

A dock panel for Konsole showing a folder tree that follows the active tab's working directory.

## Install

```bash
./install.sh
```

Then restart Konsole, enable **File Tree** in *Settings → Configure Konsole → Plugins*, and toggle it with
**Ctrl+Shift+F3** (or *Plugins → Show File Tree*).

## Usage

- Double-click a folder: `cd` into it (or just browse, if a program is running in the terminal)
- Double-click a file: open with the default application
- Drag an item into the terminal: pastes its path
- Right-click: cd here, show as root, open in file manager, insert path, copy path
- Toolbar: parent folder, home, jump to terminal folder, follow terminal, show hidden files, sort menu
- **Search** (Ctrl+F in the panel): finds names in all subfolders of the shown folder; results appear in a list
  (double-click to open / cd, right-click → *Show in Tree*). Up to 2000 results.
- **Filter**: shows only files matching any pattern; folders stay visible.
  `*.cpp` = wildcard, `.md` = extension, `readme` = part of the name. Search results honour the filter too.
- **Sort**: Name, Extension, Size or Modified Date, ascending/descending; folders always stay on top.
- Esc clears the search/filter field, ↓ moves focus to the list.

## Tab split view

Right-click a tab in Konsole:

- **Split Left/Right With ▸** / **Split Top/Bottom With ▸** list your other tabs (the one you were
  working in first). Picking one moves that tab's terminal next to the right-clicked tab's terminal, so two
  running sessions sit side by side; the emptied tab closes. If the picked tab was itself split, only its
  focused terminal moves.
- **New Terminal** at the bottom of each submenu splits the right-clicked tab with a fresh shell.

## How it builds

Konsole does not ship plugin headers, so the build uses the Konsole source tree (cloned at the exact installed
version into `konsole-src/`) for headers only and links against the installed `libkonsoleprivate` /
`libkonsoleapp`. `compat/` stands in for headers Konsole normally generates at configure time.

After a Konsole upgrade the plugin simply stops loading (the versioned library name changes) — run
`./install.sh` again.

## License

GPL-2.0-or-later — see [LICENSE](LICENSE).
