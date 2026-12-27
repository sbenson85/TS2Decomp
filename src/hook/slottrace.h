#pragma once
// The runtime receiver map (a diagnostic for the conversion sweep; tools/slotrecv.py, docs/coverage.md): for every vtable
// call by slot number our code makes in a game run, where in our source the call is and which class the receiver really
// was. Only in a build configured with -DTS2_SLOTTRACE=ON (CMakeLists.txt; its own build folder): src/game/vtable.h
// includes this header then, and in every other build `SlotObject` is a plain `const void *` and none of this exists.
//
// How a call carries its place: the slot-call helpers (VirtualCall, RawSlot, VirtualSlot, As, and the file-local
// helpers whose object parameter is a SlotObject / MutableSlotObject) take the object as a SlotObject, built implicitly
// from the pointer at the call with std::source_location::current() as a defaulted constructor argument, so each call
// expression records its own file, line and column (MSVC: the column of the object argument) and no call site changes.
// A helper that passes its SlotObject on to another keeps the outer call's place.
//
// Recording (armed by TS2HOST_SLOTTRACE in the host, by ArmSlotTrace in a test; unarmed: one predictable branch): before
// the call, the receiver's first word is read; when it lies inside the armed range (the game image: a vtable of
// db/classes.jsonl), the tuple (file, line, column, slot, vtable rva) is entered once in a fixed-size open-addressing
// table (an interlocked claim, no lock, no allocation, no file I/O on the call path). When it lies inside the host range
// instead (ts2host.exe, the module holding the recorder: a vtable of one of our own C++ classes), the tuple is entered the
// same way with the vtable's offset from the host's base and kHostBit set in its rva word (one table: a tag bit, not a
// second table). The word read is the vtable the call uses: for a class with several bases, the pointer the call passes
// is the base subobject's, so its first word is that base's vtable (MSVC's `??_7Class@@6BBase@@@`). A first word outside
// both ranges (test fakes, stack or heap tables, freed memory) is only counted. As<Iface>(p), a named view, is recorded
// with slot -1 (kViewSlot), from a non-null pointer only, read under SEH: a view need not be called.
//
// Memory: one static table of kEntries (2^19) entries of 20 bytes plus a 4-byte order list, 12 MB in all, decided at build
// time; nothing is allocated per call or per flush and nothing grows with the session. At most kMaxTuples (2^18, half the
// table, so probes stay short) distinct tuples are kept (src/ has about 11,100 slot calls; one scripted scenario gave 9,900 tuples at 2,400 of them, so a long manual session
// could pass 2^16); a new
// tuple past that, or one that finds no free entry in kProbes probes, is counted as dropped and the game carries on.
//
// ts2slottrace-<yyyymmdd-hhmmss>-<pid>.txt (beside ts2host.log, one file per run: a second session never overwrites the
// first). Every 500 ms a thread of its own appends the tuples entered since the last flush and rewrites the first line in
// place, so a crash loses at most the last half second:
//   # ts2slottrace 3 tuples <n> foreign <n> dropped <n> table <n> max <n> host <stamp>
//                                                    the header, the counters so far (fixed width): tuples recorded,
//                                                    calls whose receiver's first word was outside the image and the
//                                                    host, tuples lost to a full table (non-zero: the run was truncated);
//                                                    then the host exe's PE TimeDateStamp (hex), which is the
//                                                    "Timestamp is" of the linker map of the same link (tools/slotrecv.py
//                                                    takes host classes only from a map whose stamp matches)
//   F <id> <path>                                    a source file as the compiler named it (an absolute path)
//   C <file id> <line> <column> <slot> <vtable rva>  one distinct image receiver class at one call (hex rva, slot -1: a
//                                                    view)
//   H <file id> <line> <column> <slot> <offset>      one distinct host receiver class at one call: its vtable's offset
//                                                    from the host's load base (hex; + the map's preferred load address
//                                                    is the map's Rva+Base of a `??_7...` symbol)
// Version 2 files (before H lines and the host stamp) have the same C and F lines.
#include <cstdint>
#include <source_location>

