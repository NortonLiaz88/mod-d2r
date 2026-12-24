// Game.exe loads version.dll from its own folder first. This file passes every call on to the one in Windows.
#include <windows.h>

#include <cwchar>

static const char* const NAMES[] = {
#define FORWARD(index, name) #name,
#include "version_functions.inc"
#undef FORWARD
};

extern "C" {
FARPROC g_versionFunctions[sizeof(NAMES) / sizeof(*NAMES)];

// Keeps the arguments on the stack as they are, so that it works for any function.
__attribute__((used)) void __cdecl LoadVersionFunction(int index) {
	static HMODULE library = nullptr;
	if (!library) {
		wchar_t path[MAX_PATH + 16];
		GetSystemDirectoryW(path, MAX_PATH);
		wcscat(path, L"\\version.dll");
		library = LoadLibraryW(path);
	}
	g_versionFunctions[index] = library ? GetProcAddress(library, NAMES[index]) : nullptr;
}

#define FORWARD(index, name)                              \
	__attribute__((naked)) void Forward_##name() {        \
		asm("cmpl $0, _g_versionFunctions+4*" #index "\n" \
		    "jne 1f\n"                                    \
		    "pushl $" #index "\n"                         \
		    "call _LoadVersionFunction\n"                 \
		    "addl $4, %esp\n"                             \
		    "1: jmp *_g_versionFunctions+4*" #index "\n"); \
	}
#include "version_functions.inc"
#undef FORWARD
}
