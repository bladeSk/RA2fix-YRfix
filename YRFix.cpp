// YRFix: runtime fixes for Red Alert 2 (game.exe, built with RA2 defined, as RA2Fix.dll) and
// Yuri's Revenge 1.001 (gamemd.exe, as YRFix.dll). The loader (Loader.cpp) injects the DLL, the hooks are installed from DllMain.
// Both games share the code, only addresses (and a few offsets) differ. Comments use the YR addresses.

#include <windows.h>
#include <objidl.h>
#include <intrin.h>

// Global enum, so the naked asm stubs can use the values too
enum : DWORD
{
#ifdef RA2
	GameInProgress = 0xA40D04,
	GameMode = 0xA3D298,
	CurrentPlayer = 0xA35DB4,
	MapRevealedOffset = 0x188,
	Map = 0x8324E0,
	LoadOptions_LoadFile_VTable = 0x7A5820,
	LoadOptions_LoadFile = 0x53C680,
	Theme_Load_Call = 0x657A21,
	Theme_Load = 0x6E8340,
	SaveOverwrite_Jz = 0x53BCE7,
	SaveDone_ShowWindow = 0x53BDC5,
	PauseMenu_Unhandled_Jne = 0x4DDA4F,
	PauseMenu_Unhandled = 0x4DDDC9,
	PauseMenu_Resume = 0x4DDBFA,
	Get_Message_Call = 0x5B5F36,
	Get_Message = 0x522E90,
	Keyboard_Escape_Call = 0x54087E,
	Queue_Options_Event = 0x623550,
	Keyboard_Process_Call = 0x54011A,
	Keyboard_Process = 0x5406E0,
	Flag_To_Win = 0x4E7EE0,
	Map_Iterator_Reset = 0x55A550,
	Map_Iterator_Next = 0x55A490,
	Map_Reveal_Cell = 0x62FC80,
	Map_Redraw = 0x4E09A0,
	Cell_Load_Remove_Crates = 0x478EA0,
	Map_NoInit_Clear_Crates = 0x547AE5,
	Save_Dialog_Command_Call = 0x53B583,
	Save_Dialog_Command = 0x53B280,
	GameSpeed = 0xA40B18,
	IsLauncherRunning = 0x4918F0,
	NotifyLauncher = 0x491930,
	CheckProtectedData = 0x491A10,
	SpeedControl = 0xA40D84,
	OverrideSwap = 0x850828,
	Init_CDROM_Access_Jne = 0x511FE6,
	Tactical_Clamp_Bounds = 0x6A8CF8,
	// RA2 only so far
	StretchMovies = 0xA40B40,  // Options.StretchMovies, already false when the video driver can't stretch blits
	VisibleSurface = 0x839950,
	HiddenSurface = 0x839954,
	MainWindow = 0xB263D8,
	BinkHandle_Play_Call = 0x5A03E8,  // in Play_Movie 0x5A02D0
	BinkHandle_Play = 0x430430,
	BinkHandle_Draw_Frame_Call = 0x430542,  // in BinkHandle::Play, when not drawing straight to VisibleSurface
	BinkHandle_Draw_Frame = 0x430600,
#else
	GameInProgress = 0xA8ED5C,  // bool, cleared while loading a save
	GameMode = 0xA8B238,  // Session game mode: 0 campaign, 5 skirmish
	CurrentPlayer = 0xA83D4C,  // HouseClass*
	MapRevealedOffset = 0x240,  // bool in HouseClass
	Map = 0x87F7E8,
	LoadOptions_LoadFile_VTable = 0x7ED2E8,
	LoadOptions_LoadFile = 0x559D60,
	Theme_Load_Call = 0x67F79A,
	Theme_Load = 0x721040,
	SaveOverwrite_Jz = 0x559353,
	SaveDone_ShowWindow = 0x559431,
	PauseMenu_Unhandled_Jne = 0x4F134E,
	PauseMenu_Unhandled = 0x4F16F1,
	PauseMenu_Resume = 0x4F151F,
	Get_Message_Call = 0x5D4DA6,
	Get_Message = 0x53E730,
	Keyboard_Escape_Call = 0x55E07E,
	Queue_Options_Event = 0x647040,
	Keyboard_Process_Call = 0x55D8B4,
	Keyboard_Process = 0x55DEE0,
	Flag_To_Win = 0x4FC9E0,
	Map_Iterator_Reset = 0x578350,
	Map_Iterator_Next = 0x578290,
	Map_Reveal_Cell = 0x653810,
	Map_Redraw = 0x4F42F0,
	Cell_Load_Remove_Crates = 0x483BE0,  // in CellClass::Load 0x4839F0
	Map_NoInit_Clear_Crates = 0x565215,  // in MapClass(NoInitClass) 0x565190, run only by MouseClass::Load
	Save_Dialog_Command_Call = 0x558BE3,  // in LoadOptionsClass::Save_Dialog_Proc 0x558B90
	Save_Dialog_Command = 0x5588E0,  // LoadOptionsClass::Save_Dialog_On_WM_COMMAND
	GameSpeed = 0xA8EB60,  // Options.GameSpeed: 0 fastest .. 6 slowest
	SpeedControl = 0xA8EDDC,  // bool set by -SPEEDCONTROL: the campaign keeps Options.GameSpeed and shows its slider
	IsLauncherRunning = 0x49F5C0,  // CopyProtection: the game quits unless the launcher's mutex exists,
	NotifyLauncher = 0x49F620,  // then waits for the launcher to send it a string,
	CheckProtectedData = 0x49F7A0,  // which is checked when a scenario starts and every 1024 frames
	OverrideSwap = 0x89E3A0,  // CD::_OverrideSwap, set by -CD: every Force_Available succeeds, mixes are found by wildcards
	Init_CDROM_Access_Jne = 0x52C3B5,  // taken when -CD added search drives: skips the CD search, required disk = local
	Tactical_Clamp_Bounds = 0x6D86B8,  // in Tactical::Clamp_To_Tactical_Rect 0x6D8640, after the view position bounds are computed
#endif
};

