# YRFix

Runtime fixes for Yuri's Revenge `gamemd.exe` (retail 1.001, MD5 `fe2301a1f48841aa084aade100b25335`) and Red Alert 2 `game.exe`
(MD5 `6a3902386b8696069f59cc86e177daea`), delivered as small DLLs: `YRFix.dll` and `RA2Fix.dll`, both built from `YRFix.cpp`,
injected by the loaders `YRFix.exe` and `RA2Fix.exe` (`Loader.cpp`), which replace the stock launchers. The exes are not modified.
The Steam (The Ultimate Collection) exes are supported too (`gamemd.exe` MD5 `2a1307f6f57c9c492f985b4e3afb88e6`, `game.exe`
`799c80c40f28a350b64e52f44f02ea9a`): the same build with a signature, larger resources and a few byte patches, so all addresses
match. Its patches that matter here: the launcher checks already return true (`mov al,1; ret`, which `Patch` accepts). Others:
`Main_Loop_End`'s protection check removed, RA2's CD drive/volume checks replaced by `.\`, YR's LAN duplicate serial check
(`0x5E175E`) skipped, version string suffixed `TUC`.
The First Decade `gamemd.exe` (MD5 `6604fd6f4ab71a11c708ea423dc0a29e`) is retail 1.001 with only the copy protection patched
differently: `CheckProtectedData` is `mov eax,1; ret` (accepted as well), its own CD check removal in `0x4A81D7`/`0x4A820D`
(nops) instead of `0x4A80D0` returning 2, and the original GetDriveType checks at `0x4E60B8`/`0x751C88` kept.
The `game.exe` here is The First Decade's. Its crack: `Get_Disk_ID` `0x4983E0` returns `edi == 1` (edi = the disc
`Force_Available` asks for, so the wanted disc is always "in"), `CheckProtectedData` `0x491A10` skips its string compare (still
needs the launcher message), `CDFileClass::Set_Name` `0x470197` never looks in the search drives. TUC's `game.exe` instead has
the same patches as TUC's `gamemd.exe` (RA2 addresses `0x4D2988`, `0x7150E8`, `0x53F840`, ...), with the same `Get_Disk_ID` logic.
The game folder (parent of this folder) is also the Ghidra project folder; Ghidra has both exes analyzed, the one currently open
is reachable via MCP (check with `get_program_info`).

## How it works
- The loader starts the game (from its own folder, passing its arguments on) suspended and overwrites the entry point (YR
  `0x7CD80F`, RA2 `0x785AA0`) with a stub: `push dll name; mov eax, LoadLibraryA; call eax; jmp $`. It resumes the game until
  the thread is at the `jmp $`, then restores the entry point bytes and moves EIP to it. Win9x has no `VirtualAllocEx` /
  `CreateRemoteThread`, hence the stub in place. `DllMain` applies all patches. The exes have no relocations, so they always load
  at `0x400000` and hardcoded addresses are valid.
- The stock launchers (`YURI.exe`, `RA2MD.exe`/`Ra2.exe`, configured by the `.lcf` files) hold a mutex the game checks at startup
  (`CopyProtection::IsLauncherRunning` `0x49F5C0`), then send it a string through a file mapping (`NotifyLauncher` `0x49F620`)
  that `CheckProtectedData` `0x49F7A0` compares when a scenario starts and every 1024 frames (`ra2-decomp`/`yr-decomp`
  `copyprotection.cpp`). The DLL makes all three return true; this gamemd.exe already had `CheckProtectedData` patched that way.
- `YRFix.cpp` is shared by both games: the addresses are in a global `enum` at the top, selected by `RA2` being defined (a global
  enum, because MSVC inline asm can use its values but not namespaced ones). Comments in the code use YR addresses.
- `Patch(address, expected, value[, size])` verifies the original bytes (or that the patched ones are there already), then writes
  using `VirtualProtect`; `PatchRel32` retargets a call/jmp/jcc rel32 operand. If any check fails, a message box warns that the exe version is unexpected (patches applied before
  the failing one stay applied).
- `build.bat` builds both DLLs and loaders: VS 2022 x86, `/O1 /GS- /arch:IA32`, no CRT (`/NODEFAULTLIB /ENTRY:...`),
  `/OSVERSION:4.00`, then sets the subsystem version to 4.00 (the linker refuses to) for Win9x. Copies them to the game folder.
  The loaders' icons (`Loader.rc`) are `assets\*.ico`: 16/32 in 4 and 8 bits for Win9x, plus larger 32-bit ones.
- RA2's code is nearly identical to YR's (same functions and instruction sequences); differences so far: addresses, the HouseClass
  map revealed flag offset (`+0x188` vs `+0x240`) and register allocation in the pause menu proc (notification code in `ebp`).

## Conventions
- Keep the DLL and the loader CRT-free and limited to Win95-era APIs (Win98 compatibility). Use `__movsb`/`__stosb` instead of
  copy loops and zero-initialized arrays/structs (they compile to `memcpy`/`memset`), keep stack frames below 4 KB (`__chkstk`).
- thiscall functions are hooked/called as `__fastcall` with a dummy `edx` second parameter.
- Hook types used: vtable slot swap, `call`/`jcc` rel32 retarget (value = target - next instruction address), byte patches, and
  `__declspec(naked)` asm stubs that return via `push addr; ret`.
- Fixes must only change in-game behavior; menus, loading screens etc. stay as before.

## Fixes
All fixes apply to both games. YR addresses below, RA2 ones are in the enum.

| Fix | Patches |
|---|---|
| Loading a save in game keeps the current music | vtable `0x7ED2E8` (`LoadOptionsClass::Load_File` `0x559D60`) records `0xA8ED5C` ("game in progress", cleared before loading) in `LoadingInGame`; call at `0x67F79A` to `ThemeClass::Load` `0x721040` is replaced by a version that only reads the 2 saved ints (current/queued song) when loading in game |
| No "Overwrite existing save game?" | `0x559353` `jz` -> `jmp` |
| No "Mission Saved" | `0x559431`: `add esp, 8; jmp 0x55947E` (drops the pushed `ShowWindow` args, skips the message box) |
| F11 wins / F12 reveals the map (campaign and skirmish only) | call at `0x55D8B4` in the main loop to `Keyboard_Process` `0x55DEE0` (ecx = key) -> hook: F11 = `HouseClass::Flag_To_Win(false)` `0x4FC9E0` on the player (as trigger action 1), F12 = trigger action 16's code (`0x6DE3A8`) |
| Game speed keys (campaign and skirmish only), campaign speed unlocked | Same `Keyboard_Process` hook: the keys with scan codes `0x0C`/`0x0D` (`MapVirtualKeyA` of the VK; right of 0 / left of Backspace) step `Options.GameSpeed` (`0xA8EB60`, 0 fastest .. 6 slowest, the main loop copies it to `FrameTimer` every frame) up/down. `DllMain` sets the `-SPEEDCONTROL` flag `0xA8EDDC`, without which the main loop forces speed 2 in the campaign and the options dialog hides the slider. In multiplayer the slider sends a `GAMESPEED` event instead (`GameControlsClass::Set` `0x4E1DE0`) |
| Double-click in the save dialog saves | call at `0x558BE3` in `Save_Dialog_Proc` `0x558B90` to `Save_Dialog_On_WM_COMMAND` `0x5588E0` (fastcall: ecx = dialog, edx = control ID, stack: control HWND, notification code) -> hook: `LBN_DBLCLK` on the list `0x527` sets `LoadOptionsClass::State` (`+0x18`, object in `DWL_USER`) to 1, as the Save button `0x6C7` and Enter (message `0x4DA`) do. The load dialog's handler `0x558860` does the same for its list `0x525` |
| Escape closes the pause menu | `jne` rel32 at `0x4F134E` in the pause menu dialog proc `0x4F11B0` -> naked stub: `IDCANCEL` (sent by `IsDialogMessage` for Escape) goes to the Resume (`0x686`) handler `0x4F151F`, other IDs to the original `0x4F16F1` |
| Holding Escape doesn't flash the pause menu | call at `0x5D4DA6` in the message pump to `Get_Message` `0x53E730`: in game, Escape `WM_KEYDOWN` with the repeat bit (lParam bit 30) becomes `WM_NULL` |
| Crates survive loading a save | `CellClass::Load` `0x4839F0` removes overlays `0xB3`/`0xF2` (CRATE/WCRATE in the stock rules) from every loaded cell: `0x483BE0` `mov eax,[esi+44h]` -> `jmp 0x483BFE`. Multiplayer/skirmish crates also have slots (expiry timer, cell) in `MapClass::Crates[256]` (`Map+0x158`, 16 bytes each, cell at +0xC, (0,0) = empty), saved with the raw `MouseClass` dump; the `MapClass(NoInitClass)` constructor `0x565190` that `MouseClass::Load` runs after reading marked them all empty: its loop at `0x565215` is skipped (`jmp 0x56522D`). The campaign doesn't use the slots |
| No CD needed | The game's `-CD` developer mode: `CD::_OverrideSwap` `0x89E3A0` set (all `Force_Available` calls succeed, `Init_Secondary_Mixfiles` loads `MAPSMD*`/`MOVMD*.MIX` (RA2: `MAPS*`/`MOVIES*.MIX`, both discs' movies) by wildcard instead of per disc, music plays without a disc), and `Init_CDROM_Access` (inlined, `0x52C3B5`) skips the CD search as if `-CD` had added search drives (`jne` -> `nop; jmp`, rel32 kept). `-CD` alone fails: `Set_Search_Drives` only adds drives whose `Get_Disk_ID` is the game's disc. Needed by the retail and TFD exes |
| RA2 only: `StretchMovies=yes` stretches Bink cutscenes | RA2's cutscenes are `.BIK` (`Find_Movie_File` `0x5A1BB0` prefers them over `.VQA`); `Play_Movie` `0x5A02D0` only stretches VQA movies, its Bink branch plays them 1:1, centred. Call at `0x5A03E8` to `BinkHandle::Play` `0x430430` -> hook: with `Options.StretchMovies` (`0xA40B40`, forced off at load without `DDCAPS_BLTSTRETCH`), a movie drawn straight to `VisibleSurface` `0x839950` is moved to the centre of `HiddenSurface` `0x839954` (as subtitled ones are), which is filled black. Call at `0x430542` in `Play` to `Draw_Frame` `0x430600` -> hook: after a frame is drawn, blits the screen-aspect area around the movie to the whole screen (`Blit_From` vtable `+8`) and returns false so `Play` skips its 1:1 blit. `BinkHandle`: `+4` Bink, `+0xC` DrawSurface, `+0x10` DestRect; `Surface`: `+4` Width, `+8` Height, `Fill` vtable `+0x18` |
| A view larger than the map stays still instead of jumping (centred horizontally, top-aligned vertically) | `Tactical::Clamp_To_Tactical_Rect` `0x6D8640` (thiscall, `Point2D&`; used by `Set_Tactical_Position` and the scroll logic) clamps each axis with `if (p < min) p = min; else if (p > max) p = max;`, so with `max < min` (view wider/taller than the map's local rect) the position alternated between them every call. At `0x6D86B8` the bounds are in registers (`ecx` ymin, `eax` ymax before `sub eax,ebx; add eax,ecx`, `edi` xmin, `esi` xmax, `bl` result): `sub eax,ebx; xor bl,bl; add eax,ecx` -> `call` naked stub `; nop`, which does those and collapses an inverted axis: x to the midpoint, y to ymin (map top at the screen top, the area above the map, where its edge looks worst, stays out of view). Same bytes in RA2 |
| Releasing Escape doesn't reopen the pause menu during cutscenes | `Keyboard_Process`'s hardcoded Escape (`0x55E079`, compares the key with the release bit cleared) is used when player control is disabled; its call at `0x55E07E` to `0x647040` (queues the OPTIONS event) goes to a naked stub that skips it for releases (`[ebp]` = key) |

## Useful reverse-engineering notes
YR addresses; for RA2, find the same code via the same strings (paths are `D:\Ra2\*.CPP` instead of `D:\ra2mdpost\*.CPP`) or by
searching for the YR instruction bytes. RA2 globals: Theme `0xA35D78`, Session game mode `0xA3D298`, game in progress
`0xA40D04` / `0xA40380`, player control disabled `0xA40D44`, `TActionClass::Execute` `0x6ADAE0` (jump table `0x6AF754`),
`LoadOptionsClass::Process` `0x53B770`, pause menu proc `0x4DD8A0`, message pump `0x5B5EE0`.
- Debug log strings (`Theme::PlaySong(%d)` etc.) and CSF labels (`TXT_*`, decode `ra2md.csf` in the game folder) are the fastest
  way to find routines via xrefs. The engine descends from the C&C/Red Alert source code that EA released.
- Globals: Theme `0xA83D10` (+4 current song, +8 queued: -2 auto next, -1 none, -3 music off), Session game mode `0xA8B238`
  (0 = campaign), "game in progress" flags `0xA8ED5C` / `0xA8E378` (set by Start_Scenario `0x683AB0` and Load_Game `0x67E440`,
  cleared by the main game loop `0x48CCC0`).
- Player house `HouseClass::CurrentPlayer` `0xA83D4C` (+0x240 map revealed flag), Map `0x87F7E8`. Game modes: 0 campaign,
  1/2 modem, 3 LAN, 4 internet, 5 skirmish (0 and 5 verified in game; 0 and 5 are treated as single player by the game).
- Trigger actions: `TActionClass::Execute` `0x6DD8B0`, a switch on action type (`this + 0x2C`, jump table `0x6DFDEC`).
- Keys passed to `Keyboard_Process`: VK code, bits 0x100/0x200/0x400 shift/ctrl/alt, 0x800 release; hotkeys from KeyboardMD.ini
  are looked up first (with the release bit cleared; commands check press/release themselves), then hardcoded keys (Esc, Tab,
  arrows). With player control disabled (`0xA8ED9C`, cutscenes) only hotkeys in the "Debug" category are used.
- Dialogs: `Create_Dialog` `0x622650` (ecx = id, edx = proc), common dialog handling `0x622B50`, message pump with
  `IsDialogMessageA` `0x5D4D50`, message box `0x5D3490` (returns 0 for the first button), CSF string lookup `0x734E60`.
  `LoadOptionsClass::Process` `0x558DD0` runs the load/save/delete dialog.
- Ghidra hasn't defined some functions (e.g. `0x4F11B0`, `0x559D60`); disassemble those with
  `dumpbin /disasm /range:start,end gamemd.exe` (or `game.exe`) from a vcvars32 prompt.