namespace slottrace {

constexpr int kViewSlot = -1;
// Set in a tuple's rva word (Visit, Record) when the vtable is the host's: the low bits are its offset from the host base.
// Image rvas are far below it (the game image is about 12 MB).
constexpr uint32_t kHostBit = 0x80000000u;

extern bool gArmed;

// Out of line (src/hook/slottrace.cpp): enters the receiver's class at this place, or counts it.
void Hit(const void *object, int slot, const std::source_location &where);
void HitView(const void *object, const std::source_location &where);

// The object parameter of the slot-call helpers in this build: the pointer and the place of the call expression.
class SlotObject {
public:
    SlotObject(const volatile void *object, std::source_location where = std::source_location::current()) noexcept
        : mObject(const_cast<const void *>(object)), mWhere(where)
    {
    }
    SlotObject(decltype(nullptr), std::source_location where = std::source_location::current()) noexcept
        : mObject(nullptr), mWhere(where)
    {
    }
    // What a helper's body does with its object (passes it to a function pointer, compares it) sees the pointer.
    operator void *() const noexcept { return const_cast<void *>(mObject); }
    const void *Get() const noexcept { return mObject; }
    const std::source_location &Where() const noexcept { return mWhere; }

private:
    const void *mObject;
    std::source_location mWhere;
};

// Records the receiver of a slot call (before the call: the receiver may die in it) and gives the pointer back.
__forceinline const void *Note(const SlotObject &object, int slot)
{
    if (gArmed) Hit(object.Get(), slot, object.Where());
    return object.Get();
}

__forceinline const void *NoteView(const SlotObject &object)
{
    if (gArmed) HitView(object.Get(), object.Where());
    return object.Get();
}

// The recorder's control (the host: StartSlotTrace; tests: Arm, ArmHost, Disarm). The armed range is [lo, lo + size):
// a receiver whose first word lies in it is recorded with rva = word - lo. The host range (ArmHost; none until it is
// called) is [hostLo, hostLo + hostSize): a receiver whose first word lies there and not in the armed range is recorded
// with rva = (word - hostLo) | kHostBit.
struct Counts {
    uint32_t tuples;
    uint32_t foreign;
    uint32_t dropped;
};
constexpr uint32_t kEntries = 1u << 19;   // the table's entries (static: 10 MB, plus 2 MB for the order list)
constexpr uint32_t kMaxTuples = 1u << 18; // distinct tuples kept; later new ones are dropped (counted)
bool Arm(uintptr_t lo, uint32_t size); // false: an empty range
void ArmHost(uintptr_t lo, uint32_t size); // the host range (size 0: none; a size of kHostBit or more is cut to below it)
void Disarm();                         // stops recording, forgets the host range and empties the table (tests)
Counts Read();
// Visits every recorded tuple (file as the compiler named it; rva with kHostBit: a host offset); returns how many.
using Visitor = void (*)(void *context, const char *file, uint32_t line, uint32_t column, int slot, uint32_t rva);
uint32_t Visit(Visitor visitor, void *context);
// Enters one tuple as a call would (tests: filling the table without kMaxTuples call sites).
void Record(const char *file, uint32_t line, uint32_t column, int slot, uint32_t rva);

} // namespace slottrace

using SlotObject = slottrace::SlotObject;
using MutableSlotObject = slottrace::SlotObject;

// The host's start-up (host/main.cpp): with TS2HOST_SLOTTRACE set, arms the recorder on the image and on the host module
// (the exe holding this function) and starts the thread that writes <dir>ts2slottrace-<start>-<pid>.txt. Returns a line
// for the host's log, or nullptr when off.
const char *StartSlotTrace(uint8_t *base, uint32_t imageSize, const wchar_t *dir);
