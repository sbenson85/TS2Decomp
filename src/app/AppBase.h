#pragma once
#include "game/owned.h"
#include "rz/cGZAllocatorService.h"
#include "rz/cRZString.h"

#include <cstdint>
#include <set>
#include <string>

// The helpers of the application object (cTSAppFW, constructor 0xc26147; RVAs 1.18.0.187).
// The bases are gz::cGZApp and ts::cTSAppCommonImpl (ts/cTSAppFWShape.h); the constructor and destructor chain
// are in app/AppCtor.h, the exception reporter (and its small setters) in app/ExceptionReporter.h.
//
// cTSAppFW's layout (from the constructor): +0 cGZApp (cRZSystemService, with the cIGZApp face at
// +0x1c and its name string at +0x20), +0x40 cITSAppFW face, +0x44 cTSAppCommonImpl, +0x5c
// cIGZMessageTarget2 face, +0x60 a pointer cleared by the constructor, +0x64 a std::set<uint32_t>
// of ids, +0x6c.. flag bytes, +0x74 and +0x78.. mutex pointer and a list, +0x98 the exception
// reporter object (size 0x1ac), +0x244 a cRZString and +0x264 three flag bits.

// IsDebuggerPresent, looked up from kernel32 on the first call (DebuggerPresentCached).
TS2_OWNED_STATIC(void *, 10cb074);  // its address, null until looked up
TS2_OWNED_STATIC(uint8_t, 10cb078); // the cached answer

namespace appbase {

// 0x1bd019 (__cdecl, no arguments): whether IsDebuggerPresent can be had from kernel32 and says yes.
// The first call looks the function up (LoadLibraryA, GetProcAddress, FreeLibrary) and keeps the
// pointer (0x10cb074) and the answer (0x10cb078); later calls only read the answer. Only al is defined.
uint8_t __cdecl DebuggerPresentCached();

// The hook-ABI forwarders of the application's helper functions (__thiscall as __fastcall).
struct AppBaseAdapters {
    // 0x1c3cb0 (__thiscall, ret 4): whether the string equals the C string (same length and bytes).
    // Only al is defined.
    static uint8_t __fastcall StringEqualsCString(const std::string *self, void *, const char *text);
    // 0x1c02fb (__thiscall): constructs an empty std::set<uint32_t> in raw memory (head node allocated),
    // returns it. 0x1c02e4, the same without the return, is a library match (no entry).
    static std::set<uint32_t> *__fastcall ConstructIdSet(std::set<uint32_t> *self, void *);
    // 0x1c04a4 (__thiscall, ret 4): inserts the id; returns whether it was new (al only).
    static uint8_t __fastcall InsertId(std::set<uint32_t> *self, void *, uint32_t id);
};

} // namespace appbase
