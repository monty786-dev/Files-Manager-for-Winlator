# Files (Winlator/Wine 🍷) – native C file manager

Made & developed by Monty · https://github.com/Montydev786/Winlator-Wine-Graphical-Interface-Components-applications
Support us and give a ⭐ Star.

A native Win32/GDI file manager for Winlator / Wine. One C file, no runtime needed.

## Build the .exe on GitHub (no PC tools needed)
1. Create a new GitHub repository.
2. Upload ALL files from this folder, keeping the structure:
   `winshell_fm.c`, `app.rc`, `app.ico`, `Makefile`, `.gitignore`, `.github/workflows/build.yml`.
   (The `.github` folder must be uploaded exactly with that path.)
3. Open the **Actions** tab → **Build WinShellFM** → **Run workflow** (it also runs on every push).
4. When it is green, open the run → **Artifacts** → download **WinShellFM**
   (contains `WinShellFM_x86.exe`, `WinShellFM_x64.exe` and build logs).
5. If it is red: open the run page, the **Compiler errors** box shows the first errors.
   Copy them (or `build_x86.log` from the artifact) and send them for a fix.
6. Release build: push a tag such as `v1.0`; the exes are attached to the Release.

Local build on Linux: `sudo apt install gcc-mingw-w64 binutils-mingw-w64` then `make`.

## Run in Winlator
Copy the exe to a folder visible to the container (e.g. Downloads → `D:` / `Z:`), then run it from
Winlator's file picker or add it as a shortcut. Use the x86 build if unsure; x64 needs a 64-bit container.
Use *Create shortcut* in the app to put a launcher on the Wine desktop.