template <typename T> T* Function(DWORD address) { return reinterpret_cast<T*>(address); }
template <typename T> T& Variable(DWORD address) { return *reinterpret_cast<T*>(address); }

static bool LoadingInGame;

// LoadOptionsClass::Load_File (thiscall, vtable 0x7ED2E8). It clears the "game in progress" flag
// before calling Load_Game, so whether the save is loaded from an in-game menu has to be captured here.
static char __fastcall LoadOptions_LoadFile_Hook(void* self, void* edx, const char* file)
{
	LoadingInGame = Variable<bool>(GameInProgress);
	char result = Function<char __fastcall(void*, void*, const char*)>(LoadOptions_LoadFile)(self, edx, file);
	LoadingInGame = false;
	return result;
}

// ThemeClass::Load (thiscall, called from 0x67F79A) reads the saved current and queued song and starts playing them.
// When loading from an in-game menu, only consume the data and keep the current music going.
static HRESULT __fastcall Theme_Load_Hook(void* self, void* edx, IStream* stream)
{
	if (!LoadingInGame)
		return Function<HRESULT __fastcall(void*, void*, IStream*)>(Theme_Load)(self, edx, stream);
	int song, queued;
	HRESULT hr = stream->Read(&song, sizeof(song), nullptr);
	return FAILED(hr) ? hr : stream->Read(&queued, sizeof(queued), nullptr);
}

// Pause menu dialog procedure (0x4F11B0), WM_COMMAND: the "jne" at 0x4F134E is taken for IDs it doesn't handle.
// Escape arrives as IDCANCEL (all game dialogs go through IsDialogMessage), handle it like the Resume button.
static __declspec(naked) void PauseMenu_Command_Hook()
{
	__asm
	{
		cmp edi, IDCANCEL  // edi = control ID (ebx in YR, ebp in RA2 = notification code, 0)
		je resume
		push PauseMenu_Unhandled  // original target: ignore the command
		ret
	resume:
		push PauseMenu_Resume  // Resume button (0x686) handler
		ret
	}
}

