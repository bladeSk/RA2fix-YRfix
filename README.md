![RA2Fix / YRFix](assets/header.webp)

Custom launchers for Command & Conquer: Red Alert 2 and Yuri's Revenge that **fix bugs and add QoL enhancements to the original games** without touching the exes.

Supported versions: retail with patches (RA2 v1.006, YR v1.001), TFD, [Steam (TUC)](https://store.steampowered.com/bundle/39394/Command_Conquer_The_Ultimate_Collection/).

Fully compatible with Windows 95/98, YRFix should work on any retro PC that can run RA2.

Not compatible with ARES based mods.

## Fixes and enhancements

ℹ️ These are fixes for issues that have personally been bugging me, but you might also find them useful.

- **Crates are now properly preserved when loading a saved game.** The game originally wiped every crate from the map on load. This broke many user-made campaign missions that spawn crates (e.g. [Concolor1](https://forums.cncnet.org/topic/11952-concolor1-mission-maps-links/), [FlyingZ](https://sites.google.com/site/flyingzmaps/yuris-revenge-single-player-missions), and other maps). In skirmish, no crates appeared again after the load.
- **Loading a save during a game keeps the current music** instead of restarting it. Now you don't have to listen to the same track over and over again when repeating a tough part of a mission.
- **No "Overwrite existing save game?" confirmations** when saving over an existing save.
- **Double-clicking a save game in the save dialog saves to it**, like double-clicking in the load dialog loads it.
- **Escape closes the pause menu.**
- **The camera no longer jumps around on small maps** when the screen is wider or taller than the map; the map is centred horizontally and aligned to the top instead.
- **`StretchMovies=yes` in ra2.ini actually stretches the cutscenes** to fill the screen while keeping their aspect
  ratio. The game only ever stretched VQA movies, but RA2's cutscenes are Bink movies, so they always played at 640x400 in
  the middle of the screen.
- **Game speed hotkeys** (campaign and skirmish only): the key right of 0 slows the game down, the key left of
  Backspace speeds it up (`-` and `=` on a US keyboard). `-SPEEDCONTROL` is always enabled.
- **Cheats** (campaign and skirmish only): F11 wins the mission, F12 reveals the map. Useful for previewing maps and skipping broken missions in custom campaigns.
- **Protection removal** - removes CD checks (if present) and fixes player's buildings exploding shortly after starting a mission in the retail versions when HKCR\WChat\SysID\ID isn't set.

## How to use
Copy the files to your RA2 folder, run `RA2Fix.exe` instead od RA2.exe or `YRFix.exe` instead of RA2MD.exe.

If you want to use Steam to launch the games, the easiest way is renaming `RA2Fix.exe` to `Ra2.exe` and `YRFix.exe` to `RA2MD.exe`.

## How it works

The loader exe starts the game (passing any arguments) and makes it load the DLL before any of the game's code runs.

The DLL patches the game's code **in memory**: it redirects calls and vtable entries to its own functions and changes a few instructions. Each patch first checks the original bytes. If they differ (a different exe version), a warning is shown and the remaining patches are skipped. Patches already present in the exe are accepted.

The game's files are NOT modified. The game normally refuses to run without its launcher; the DLL disables that check.

## Building

Run `build.bat` (Visual Studio 2022, x86). It builds both DLLs and loaders and copies them to the game folder. The binaries don't use the C runtime and stick to Win95-era APIs for retro PC compatibility.

## AI Disclosure

Beep boop, this project is AI assisted, but all the code was reviewed and tested by a squishy human.

AI may destroy us all, but at least I get to play Red Alert the way I've always wanted, I guess.