## Newest batch: Winlator Backup, extension icons, desktop shortcuts, layout
- **Winlator Backup** (side pane / menu bar / command strip tab, like Games). **Backup containers...** shows the containers found in `Z:\home\xuser-N` (xuser-1 = container 1, ...). Only folders that contain `.wine` are listed - the container that is running now does not have one, so it is never offered. Tick one or many, or **Select all / none**. Then enter: the `.wcb` name, an optional icon, the folder for the `.wcb` (default `D:\Games\`, falls back to your user folder if there is no D:) and the Winlator version (text + number). Two Yes/No warnings are shown before it starts ("You Can't back-up current running container ..." and "are you sure your selected container is not the current running container"). Everything inside `xuser-N` is packed, hidden files and folders included, **except `.wine\dosdevices`** (and any other link/junction folder). A `.wcb` is a zip with a `_winlator_backup.txt` manifest and one `xuser-N\` folder per container.
- **Open a `.wcb`** (double-click, tab, or **Browse .wcb**): a window shows name, version, date, containers and file count and the note *Create container before restore*, with **Restore / Cancel**. Restore asks you to pick one of the available containers (OK / Cancel; if the backup holds several containers it first asks which one) and then copies all files of the backup (not the `xuser-N` folder itself) into `Z:\home\xuser-M\`, replacing existing files (force replace for all). `.wine\dosdevices` is never touched. `.gs` and `.wcb` are both registered to Files (*Open .gs / .wcb files with Files*; done automatically at start unless switched off in Settings > Archives & Games).
- **Extension icons** (Settings > Icons): *Add extension icon...* asks for the extension(s), the icon and the file-type name; many extensions can be added. Files with their own single-file icon keep it. **All folders icon...** changes every folder icon except folders with their own custom icon (*Reset* restores the built-in one).
- **Shortcuts (.lnk) show their program icon** in every view. **Number settings can be typed**: click the number between - and +.
- **Desktop shortcut to anything** (File menu, right-click in the side pane, Settings > Icons): choose Recycle Bin, This PC, Computer, Games, Winlator Backup, Quick access, Recent, Favorites, a file or a folder; choose any image as icon (converted to .ico) and the name. All of them are Wine-desktop shortcuts that **open inside Files** - a folder opens in a tab, a file opens its folder with the file selected (a `.gs` / `.wcb` opens its Backup / Restore window).
- **Layout editor**: on screen you can now drag the **navigation pane** to the other side, drag the **preview panel** to the right, left or bottom, and drag the **command strip / toolbar / tab bar** up or down to change their order; the other panels re-flow to fit. A green drop zone shows where it will land. The same options are in the layout window (*Auto layout & themes*) and the on-screen panel (*Nav side*, *Preview side*). Saved with layout themes.
- Large containers: ZIP64 is written (more than 4 GB / 65,535 files).

## Viewer app and Games tab
- **Files Viewer** (`FilesViewer_x86.exe` / `FilesViewer_x64.exe`): a separate small program built from the same source. Put it in the same folder as the main exe. Right-click a file > **Open in Viewer** (or drag a file onto the Viewer exe). It opens a normal resizable window with zoom, fit, page navigation, text selection and video controls. It never changes your settings. If the Viewer exe is missing, the main exe starts itself with `--viewer`.
- Slides (.pptx) now draw their pictures, coloured shapes (rectangle, rounded, ellipse, triangle, diamond, lines), outlines, theme colours, slide background and grouped shapes. Word (.docx) pages draw inline pictures. Not drawn: gradients, rotated shapes, shadows, charts/SmartArt, master/layout artwork, pictures inside PDF files, Excel drawings.
- **Games tab** (side pane / menu bar / command strip > Games): **Add game** asks for the icon (.exe or image, optional), the game name, the save/progress folder or file(s) (optional) and the folder for the `.gs` file (default `D:\Games\Backups\`; falls back to your user folder if that drive does not exist), then writes `<name>.gs`. Opening a `.gs` (double-click in Files, or `Open .gs files with Files` to register it in Wine/Windows) shows **Backup New Save / Restore Save / Cancel**. *Restore Save* asks for confirmation (switch it off in Settings > Archives & Games) and then copies the saved files back into their original paths, replacing existing files (force replace, read-only included). *Backup New Save* asks **New** `.gs` or **Old** (replace the opened one). A `.gs` is a normal zip container with a `_gamesave.txt` manifest, so it can also be browsed like a zip.
- **Computer** and **Games** are now tabs in the menu bar and the command strip. The Computer tab's apps can be added, moved, removed and reset.

## Fixes & updates (this batch)
- **Extract / Compress windows** (like WinRAR): choose archive name, format, folder, files to include/extract. Switch off in Settings > Archives & Games to get the old one-click behaviour.
- **Same-name conflicts** when pasting, extracting or compressing: window with Replace / Rename / Skip / Cancel and an *Apply to all* tick box (like ZArchiver).
- **WinRAR / 7-Zip**: status shows *installed* with the path (registry, Program Files, app folder, PATH); choose the exe by hand if needed. Preview of unreadable archives says the tool is installed instead of "needs".
- **Preview per extension**: Settings > Archives & Games > *Associate an app with an extension*. Archives preview as a thumbnail (the associated / installed archiver's icon) by default; list the contents with the Performance option. Programs (exe, msi, bat, lnk) show their own icon in every mode, .apk shows its launcher icon.
- **Custom icon dialogs** (this file type / all folders) use an Explorer-style open dialog with a built-in folder-tree fallback if the system dialog does not appear under Wine.
- **Open with**: shortcuts from the Computer tab are resolved to their program and show its icon; menus show icons for commands.
- **Navigation pane**: drag sections or right-click to move up/down/top, hide, show again, add a folder or reset. Default order: Computer, Games, Recycle Bin, Quick access, Recent, Favorites, This PC.
- **Context menu editor** (Settings > Menus & Pane): switch commands on/off and reorder them; icons next to commands can be switched off.
- **Performance tab**: everything that can slow the app (preview panel, thumbnails, folder counts, tree, subfolder search, built-in icons, archive listing) in one place. These are OFF by default for new settings files; existing settings keep what you chose.
- **Layout editor window** (menu > Style > Layout editor window): element list with position/size, change any toolbar/strip/menu icon with an image file, *Auto-adjust* (reset offsets) and *Auto-adapt* (keep elements inside the window), layout themes. *Drag elements on screen* keeps the old on-screen editor.

## What is new in this version
- Recycle Bin (own implementation, on/off in Settings > General). Delete = move to bin, Shift+Delete = permanent. Side-pane entry "Recycle Bin" with Restore / Empty.
- Confirmation boxes for copy, move (paste and drag-drop), delete, and when a preview is too large or cannot load (on/off in Settings).
- Crash guard: on an unexpected crash the app logs it, tells you and restarts in safe mode (no thumbnails/previews).
- Preview: "Fit to width" and "Fit whole page" buttons, big-icon details panel for folders, drives and unsupported files, size limit with "Load anyway".
- Video: first frame is shown (no black box), more formats, auto-detected external player (VLC, mpv, MPC-HC, WMP) via the "open externally" button; choose your own in Settings > Preview.
- Built-in coloured icon for every file extension; custom icons accept png/jpg/bmp/gif/tif/ico/exe/dll with transparency.
- This PC / devices page is drawn per look (Windows tiles with usage bars, macOS/Ubuntu big icons, Commander list).
- Toolbar elements (buttons, address, search) are arranged differently per look.
- Layout editor (Style menu, Settings > Look): drag to move, drag the corner handle to resize, right-click to hide/recolour/reset, add launcher buttons, save/load your own layout themes, navigation pane left or right.
- Computer tab (name selectable in Settings): Start Menu, Desktop, Program Files, system tools and anything you add; reorder with Move up/down.
- Tree view: arrows on drives and folders, auto-reveals the current folder, double-click expands.
- Full backup/restore (zip): settings, custom icons, fonts and desktop shortcuts; restore puts shortcuts back on the Wine desktop and in the Computer tab.
- Desktop shortcut for any file or folder (right-click > Create shortcut on Desktop).
- Double-click blank space = up one folder (on/off); adjustable blank drag-select area (Settings).
- 7-Zip / WinRAR auto-detected (x86 and x64 installs, registry, Program Files, next to the app).

## Latest batch: progress, `.fmb`, icons, speed
- **Progress bar + notification**: copy, cut/paste, delete, compress, extract, Winlator backup/restore, game-save backup/restore and app backup show a progress panel with percentage, current item and a Cancel button. When finished the window flashes and beeps; every error (locked file, no access, damaged archive) is collected and listed in one report at the end. Closing the app while an operation runs asks first.
- **App backup is now `.fmb`** (Settings > Backup). It stores settings, custom icons, fonts, button icons, game icons, shortcut icons and desktop shortcuts. Double-clicking a `.fmb` opens the Restore / Backup-again window.
- **`.wcb` containers use maximum compression** (own deflate, level "max"); new `.zip` files can use it too (Settings > Archives > "Maximum compression"). Slower to create, smaller to store.
- **Faster folder entry**: the folder opens first, thumbnails and app icons load afterwards in small time slices. Switch with Settings > Preview > "Load icons after entering the folder" (on by default).
- **`.exe` and unsupported types**: the preview pane shows only the big icon and properties (no content sniffing).
- **Settings > Icons**: change the icon of a file extension (all files of that type), change all folder icons, create a desktop shortcut - the same custom-icon mechanism as before.
- **Edit-on-screen mode**: drag to move/resize; a properties panel edits x, y, width, height, show/hide and colour; arrow keys nudge the selected element (Shift = 10 px); Auto-adapt keeps elements inside the window.
- **Look**: accent headings and frame on dialogs, progress panel, cleaner properties panel.
- **Robustness**: depth guard on folder trees, cancel checks in every long loop, errors reported instead of silently skipped, same-drive moves use a plain rename.

Limits of this batch: game-save and `.fmb` operations run on the main thread, so their progress bar updates but the Cancel button cannot be clicked. The ZIP64 data-descriptor handling is simplified. The code was only syntax-checked with stub headers, never built or run on real MinGW, Windows, Wine or Winlator.

## Optional helpers
- RAR, 7z, bz2, xz etc.: place `7z.exe` (7-Zip) next to the app or install it. Creating RAR needs `rar.exe`.
- ZIP, TAR, TAR.GZ, GZ, ISO extract and ZIP/TAR/TGZ compress are built in.

## Known limitations
- Not compile-tested on real Windows/MinGW by the author; if the Action fails, send the error summary.
- Video preview needs working Wine media codecs; if it stays black use the external player button.
- PDF preview is text only (no page rendering; scanned/encrypted PDFs show an error).
- Legacy .doc/.xls/.ppt are not previewed (docx/xlsx/pptx only).
- Video uses Windows MCI; codecs depend on your Wine/Winlator build. Video thumbnails are an icon with a play badge.
- Layout editor: toolbar buttons, bars and extra buttons move/resize freely; the navigation pane docks left/right, the preview panel right/left/bottom and the three top bars reorder - but the file list itself and the window caption/menu tabs cannot be moved, and nothing floats freely (no overlapping panels).
- Winlator backup/restore reads files of the `.wcb` one at a time into memory: a single file bigger than ~700 MB (32-bit) may be skipped and is reported. The paths `Z:\home\xuser-N` were not tested on a real Winlator.
- Defaults-off only applies to a new settings file.
- Previews are built on the main thread, so huge files can stall briefly.
- PNG custom icons appear on an opaque background. ISO support is untested.
- Kruti Dev conversion from the Python original is not ported.
- "Full screen" preview is a borderless topmost window.