// Holding Escape alternately closed the pause menu and reopened it from the game: drop Escape's auto-repeat key downs in game.
// Get_Message (fastcall, 0x53E730) is called by the message pump at 0x5D4DA6, before IsDialogMessage and DispatchMessage.
static BOOL __fastcall Get_Message_Hook(MSG* msg, HWND window, UINT filterMin, UINT filterMax)
{
	BOOL result = Function<BOOL __fastcall(MSG*, HWND, UINT, UINT)>(Get_Message)(msg, window, filterMin, filterMax);
	if (result && msg->message == WM_KEYDOWN && msg->wParam == VK_ESCAPE && (msg->lParam & (1 << 30))  // key was already down
		&& Variable<bool>(GameInProgress))
		msg->message = WM_NULL;
	return result;
}

// Keyboard_Process falls back to hardcoded keys when there's no hotkey for the key, or when player control is disabled
// (cutscenes). Its Escape check (0x55E079) ignores the release bit, so releasing Escape after closing the pause menu with it
// opened the menu again. Replaces the call at 0x55E07E to 0x647040 (queues the OPTIONS event), ebp = key pointer.
static __declspec(naked) void Keyboard_Escape_Hook()
{
	__asm
	{
		test byte ptr [ebp + 1], 0x08  // release bit 0x800
		jnz release
		push Queue_Options_Event  // original call, returns to 0x55E083
		ret
	release:
		ret
	}
}

// Game speed keys and testing cheats, for campaign and skirmish (Session game mode 0 / 5) only, as they'd desync multiplayer games.
// Keyboard_Process (fastcall, key in ecx) is called from the main game loop at 0x55D8B4 with the pressed key: a VK_* code,
// bits 0x100/0x200/0x400 = shift/ctrl/alt, 0x800 = release.
static void __fastcall Keyboard_Process_Hook(DWORD* key)
{
	auto keyboardProcess = Function<void __fastcall(DWORD*)>(Keyboard_Process);
	int gameMode = Variable<int>(GameMode);
	if (gameMode != 0 && gameMode != 5)
		return keyboardProcess(key);

	auto player = Variable<BYTE*>(CurrentPlayer);
	auto map = reinterpret_cast<void*>(Map);
	DWORD pressed = *key & ~0x1000;  // the game ignores this bit too (WWKEY_VK_BIT in the C&C source)
	// The keys right of 0 and left of Backspace (by scan code, '-' and '=' on US keyboards) slow down / speed up the game
	// by a step of the options slider. The main loop applies Options.GameSpeed (0 fastest .. 6 slowest) every frame.
	UINT scanCode = pressed < 0x100 ? MapVirtualKeyA(pressed, 0) : 0;  // MAPVK_VK_TO_VSC, plain presses only
	int& speed = Variable<int>(GameSpeed);
	if (scanCode == 0x0C)
	{
		if (speed < 6)
			speed++;
	}
	else if (scanCode == 0x0D)
	{
		if (speed > 0)
			speed--;
	}
	else if (pressed == VK_F11)
	{
		// What trigger action 1 "Winner is..." does for the player's house: HouseClass::Flag_To_Win(false)
		Function<void __fastcall(void*, void*, bool)>(Flag_To_Win)(player, nullptr, false);
	}
	else if (pressed == VK_F12)
	{
		// What trigger action 16 "Reveal all map" does (0x6DE3A8), without skipping it if the map was revealed before
		player[MapRevealedOffset] = true;
		Function<void __fastcall(void*)>(Map_Iterator_Reset)(map);
		while (auto cell = Function<BYTE* __fastcall(void*)>(Map_Iterator_Next)(map))
			Function<void __fastcall(void*, void*, void*, void*)>(Map_Reveal_Cell)(map, nullptr, cell + 0x24, player);  // cell coordinates
		Function<void __fastcall(void*, void*, bool)>(Map_Redraw)(map, nullptr, true);
	}
	else
		keyboardProcess(key);
}

