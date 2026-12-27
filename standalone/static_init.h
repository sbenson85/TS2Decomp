#pragma once
// The static initialisers an exe of ours has to run itself, and what became of the rest.
//
// The game's start runs 793 static initialisers in one fixed order before WinMain (docs/subsystems/startup.md). In our exe
// nearly all are the constructors of the statics in standalone/owned_statics*. Those of lane HT (src/app/StaticInitHT.cpp)
// are the exceptions worth a list: a hosted game runs each in the image's storage, and an object that our sources only know
// as raw storage (`uint8_t[]`) gets no constructor here from anything, so its first user would find zeros.
// InitialiseStatics() builds those, in the game's order; kStaticInitAudit says of every one of the 25 entries where it went
// (tests/com_directors.cpp checks the list against the host's table: a new entry has to be judged here too).
// It also stores the one value of lane HF's entries (src/app/StaticInitContainers.cpp) that has to be computed at the start.
#include "app/StaticInitContainers.h"
#include "app/StaticInitHT.h"
#include "audio/EaSoundMixerState.h"
#include "rz/COMDirectors.h"
#include "rz/cRZCallbackTimer.h"
#include "rz/cRZThread.h"
#include "ts/cTSMotives.h"

#include <cstdint>
#include <cstdlib>
#include <iterator>
#include <memory>
#include <new>

namespace standalone {

enum class StaticHome : uint8_t {
    BuiltHere,   // raw storage: InitialiseStatics() constructs it
    OurStatic,   // a static of its real type in standalone/, constructed and destroyed as one
    ExitOnly,    // the game's entry only registers clean-up: a module handle or table filled on first use, which the end of
                 // the process releases
    Replaced,    // our code has a static of its own (or the CRT's) in its place and never reads the game's
    HostedOnly,  // only the image's code uses it
};

struct StaticAudit {
    uint16_t slot;    // in the game's order
    uint32_t storage; // RVA
    StaticHome home;
    const char *what;
};

constexpr StaticAudit kStaticInitAudit[] = {
    {3, 0x10cb098, StaticHome::OurStatic, "the general allocator (owned_statics.cpp, before every other static: init_seg(lib))"},
    {8, 0x10cb5bc, StaticHome::HostedOnly, "a cRZStd for the image's assertions: our code builds its own where it asserts"},
    {11, 0x10df6cc, StaticHome::Replaced, "the STL's classic locale: our CRT has its own"},
    {12, 0x1103054, StaticHome::OurStatic, "the memory report's heaps"},
    {99, 0x10cb000, StaticHome::ExitOnly, "the DbgHelp entry points"},
    {100, 0x10caff4, StaticHome::ExitOnly, "psapi.dll"},
    {101, 0xff2464, StaticHome::HostedOnly, "a cGZDefaultAllocator, constant until exit: nothing of ours reads it"},
    {135, 0x10cca58, StaticHome::OurStatic, "the animation tracks' 401 records"},
    {136, 0x10d8c94, StaticHome::OurStatic, "the names an animation dump is limited to"},
    {137, 0x10d8ca0, StaticHome::OurStatic, "the names an animation trace is limited to"},
    {166, 0x10d9114, StaticHome::OurStatic, "the neighbourhood cars' tracks"},
    {218, 0x10da808, StaticHome::BuiltHere, "the motives' 14 curve sets"},
    {220, 0x10da9f4, StaticHome::OurStatic, "the behaviour debugger's breakpoints"},
    {223, 0x10dab00, StaticHome::OurStatic, "the neighbourhood terrain's paints"},
    {224, 0x10daae8, StaticHome::OurStatic, "the neighbourhood terrain's types"},
    {233, 0x1014a18, StaticHome::HostedOnly, "SimDoNodeActionLog: cTSSimSystem only hands its address on"},
    {502, 0x10e6930, StaticHome::ExitOnly, "the Intel JPEG library"},
    {523, 0x10f4f20, StaticHome::OurStatic, "the HTML documents' bullets, whose destructor releases the pictures"},
    {525, 0x10f4fc0, StaticHome::HostedOnly, "a module handle only the image's code fills"},
    {527, 0x10f4ff0, StaticHome::OurStatic, "the pending name lookups"},
    {529, 0x10f4fdf, StaticHome::HostedOnly, "the name lookups' worker threads, stopped at exit by address (WorkerThreads::Shutdown); only Lookup with a target starts them, which no caller of ours does yet"},
    {536, 0x10f59e8, StaticHome::BuiltHere, "the callback timers' default thread"},
    {564, 0x1069ffc, StaticHome::Replaced, "the scene tree's default filter, stateless: ours is a static of cCompositionTreeIterators.cpp"},
    {640, 0x1077cf8, StaticHome::HostedOnly, "a stateless object of the image's code"},
    {766, 0x10fff78, StaticHome::BuiltHere, "the MadCow COM director"},
};

// Builds `count` objects of type T in raw storage, and destroys them, last first, at exit.
template <class T, size_t Bytes> void BuildInPlace(uint8_t (&storage)[Bytes])
{
    static_assert(Bytes % sizeof(T) == 0);
    static T *const first = reinterpret_cast<T *>(storage);
    static constexpr size_t kCount = Bytes / sizeof(T);
    for (size_t i = 0; i < kCount; ++i) ::new (first + i) T;
    std::atexit([] {
        for (size_t i = kCount; i != 0;) std::destroy_at(first + --i);
    });
}

// The entries that are BuiltHere, in the game's order, so that the exit handlers destroy them in the game's order too.
// Called once by every way into the program, before anything of the game; a second call does nothing. Returns how many
// entries of the list it ran.
inline unsigned InitialiseStatics()
{
    static bool done = false;
    if (done) return 0;
    done = true;
    BuildInPlace<staticinit::MotiveCurveSet>(ts2_rva_10da808); // 218
    BuildInPlace<cRZCallbackThread>(ts2_rva_10f59e8);          // 536
    isnd::DecoderCpuFeatures() = staticinit::DetectCpuFeatures(); // 765, lane HF's: the XA decoder uses SSE by it
    comdir::InitMadCow();                                      // 766
    return 3;
}

constexpr unsigned BuiltHereCount()
{
    unsigned count = 0;
    for (const StaticAudit &entry : kStaticInitAudit) count += entry.home == StaticHome::BuiltHere;
    return count;
}
static_assert(BuiltHereCount() == 3, "InitialiseStatics() builds each entry marked BuiltHere");

} // namespace standalone
