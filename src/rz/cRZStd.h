#pragma once
#include "game/owned.h"
#include "rz/cRZCriticalSection.h"

#include <cstdarg>
#include <cstdint>

// cRZStd (RTTI name): the framework's assertion and report object. Code builds one on the stack (or as a static, at
// 0x10cb5bc) for a source file and line, then calls one of its three virtual members (the image's vtable 0xda3e6c):
//   slot 0, Printf (varargs, so cdecl with this first): printf-style text, handed to slot 1;
//   slot 1, Assert: an assertion with that text: logged, reported and (per the flags) asked about in a message box;
//   slot 2, Report (varargs): a report line to the log service's group and level, else to the debugger output.
// The constructor (0x1bf920) is in src/rz/MiscHelpersA.cpp; the slots and their helpers are in src/rz/cRZStd.cpp
// (lane LZ, F4c). A real class since lane 261204w: our objects carry our compiler's table (OwnVTable(); a vtable pair
// with 0xda3e6c, tests/vt_pairs.cpp). The class has no destructor: the image's table has no slot for one.
//
// The flags (mFlags, set by the constructor from the mode): bit 0 asks (the message box), bit 1 reports (to the output
// streams and the debugger), bit 2 picks the framework's StdOut stream (its slot 31) over its StdErr (slot 32), bit 3
// says the assertion prints mFile as the file; bits 4-7 are the mode.
class cRZStd {
public:
    static constexpr uint32_t kVTable = 0xda3e6c;
    static constexpr uint32_t kDebugLevelRva = 0x10cb5d4; // the framework's debug level, read by every assertion
    static constexpr uint32_t kAskLockRva = 0x10cb5cc;    // the lock object held around the message box
    static constexpr uint32_t kAssertGroupRva = 0xda3f88; // "ASSERT", the assertions' log group
    static constexpr uint32_t kFlagAsk = 1;
    static constexpr uint32_t kFlagReport = 2;
    static constexpr uint32_t kFlagStdOut = 4;
    static constexpr uint32_t kFlagWithFile = 8;

    // 0x1bf920 (ret 0xc): keeps the file and line and sets mFlags from the mode: bits 1 and 3 set, bits 0 and 2 clear,
    // the mode's low nibble in bits 4-7 (the original keeps none of the old bits). A mode nibble of 8 stops there.
    // Otherwise, when the global byte at RVA 0xff246c is non-zero and the nibble is 4 or 5, bit 3 is cleared; then bit
    // 2 is set when the nibble is 4, 5 or 7; then bit 0 is set when it is 0, 1, 2 or 6.
    cRZStd(uint32_t mode, const char *file, uint32_t line);

    // Slot 0, 0x1bfca9: with a format, the text (1 KB, _vsnprintf_l) goes to Assert through the vtable and its answer
    // is returned; without one, 0.
    virtual int32_t __cdecl Printf(const char *format, ...);
    // Slot 1, 0x1bf9c4 (ret 4): the assertion. Returns 0 (go on), 1 (break: the box's Abort or any other answer) or 2
    // (ignore from now on: bits 0 and 1 cleared).
    virtual int32_t Assert(const char *text);
    // Slot 2, 0x1bfb92: a report line in `group` at `level`; returns 0.
    virtual int32_t __cdecl Report(const char *group, int32_t level, const char *format, ...);

    uint32_t Mode() const { return (mFlags >> 4) & 0xf; }

    // Our compiler's table, the one our objects carry (src/rz/cRZStd.cpp names it).
    static const void *OwnVTable();

    const char *mFile; // +4: the source file's name, as given to the constructor
    uint32_t mLine;    // +8: the source line, as given to the constructor
    uint32_t mFlags;   // +0xc: a byte (the upper bits are cleared), see the constructor
};
static_assert(sizeof(cRZStd) == 0x10, "cRZStd layout");

extern "C" const OwnedVTable ts2_cRZStd_vftable;
inline const void *cRZStd::OwnVTable() { return &ts2_cRZStd_vftable; }
// The slots' cells (lane FA): the debug level every assertion reads (0 at load: .bss), the lock held around the message
// box (a cRZCriticalSection built by XC slot 9, 0x13836f, and destroyed by its atexit entry 0xd90741) and the
// assertions' log group, "ASSERT".
TS2_OWNED_STATIC(int32_t, 10cb5d4);
TS2_OWNED_STATIC(cRZCriticalSection, 10cb5cc);
TS2_OWNED_STATIC(const char, da3f88)[];

namespace rzstd {

// 0x1c00a8 (__cdecl): the text to the log service (its slot 28: file, line, group, level, format, args) when the
// service's enabled object (asked for as 0x287fb697) says so (its slot 6); a level of -1 is taken from the mode (0, 1,
// 2, 6: 2; 3: 3; 4: 6; 5, 7: 5; others stay -1). *pending is cleared when the service took it.
void __cdecl LogLine(const char *group, int32_t level, uint32_t mode, const char *format, va_list args, const char *file,
                     uint32_t line, uint8_t *pending);
// 0x1bff41 (__cdecl): "file (line): text" (or the text) to `stream`'s slot 14; when there is none or it declines, to
// the debugger (cRZTextODSStream) and, when RZSTD_OUTPUT_FILE_PATH names a file, appended to it after
// RZSTD_OUTPUT_PREFIX.
void __cdecl Output(void *stream, const char *text, const char *file, uint32_t line);
// 0x1bfce6 (__cdecl): the "Assert failed" message box (Abort / Retry / Ignore) owned by `window`. Returns 1 (Abort,
// or any other answer), 0 (Retry) or 2 (Ignore).
int32_t __cdecl AskBox(void *window, const char *text, const char *file, uint32_t line);
// 0x1bfe0c (__cdecl): AskBox under the lock at 0x10cb5cc, between the framework's assert-begin and assert-end
// messages (sent through its message server), owned by the main window when that belongs to this thread.
int32_t __cdecl AskWithFramework(void *framework, const char *text, const char *file, uint32_t line);
// 0x1b14b2 (__cdecl): GetEnvironmentVariableA through the game's import slot.
uint32_t __cdecl EnvironmentText(const char *name, char *buffer, uint32_t size);
// 0x1bfc9c (__cdecl): OutputDebugStringA(text); returns 1 (the slots' catch(...) handlers).
uint8_t __cdecl DebugText(const char *text);

} // namespace rzstd