// Save dialog's WM_COMMAND handler (fastcall, called from 0x558BE3). Double-clicking a save in the list (0x527) saves,
// like the Save button and Enter do (State = 1), as double-clicking already does in the load dialog.
static void __fastcall Save_Dialog_Command_Hook(HWND dialog, int id, HWND control, int code)
{
	if (id == 0x527 && code == LBN_DBLCLK && SendMessageA(control, LB_GETCOUNT, 0, 0) > 0)
		reinterpret_cast<int*>(GetWindowLongA(dialog, DWL_USER))[6] = 1;  // LoadOptionsClass::State (+0x18)
	else
		Function<void __fastcall(HWND, int, HWND, int)>(Save_Dialog_Command)(dialog, id, control, code);
}

// Tactical::Clamp_To_Tactical_Rect clamps the view position with if (pos < min) pos = min; else if (pos > max) pos = max;
// When the view is wider or taller than the map, max < min and the position alternated between them every frame.
// Called at 0x6D86B8 instead of the instructions finishing ymax, it sets max = min on such an axis: horizontally the view is
// centred, vertically the map is aligned to its top, keeping the area above it (where the map's edge looks worst) out of view.
// A detour in the middle of the function, not a function call: the bounds are in registers the code after it reads, and
// no calling convention applies there, so it has to be asm that runs the replaced instructions and returns past them.
static __declspec(naked) void Tactical_Clamp_Bounds_Hook()
{
	__asm
	{
		sub eax, ebx  // the replaced instructions: ymax = eax, ymin = ecx
		add eax, ecx
		cmp eax, ecx
		jge y_ok
		mov eax, ecx
	y_ok:
		cmp esi, edi  // xmax = esi, xmin = edi
		jge x_ok
		add esi, edi
		sar esi, 1
		mov edi, esi
	x_ok:
		xor bl, bl  // replaced too: the "clamped" result
		ret
	}
}

#ifdef RA2
// RA2's cutscenes are Bink movies, which Play_Movie (0x5A02D0) plays at their native size: StretchMovies only applied to VQA movies.
struct Rect { int X, Y, Width, Height; };
struct Surface { void** VTable; int Width, Height; };
struct BinkHandle { bool Flag; void* Bink; int CopyFlags; Surface* DrawSurface; Rect DestRect; };

static bool StretchingBink;

// BinkHandle::Play (thiscall), called by Play_Movie. Without subtitles the movie is drawn straight to VisibleSurface, which
// can't be scaled, so with StretchMovies draw it to the centre of HiddenSurface, as is done for subtitled movies.
static void __fastcall BinkHandle_Play_Hook(BinkHandle* self, void* edx)
{
	auto visible = Variable<Surface*>(VisibleSurface), hidden = Variable<Surface*>(HiddenSurface);
	StretchingBink = Variable<bool>(StretchMovies) && self->Bink && (self->DrawSurface == visible || self->DrawSurface == hidden);	if (StretchingBink)
	{
		if (self->DrawSurface == visible)
		{
			self->DrawSurface = hidden;
			self->DestRect.X = (hidden->Width - self->DestRect.Width) / 2;
			self->DestRect.Y = (hidden->Height - self->DestRect.Height) / 2;
		}
		Function<bool __fastcall(Surface*, void*, int)>(reinterpret_cast<DWORD>(hidden->VTable[6]))(hidden, nullptr, 0);  // Fill(0), for the letterbox
	}
	Function<void __fastcall(BinkHandle*, void*)>(BinkHandle_Play)(self, edx);
	StretchingBink = false;
}

