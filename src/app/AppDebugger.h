#pragma once
#include "rz/cGZAllocatorService.h"
#include "game/owned.h"
#include "gz/cGZLogParser.h"
#include "rz/cRZString.h"

#include <cstdint>

// The log/debug setup of AddApplicationServicesHere (0xc267fb): 0xc29d5a configures the log service
// (nGZLog::cService, asked for from the framework by 0x1bf8fb), registers the two std adapters (nGZLog::cRZStdAdapter) and the
// caption back end with it, creates the cheat console service, and loads the log-settings cheat files.
// RVAs are 1.18.0.187; slot N of a vtable is at byte offset 4N.
namespace nGZLog {
class cIService;
}

namespace appdebugger {

// ---- 0x1bf8fb: the log service holder ----
//
// A one-pointer local that holds the log service. 0x1bf8fb (__thiscall, returns this) clears it and, when
// the framework exists, asks it (slot 5) for the service with ids 0x09b69c4e and 0x09b69c46. Releasing
// it is the allocator holder's release (0x1be5d1, Release inside catch(...) built /EHa).
struct LogServiceHolder {
    static constexpr uint32_t kServiceId = 0x09b69c4e;
    static constexpr uint32_t kInterfaceId = 0x09b69c46;

    nGZLog::cIService *mService; // the log service

    LogServiceHolder *Acquire(); // 0x1bf8fb
    void Release();              // 0x1be5d1 (the same body as AllocatorServiceHolder::Release)
};
static_assert(sizeof(LogServiceHolder) == 4, "LogServiceHolder layout");

// 0x1b9cad (__cdecl, one argument): stores GetCurrentThreadId() through the pointer.
void __cdecl StoreCurrentThreadId(uint32_t *out);

// ---- the allocator service's cached pointer (game statics 0x10c95d4 / guard 0x10c95d8) ----
//
// The same cache FreeThroughAllocatorService (0x197100) fills on first use: the allocator service from
// GetAllocatorService, in a function-local static.
//
// 0x1e7190 (__stdcall, ret 8; the pushed `this` register is not used): allocates count * 0x20 bytes
// through the cached service's slot 3. The second argument is unused. Used for the nodes of
// std::list<std::string> (0x20 bytes: next, prev, a std::string).
void *__stdcall AllocateListNodes(uint32_t count, uint32_t unused);
// 0x152b80 (__cdecl, three arguments; the first and third are unused): frees the second through the
// cached service's slot 4 (a std::string buffer in the callers' calls).
void __cdecl FreeStringBuffer(void *unusedA, void *mem, uint32_t unusedC);
// 0x1d5ea0 (__cdecl, two arguments: the list header and its sentinel node): destroys a
// std::list<std::string>'s nodes (the sentinel stays). The last node's next is cleared, then every node
// from the sentinel's next on gets its string emptied (buffer freed through 0x152b80 when it is
// heap-allocated) and is freed through 0x197100.
struct ListHeader {
    void *mHead; // the sentinel node
    uint32_t mSize;
};
void __cdecl DestroyStringListNodes(ListHeader *list, void *sentinel);

// ---- the log-settings cheat files ----
//
// The game's global at 0x1107510 is the log parser (nGZCommandParser::cGZLogParser, gz/cGZLogParser.h).

} // namespace appdebugger

TS2_OWNED_STATIC(nGZCommandParser::cGZLogParser, 1107510);

namespace appdebugger {

inline nGZCommandParser::cGZLogParser &CheatGlobal() { return ts2_rva_1107510; }

// 0xcb0690 (__cdecl): reads the string option 0x4d4896ba from the application's common implementation
// into a local, sets the global's name to it, loads the services.
void __cdecl PrepareCheatGlobal();
// 0xcaf060 (__cdecl, one argument: a cRZString): when the file exists, PrepareCheatGlobal, then
// the global runs the file.
void __cdecl LoadCheatFile(const cRZString *path);
// 0xcaf090 (__cdecl, no arguments): lists the application's paths (CommonImpl slot 5, id 0xcc9f7591),
// loads "LogSettings.cheat" from the first of them that has it, then "UserLogSettings.cheat" the same way,
// and frees the list.
void __cdecl LoadLogSettingsCheats();

// ---- 0xc29d5a: the log setup (__cdecl, no arguments) ----
void __cdecl SetupLogging();

} // namespace appdebugger
