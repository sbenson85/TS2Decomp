#pragma once
// What the music tests share (tests/ts_audio_music_manager.cpp, audio_music_*.cpp): text in the event log, the report
// lines by content, our classes' tables for the vtable pairs, and slots of a game table replaced for a scope.
#include "audio/cTSAudioEvent.h"
#include "game/game.h"
#include "impfx.h"
#include "rz/RZFixedAllocator.h"
#include "rz/cRZRandom.h"
#include "rz/cRZStd.h"
#include "rz/cRZString.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include <intrin.h>
#include <windows.h>

#include <cstdarg>
#include <cstdint>
#include <cstring>
#include <new>
#include <string>

namespace musicfx {

using svcfx::Blob;
using svcfx::Ev;
using svcfx::P;

inline uint32_t Bits(float f)
{
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
}

inline void Text(Blob &b, const std::string &s)
{
    b.push_back(uint32_t(s.size()));
    for (char c : s) b.push_back(uint8_t(c));
}
inline void Text(Blob &b, const char *s)
{
    if (!s) return b.push_back(0xdead0004);
    Text(b, std::string(s));
}
// A string object: whether its table is the string's (either side's), its count, its text.
inline void Text(Blob &b, const cRZString *s)
{
    if (!s) return b.push_back(0xdead0003);
    b.push_back(vtpair::IsTable(s->mVTable, 0xd9b470) ? 0x5770 : 0xbad);
    b.push_back(s->mRefCount);
    Text(b, s->mString);
}
template <class T> void EvText(const T &text) { Text(svcfx::gEv, text); }

// An object a line starts with: its record, or what the test calls it (one the code under test made).
inline uint32_t (*gObjectName)(const void *) = nullptr;
inline uint32_t ObjectName(const void *object) { return gObjectName ? gObjectName(object) : svcfx::Norm(P(object)); }

// The report line: cRZStd's slot 2 (cdecl: the object, channel, level, format, arguments). File, channel and format are
// logged as text; the arguments as the format's conversions say.
inline void __cdecl LogLine(cRZStd *self, const char *channel, uint32_t level, const char *format, ...)
{
    Ev(0x10600);
    EvText(static_cast<const char *>(self->mFile));
    Ev(self->mLine);
    EvText(channel);
    Ev(level);
    EvText(format);
    va_list args;
    va_start(args, format);
    for (const char *c = format; *c; ++c) {
        if (*c != '%') continue;
        while ((c[1] >= '0' && c[1] <= '9') || c[1] == '.') ++c;
        ++c;
        if (c == format + 3 && !std::strncmp(format, "%08x : ", 7)) Ev(ObjectName(va_arg(args, const void *)));
        else if (*c == 's') EvText(va_arg(args, const char *));
        else if (*c == 'f') Ev(Bits(float(va_arg(args, double))));
        else if (*c == '%') continue;
        else Ev(va_arg(args, uint32_t));
    }
    va_end(args);
}

// One slot of a game table replaced for a scope.
struct VtablePatch {
    void **slot;
    void *saved;
    VtablePatch(uint32_t vtable, unsigned index, void *stand) : slot(GameAddress<void *>(vtable + index * 4))
    {
        DWORD old;
        VirtualProtect(slot, 4, PAGE_READWRITE, &old);
        saved = *slot;
        *slot = stand;
    }
    ~VtablePatch() { *slot = saved; }
    VtablePatch(const VtablePatch &) = delete;
    VtablePatch &operator=(const VtablePatch &) = delete;
};

// Both sides' report lines go to LogLine while this lives.
struct ReportLog {
    VtablePatch game{cRZStd::kVTable, 2, reinterpret_cast<void *>(&LogLine)};
    vtpair::MirrorSlots ours{cRZStd::kVTable, GameAddress<void *>(cRZStd::kVTable), {2}};
};

// The game's operator new / delete run ours, so that what one side makes the other can free.
// gZeroedSize: the game's blocks of that size start as zeros, for a class whose constructor leaves a word unwritten that ours
// sets (a DEVIATION(init) in the source); ours never pass here.
inline size_t gZeroedSize = 0;
inline void *__cdecl GameNew(size_t n)
{
    void *const block = ::operator new(n);
    if (n == gZeroedSize) std::memset(block, 0, n);
    return block;
}
inline void __cdecl GameDelete(void *p) { ::operator delete(p); }
inline void __cdecl GameDeleteSized(void *p, size_t) { ::operator delete(p); }
struct GameHeap {
    ~GameHeap() { gZeroedSize = 0; }
    shape::CodePatch make{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch free{0x82540f, shape::CodeOf(&GameDelete)}; // also delete[]
    shape::CodePatch freeSized{0x824624, shape::CodeOf(&GameDeleteSized)};
};

// The generator's seed, asked of the clock by both sides: a constant, logged with the site that asked.
inline constexpr uint32_t kClockSeed = 0x1234567;
inline uint32_t ClockSeed(int, uint32_t site)
{
    Ev(site);
    return kClockSeed;
}
inline cRZRandom *__fastcall StandRandom(cRZRandom *random, void *, uint32_t seed)
{
    Ev(P(_ReturnAddress()) - P(GameAddress<void>(0)));
    *random = {seed == UINT32_MAX ? kClockSeed : seed, int32_t(kClockSeed), 0};
    return random;
}
struct Seeds {
    shape::CodePatch game{0x1b8bc8, shape::CodeOf(&StandRandom)};
    decltype(gRZRandomClockSeedOverride) saved = gRZRandomClockSeedOverride;
    Seeds() { gRZRandomClockSeedOverride = &ClockSeed; }
    ~Seeds() { gRZRandomClockSeedOverride = saved; }
};

// An import of the image that goes to Windows for a scope (cRZFileName completes a path with some that only read).
struct RealImport {
    void **at;
    void *saved;
    explicit RealImport(const char *name) : at(GameAddress<void *>(impfx::FindImport(name))), saved(*at)
    {
        *at = reinterpret_cast<void *>(GetProcAddress(GetModuleHandleA("kernel32.dll"), name));
    }
    ~RealImport() { *at = saved; }
    RealImport(const RealImport &) = delete;
    RealImport &operator=(const RealImport &) = delete;
};

// ---- the event pool (real pages; tests/ts_audio_ambience_manager.cpp) ----
inline constexpr uint32_t kPageSize = 4096;
inline constexpr uint32_t kPages = 256;
inline constexpr uint32_t kBlocks = 78;
inline uint8_t *gPages;
inline uint32_t gNextPage, gHighPage;
inline RZFixedPage *Page(uint32_t i) { return reinterpret_cast<RZFixedPage *>(gPages + kPageSize * i); }
inline RZFixedPage *ChainPage(uint32_t p)
{
    RZFixedPage *page = Page(p);
    uint8_t *first = nullptr;
    for (uint32_t k = kBlocks; k-- > 0;) {
        uint8_t *block = gPages + kPageSize * p + 16 + k * 0x34;
        *static_cast<uint8_t **>(static_cast<void *>(block)) = first;
        first = block;
    }
    page->freeList = first;
    page->used = 0;
    page->next = page->prev = page;
    return page;
}
inline RZFixedPage *__fastcall PoolNewPage(void *, void *)
{
    if (gNextPage >= kPages) std::abort();
    if (gNextPage > gHighPage) gHighPage = gNextPage;
    return ChainPage(gNextPage++);
}
inline void __fastcall PoolFreePage(void *, void *, RZFixedPage *) {}
inline void *gPoolVT[4] = {nullptr, nullptr, reinterpret_cast<void *>(&PoolNewPage), reinterpret_cast<void *>(&PoolFreePage)};
inline int32_t __fastcall LockLock(void *, void *) { return 1; }
inline int32_t __fastcall LockUnlock(void *, void *) { return 0; }
inline void *gLockVT[6] = {nullptr, reinterpret_cast<void *>(&LockLock), reinterpret_cast<void *>(&LockUnlock), nullptr, nullptr, nullptr};
inline void BuildPool()
{
    if (!gPages) gPages = static_cast<uint8_t *>(VirtualAlloc(nullptr, kPageSize * kPages, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    std::memset(gPages, 0x3b, kPageSize * (gHighPage + 1));
    gNextPage = 0;
    gHighPage = 0;
    uint32_t *pool = GameAddress<uint32_t>(cTSAudioEvent::kPool);
    pool[0] = P(gPoolVT);
    pool[1] = P(PoolNewPage(nullptr, nullptr));
    pool[2] = 0;
    *GameAddress<uint32_t>(cTSAudioEvent::kPoolLock) = P(gLockVT);
}

inline void DumpEvent(Blob &b, cITSAudioEvent *e)
{
    if (!e) {
        b.push_back(0xdead0002);
        return;
    }
    b.push_back(0xe7e70000);
    b.push_back(e->GetEventId());
    uint32_t key = 0;
    void *value = nullptr;
    for (bool ok = e->GetFirst(&key, &value); ok; ok = e->GetNext(&key, &value)) {
        b.push_back(key);
        const uint32_t type = (*static_cast<uint32_t(__thiscall ***)(void *)>(value))[4](value);
        b.push_back(type);
        cRZString text;
        text.Construct();
        if (e->GetText(key, text.AsInterface())) Text(b, text.mString);
        else b.push_back(static_cast<const uint32_t *>(value)[1]); // a word (the words past it are not the value's)
        text.Destruct();
    }
}

// Our table of a class at `Offset`, from an object built once with `args`.
template <class T, uint32_t Offset, class... Args> const void *OurTable(Args... args)
{
    alignas(8) static uint8_t buffer[sizeof(T)];
    static const void *table = nullptr;
    if (!table) {
        T *object = ::new (buffer) T(args...);
        table = *static_cast<void **>(static_cast<void *>(buffer + Offset));
        object->T::~T();
    }
    return table;
}

} // namespace musicfx