// BinkHandle::Draw_Frame (thiscall), returns whether a frame was drawn, after which Play copies it 1:1 to the screen.
// Copy instead the part of the surface around the movie with the screen's aspect ratio to the whole screen, and tell Play nothing was drawn.
static bool __fastcall BinkHandle_Draw_Frame_Hook(BinkHandle* self, void* edx, Surface* surface, int x, int y)
{
	bool drawn = Function<bool __fastcall(BinkHandle*, void*, Surface*, int, int)>(BinkHandle_Draw_Frame)(self, edx, surface, x, y);	if (!drawn || !StretchingBink)
		return drawn;

	const Rect& movie = self->DestRect;
	int width = surface->Width, height = surface->Height;
	Rect source;
	if (width * movie.Height <= height * movie.Width)
	{
		source.Width = movie.Width;
		source.Height = movie.Width * height / width;
	}
	else
	{
		source.Height = movie.Height;
		source.Width = movie.Height * width / height;
	}
	source.X = movie.X + (movie.Width - source.Width) / 2;
	source.Y = movie.Y + (movie.Height - source.Height) / 2;
	if (source.X < 0 || source.Y < 0 || source.X + source.Width > width || source.Y + source.Height > height)
		return drawn;  // the movie fills the screen already

	RECT client;
	HWND window = Variable<HWND>(MainWindow);
	GetClientRect(window, &client);
	ClientToScreen(window, reinterpret_cast<POINT*>(&client));
	Rect dest = { client.left, client.top, width, height };
	auto visible = Variable<Surface*>(VisibleSurface);
	Function<bool __fastcall(Surface*, void*, const Rect*, Surface*, const Rect*, bool, bool)>(reinterpret_cast<DWORD>(visible->VTable[2]))
		(visible, nullptr, &dest, surface, &source, false, true);  // Blit_From(destrect, source, sourcerect, trans, unknown)
	return false;
}
#endif

// Succeeds without writing if the exe already has the patched bytes (exes with the copy protection removed)
static bool Patch(DWORD address, const void* expected, const void* value, SIZE_T size)
{
	auto target = reinterpret_cast<BYTE*>(address);
	bool original = true, patched = true;
	for (SIZE_T i = 0; i < size; i++)
	{
		original &= target[i] == static_cast<const BYTE*>(expected)[i];
		patched &= target[i] == static_cast<const BYTE*>(value)[i];
	}
	if (patched)
		return true;
	if (!original)
		return false;
	DWORD protect;
	VirtualProtect(target, size, PAGE_EXECUTE_READWRITE, &protect);
	__movsb(target, static_cast<const BYTE*>(value), size);  // a loop would compile to memcpy, which needs the CRT
	VirtualProtect(target, size, protect, &protect);
	return true;
}

static bool Patch(DWORD address, DWORD expected, DWORD value)
{
	return Patch(address, &expected, &value, sizeof(DWORD));
}

// Retargets the call/jmp/jcc whose rel32 operand is at `address` from `target` to `hook`
static bool PatchRel32(DWORD address, DWORD target, const void* hook)
{
	return Patch(address, target - (address + 4), reinterpret_cast<DWORD>(hook) - (address + 4));
}

