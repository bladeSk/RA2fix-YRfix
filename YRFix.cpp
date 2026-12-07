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
		&& Patch(0x4F1350, 0x4F16F1 - 0x4F1354, reinterpret_cast<DWORD>(&PauseMenu_Command_Hook) - 0x4F1354);  // jne rel32

	if (!ok)
		MessageBoxA(nullptr, "Unexpected gamemd.exe version, fixes were not applied.", "YRFix", MB_OK | MB_ICONWARNING);
	return TRUE;
}

// gamemd.exe needs something to import
extern "C" __declspec(dllexport) void Init() {}
