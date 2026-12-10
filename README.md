# YRFix

Fixes and small enhancements for Command & Conquer: Red Alert 2 (`game.exe`) and Yuri's Revenge 1.001 (`gamemd.exe`),
delivered as `RA2Fix.dll` and `YRFix.dll`.

## Fixes and enhancements
- **Crates survive loading a save.** The game removed every crate from the map when a save was loaded. This broke
  campaign missions (mostly user-made ones) that spawn crates. In skirmish, no crates appeared again after the load.
- **Loading a save during a game keeps the current music** instead of restarting it.
- **No "Overwrite existing save game?" confirmations** when saving over an existing save.
- **Double-clicking a save in the save dialog saves to it**, like double-clicking in the load dialog loads it.
- **Escape closes the pause menu.**
- **RA2: `StretchMovies=yes` (RA2.INI, `[Video]`) stretches the cutscenes** to fill the screen while keeping their aspect
  ratio. The game only ever stretched VQA movies, but RA2's cutscenes are Bink movies, so they always played at 640x400 in
  the middle of the screen.
- **Game speed hotkeys** (campaign and skirmish only): the key right of 0 slows the game down, the key left of
  Backspace speeds it up (`-` and `=` on a US keyboard; the key position counts, not its label).
- **The campaign's game speed can be changed**, as with the `-SPEEDCONTROL` command line option: the game used to force
  a fixed speed there and hide the options slider.
- **Testing cheats** (campaign and skirmish only): F11 wins the mission, F12 reveals the map.

## How it works
`patch_exe.py` makes a one-time change to the game's exe so that it loads the DLL at startup. It keeps the original as
`*.orig.exe`, then adds a section with a copy of the exe's import table plus an entry for the DLL. The game's code itself
is not modified on disk.

When the game starts, the DLL patches the game's code in memory: it redirects calls and vtable entries to its own
functions and changes a few instructions. Each patch first checks the original bytes. If they differ (a different exe
version), a warning is shown and the remaining patches are skipped.

## Building
Run `build.bat` (Visual Studio 2022, x86). It builds both DLLs and copies them to the game folder. The DLLs don't use
the C runtime and stick to Win95-era APIs, aiming for Windows 98 compatibility.
