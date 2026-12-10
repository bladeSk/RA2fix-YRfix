// YRFix.exe (RA2Fix.exe when built with RA2 defined): starts gamemd.exe (game.exe) from its own folder with the given arguments
// and makes it load YRFix.dll (RA2Fix.dll) before its entry point runs. Win9x has no VirtualAllocEx/CreateRemoteThread, so the
// entry point is temporarily replaced by a stub that loads the DLL and loops, then restored once the loop is reached.

#include <windows.h>
#include <intrin.h>

#ifdef RA2
#define GAME "game.exe"
#define DLL "RA2Fix.dll"
const DWORD Entry = 0x785AA0;
#else
#define GAME "gamemd.exe"
#define DLL "YRFix.dll"
const DWORD Entry = 0x7CD80F;
#endif

#pragma pack(push, 1)
struct Stub
{
	BYTE Push = 0x68;  // push offset Dll
	DWORD DllAddress;
	BYTE MovEax = 0xB8;  // mov eax, LoadLibraryA
	DWORD LoadLibraryAddress;
	WORD CallEax = 0xD0FF;
	WORD Loop = 0xFEEB;  // jmp $
	char Dll[sizeof(DLL)] = DLL;
};
#pragma pack(pop)

static void Fail(const char* message)
{
	MessageBoxA(nullptr, message, DLL, MB_OK | MB_ICONERROR);
	ExitProcess(1);
}

extern "C" void WINAPI Main()
{
	// The game's path in the loader's folder, and the folder (as the current directory)
	char path[MAX_PATH + sizeof(GAME)], folder[MAX_PATH];
	DWORD length = GetModuleFileNameA(nullptr, path, MAX_PATH);
	while (length && path[length - 1] != '\\')
		length--;
	lstrcpyA(path + length, GAME);
	lstrcpynA(folder, path, length + 1);

	// The game's quoted path, then the loader's arguments
	const char* args = GetCommandLineA();
	for (bool quoted = false; *args && (quoted || *args != ' '); args++)
		if (*args == '"')
			quoted = !quoted;
	char commandLine[sizeof(path) + 1024];  // the stack frame must stay below 4 KB, or it needs __chkstk from the CRT
	lstrcpyA(commandLine, "\"");
	lstrcatA(commandLine, path);
	lstrcatA(commandLine, "\"");
	lstrcpynA(commandLine + lstrlenA(commandLine), args, 1024);

	STARTUPINFOA startup;
	__stosb(reinterpret_cast<BYTE*>(&startup), 0, sizeof(startup));  // = {} would compile to memset, which needs the CRT
	startup.cb = sizeof(startup);
	PROCESS_INFORMATION process;
	if (!CreateProcessA(path, commandLine, nullptr, nullptr, FALSE, CREATE_SUSPENDED, nullptr, folder, &startup, &process))
		Fail("Couldn't start " GAME ".");

	Stub stub;
	stub.DllAddress = Entry + FIELD_OFFSET(Stub, Dll);
	stub.LoadLibraryAddress = reinterpret_cast<DWORD>(GetProcAddress(GetModuleHandleA("kernel32.dll"), "LoadLibraryA"));
	BYTE original[sizeof(stub)];
	auto entry = reinterpret_cast<void*>(Entry);
	if (!ReadProcessMemory(process.hProcess, entry, original, sizeof(original), nullptr)
		|| !WriteProcessMemory(process.hProcess, entry, &stub, sizeof(stub), nullptr))
	{
		TerminateProcess(process.hProcess, 1);
		Fail("Couldn't patch " GAME ".");
	}
	FlushInstructionCache(process.hProcess, entry, sizeof(stub));

	// Run until the stub's loop: the game's own DLLs are loaded, then LoadLibraryA runs DllMain (which may show a warning)
	CONTEXT context;
	context.ContextFlags = CONTEXT_FULL;
	for (;;)
	{
		ResumeThread(process.hThread);
		if (WaitForSingleObject(process.hProcess, 10) != WAIT_TIMEOUT)
			Fail(GAME " quit while starting.");
		SuspendThread(process.hThread);
		if (GetThreadContext(process.hThread, &context) && context.Eip == Entry + FIELD_OFFSET(Stub, Loop))
			break;
	}
	if (!context.Eax)
	{
		TerminateProcess(process.hProcess, 1);
		Fail("Couldn't load " DLL ".");
	}

	// Restore the entry point and start the game from it (the stub left the stack and the non-volatile registers as they were)
	WriteProcessMemory(process.hProcess, entry, original, sizeof(original), nullptr);
	FlushInstructionCache(process.hProcess, entry, sizeof(original));
	context.Eip = Entry;
	SetThreadContext(process.hThread, &context);
	ResumeThread(process.hThread);
	CloseHandle(process.hThread);
	CloseHandle(process.hProcess);
	ExitProcess(0);
}
