// YRFix: runtime fixes for Yuri's Revenge gamemd.exe (1.001).
// gamemd.exe imports this DLL (see patch_exe.py), the hooks are installed from DllMain.

#include <windows.h>
#include <objidl.h>
#include <intrin.h>

static bool LoadingInGame;

// LoadOptionsClass::Load_File (thiscall, vtable 0x7ED2E8). It clears the "game in progress" flag at 0xA8ED5C
// before calling Load_Game, so whether the save is loaded from an in-game menu has to be captured here.
static auto const LoadOptions_LoadFile = reinterpret_cast<char(__fastcall*)(void*, void*, const char*)>(0x559D60);

static char __fastcall LoadOptions_LoadFile_Hook(void* self, void* edx, const char* file)
{
	LoadingInGame = *reinterpret_cast<bool*>(0xA8ED5C);
	char result = LoadOptions_LoadFile(self, edx, file);
	LoadingInGame = false;
	return result;
}

// ThemeClass::Load (thiscall, called from 0x67F79A) reads the saved current and queued song and starts playing them.
// When loading from an in-game menu, only consume the data and keep the current music going.
static auto const Theme_Load = reinterpret_cast<HRESULT(__fastcall*)(void*, void*, IStream*)>(0x721040);

static HRESULT __fastcall Theme_Load_Hook(void* self, void* edx, IStream* stream)
{
	if (!LoadingInGame)
		return Theme_Load(self, edx, stream);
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
		cmp edi, IDCANCEL  // edi = control ID, ebx = notification code (0)
		je resume
		push 0x4F16F1  // original target: ignore the command
		ret
	resume:
		push 0x4F151F  // Resume button (0x686) handler
		ret
	}
}

// Holding Escape alternately closed the pause menu and reopened it from the game: drop Escape's auto-repeat key downs in game.
// Get_Message (fastcall, 0x53E730) is called by the message pump at 0x5D4DA6, before IsDialogMessage and DispatchMessage.
static auto const Get_Message = reinterpret_cast<BOOL(__fastcall*)(MSG*, HWND, UINT, UINT)>(0x53E730);

static BOOL __fastcall Get_Message_Hook(MSG* msg, HWND window, UINT filterMin, UINT filterMax)
{
	BOOL result = Get_Message(msg, window, filterMin, filterMax);
	if (result && msg->message == WM_KEYDOWN && msg->wParam == VK_ESCAPE && (msg->lParam & (1 << 30))  // key was already down
		&& *reinterpret_cast<bool*>(0xA8ED5C))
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
		push 0x647040  // original call, returns to 0x55E083
		ret
	release:
		ret
	}
}

// Testing cheats, for campaign and skirmish (Session game mode 0 / 5) only, as they'd desync multiplayer games.
// Keyboard_Process (fastcall, key in ecx) is called from the main game loop at 0x55D8B4 with the pressed key: a VK_* code,
// bits 0x100/0x200/0x400 = shift/ctrl/alt, 0x800 = release.
static auto const Keyboard_Process = reinterpret_cast<void(__fastcall*)(DWORD*)>(0x55DEE0);

static void __fastcall Keyboard_Process_Hook(DWORD* key)
{
	int gameMode = *reinterpret_cast<int*>(0xA8B238);
	if (gameMode != 0 && gameMode != 5)
		return Keyboard_Process(key);

	auto player = *reinterpret_cast<BYTE**>(0xA83D4C);  // HouseClass::CurrentPlayer
	void* map = reinterpret_cast<void*>(0x87F7E8);
	DWORD pressed = *key & ~0x1000;  // the game ignores this bit too (WWKEY_VK_BIT in the C&C source)
	if (pressed == VK_F11)
	{
		// What trigger action 1 "Winner is..." does for the player's house: HouseClass::Flag_To_Win(false)
		reinterpret_cast<void(__fastcall*)(void*, void*, bool)>(0x4FC9E0)(player, nullptr, false);
	}
	else if (pressed == VK_F12)
	{
		// What trigger action 16 "Reveal all map" does (0x6DE3A8), without skipping it if the map was revealed before
		player[0x240] = true;  // map revealed flag
		reinterpret_cast<void(__fastcall*)(void*)>(0x578350)(map);  // reset cell iterator
		while (auto cell = reinterpret_cast<BYTE*>(reinterpret_cast<void*(__fastcall*)(void*)>(0x578290)(map)))  // next cell
			reinterpret_cast<void(__fastcall*)(void*, void*, void*, void*)>(0x653810)(map, nullptr, cell + 0x24, player);  // reveal cell
		reinterpret_cast<void(__fastcall*)(void*, void*, bool)>(0x4F42F0)(map, nullptr, true);  // redraw
	}
	else
		Keyboard_Process(key);
}

static bool Patch(DWORD address, const void* expected, const void* value, SIZE_T size)
{
	auto target = reinterpret_cast<BYTE*>(address);
	for (SIZE_T i = 0; i < size; i++)
		if (target[i] != static_cast<const BYTE*>(expected)[i])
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

BOOL WINAPI DllMain(HINSTANCE, DWORD reason, LPVOID)
{
	if (reason != DLL_PROCESS_ATTACH)
		return TRUE;

	bool ok =
		// Loading a save from an in-game menu keeps the current music
		Patch(0x7ED2E8, 0x559D60, reinterpret_cast<DWORD>(&LoadOptions_LoadFile_Hook))
		&& Patch(0x67F79B, 0x721040 - 0x67F79F, reinterpret_cast<DWORD>(&Theme_Load_Hook) - 0x67F79F)  // call rel32
		// Saving over an existing save doesn't ask for confirmation: jz -> jmp past the "Overwrite existing save game?" box
		&& Patch(0x559353, "\x74\x6A", "\xEB\x6A", 2)
		// No "Mission Saved" box after saving: replace ShowWindow(dialog, SW_SHOW) with dropping its 2 pushed arguments,
		// then jump past the message box and the ShowWindow(dialog, SW_HIDE) after it (the dialog is already hidden)
		&& Patch(0x559431, "\xFF\xD3\x8B\xCF\xE8", "\x83\xC4\x08\xEB\x48", 5)  // add esp, 8; jmp 0x55947E
		// Escape closes the pause menu
		&& Patch(0x4F1350, 0x4F16F1 - 0x4F1354, reinterpret_cast<DWORD>(&PauseMenu_Command_Hook) - 0x4F1354)  // jne rel32
		&& Patch(0x5D4DA7, DWORD(0x53E730 - 0x5D4DAB), reinterpret_cast<DWORD>(&Get_Message_Hook) - 0x5D4DAB)  // call rel32
		&& Patch(0x55E07F, 0x647040 - 0x55E083, reinterpret_cast<DWORD>(&Keyboard_Escape_Hook) - 0x55E083)  // call rel32
		// F11 = win the mission, F12 = reveal the map
		&& Patch(0x55D8B5, 0x55DEE0 - 0x55D8B9, reinterpret_cast<DWORD>(&Keyboard_Process_Hook) - 0x55D8B9);  // call rel32

	if (!ok)
		MessageBoxA(nullptr, "Unexpected gamemd.exe version, fixes were not applied.", "YRFix", MB_OK | MB_ICONWARNING);
	return TRUE;
}

// gamemd.exe needs something to import
extern "C" __declspec(dllexport) void Init() {}