BOOL WINAPI DllMain(HINSTANCE, DWORD reason, LPVOID)
{
	if (reason != DLL_PROCESS_ATTACH)
		return TRUE;

	// As if started with -SPEEDCONTROL: the campaign runs at the chosen game speed instead of a fixed one, with the slider shown
	Variable<bool>(SpeedControl) = true;
	// No CD needed (retail and The First Decade exes look for a disc in a CD drive): the developer mode of -CD, with the files
	// in the game folder. -CD alone isn't enough, its search drives must be CD drives with the game's disc, hence the
	// Init_CDROM_Access patch
	Variable<bool>(OverrideSwap) = true;

#pragma pack(push, 1)
	struct { BYTE Call; DWORD Offset; BYTE Nop; } clampBoundsCall =
		{ 0xE8, reinterpret_cast<DWORD>(&Tactical_Clamp_Bounds_Hook) - (Tactical_Clamp_Bounds + 5), 0x90 };
#pragma pack(pop)

	bool ok =
		// Runs without the stock launcher: the launcher checks return true (mov al, 1; ret). The YR exe at hand already had
		// CheckProtectedData patched this way, its original bytes are assumed to be the same as RA2's
#ifdef RA2
		Patch(IsLauncherRunning, "\x53\x56\x68", "\xB0\x01\xC3", 3)
#else
		Patch(IsLauncherRunning, "\x51\x53\x56", "\xB0\x01\xC3", 3)
#endif
		&& Patch(NotifyLauncher, "\x83\xEC\x1C", "\xB0\x01\xC3", 3)
		// The First Decade's gamemd.exe has it patched as mov eax, 1; ret
		&& (Patch(CheckProtectedData, "\x83\xEC\x10", "\xB0\x01\xC3", 3)
			|| Patch(CheckProtectedData, "\xB8\x01\x00\x00\x00\xC3", "\xB8\x01\x00\x00\x00\xC3", 6))
		// Loading a save from an in-game menu keeps the current music
		&& Patch(LoadOptions_LoadFile_VTable, LoadOptions_LoadFile, reinterpret_cast<DWORD>(&LoadOptions_LoadFile_Hook))
		&& PatchRel32(Theme_Load_Call + 1, Theme_Load, &Theme_Load_Hook)
		// Saving over an existing save doesn't ask for confirmation: jz -> jmp past the "Overwrite existing save game?" box
		&& Patch(SaveOverwrite_Jz, "\x74\x6A", "\xEB\x6A", 2)
		// No "Mission Saved" box after saving: replace ShowWindow(dialog, SW_SHOW) with dropping its 2 pushed arguments,
		// then jump past the message box and the ShowWindow(dialog, SW_HIDE) after it (the dialog is already hidden)
		&& Patch(SaveDone_ShowWindow, "\xFF\xD3\x8B\xCF\xE8", "\x83\xC4\x08\xEB\x48", 5)  // add esp, 8; jmp +0x48
		// Escape closes the pause menu
		&& PatchRel32(PauseMenu_Unhandled_Jne + 2, PauseMenu_Unhandled, &PauseMenu_Command_Hook)
		&& PatchRel32(Get_Message_Call + 1, Get_Message, &Get_Message_Hook)
		&& PatchRel32(Keyboard_Escape_Call + 1, Queue_Options_Event, &Keyboard_Escape_Hook)
		// F11 = win the mission, F12 = reveal the map
		&& PatchRel32(Keyboard_Process_Call + 1, Keyboard_Process, &Keyboard_Process_Hook)
		// Crates survive loading a save: skip removing the CRATE/WCRATE overlays (hardcoded indices 0xB3/0xF2) from each loaded cell
		&& Patch(Cell_Load_Remove_Crates, "\x8B\x46", "\xEB\x1C", 2)  // jmp +0x1C past the check
		// ...and keep the loaded MapClass::Crates (multiplayer crate slots with expiry timers) instead of marking them all empty
		&& Patch(Map_NoInit_Clear_Crates, "\x8D\x86", "\xEB\x16", 2)  // jmp +0x16 past the loop
		// Double-clicking a save in the save dialog saves to it
		&& PatchRel32(Save_Dialog_Command_Call + 1, Save_Dialog_Command, &Save_Dialog_Command_Hook)
		// No CD needed, see OverrideSwap above: jne -> nop; jmp (same rel32, the jmp ends where the jne did)
		&& Patch(Init_CDROM_Access_Jne, "\x0F\x85", "\x90\xE9", 2)
		// A view larger than the map stays centred instead of jumping: sub eax, ebx; xor bl, bl; add eax, ecx -> call hook; nop
		&& Patch(Tactical_Clamp_Bounds, "\x2B\xC3\x32\xDB\x03\xC1", &clampBoundsCall, 6)
#ifdef RA2
		// StretchMovies=yes stretches the cutscenes (Bink movies) to the screen, keeping their aspect ratio
		&& PatchRel32(BinkHandle_Play_Call + 1, BinkHandle_Play, &BinkHandle_Play_Hook)
		&& PatchRel32(BinkHandle_Draw_Frame_Call + 1, BinkHandle_Draw_Frame, &BinkHandle_Draw_Frame_Hook)
#endif
		;

	if (!ok)
		MessageBoxA(nullptr, "Unexpected game executable version, fixes were not applied.", "YRFix", MB_OK | MB_ICONWARNING);
	return TRUE;
}

