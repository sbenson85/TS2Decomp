#pragma once
// Shared by the cTSAudioSoundManager tests (ts_audio_sound_manager.cpp, ts_audio_sound_manager_requests.cpp): a seeded
// roll, the event pool on real pages, values and events dumped by content, and the log line and Sprintf stand-ins (both
// sides) that log every literal by its text.
#include "code_patch.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "audio/cTSAudioEvent.h"
#include "audio/cTSAudioSoundManager.h"
#include "game/game.h"
#include "gz/cGZAny.h"
#include "rz/MiscHelpersA.h"
#include "rz/RZFixedAllocator.h"
#include "rz/cRZString.h"
#include "rz/cRZThreadSignal.h"

#include <windows.h>

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <random>

namespace audiosnd_fx {
using svcfx::Blob;
using svcfx::Ev;
using svcfx::F;
using svcfx::Obj;
using svcfx::P;
using Mgr = cTSAudioSoundManager;


constexpr uint32_t kPageTag = 0x7d000000; // the event pool's pages

inline std::mt19937 gRng;
inline uint32_t Draw(uint32_t n) { return uint32_t(gRng() % n); }
inline uint32_t Roll() { return 0x100u | (gRng() & 1); }

template <class R, class... A> R Slot(void *face, unsigned slot, A... a)
{
    auto fn = reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(face))[slot]);
    return fn(face, a...);
}
inline uint8_t *Face(void *object, uint32_t offset) { return static_cast<uint8_t *>(object) + offset; }
inline uint32_t Word(const void *m, uint32_t off) { return *reinterpret_cast<const uint32_t *>(static_cast<const uint8_t *>(m) + off); }
inline uint32_t Bits(float f)
{
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
}
inline float Float(uint32_t u)
{
    float f;
    std::memcpy(&f, &u, 4);
    return f;
}

// ---- the event pool (real pages) ----
constexpr uint32_t kPageSize = 4096;
constexpr uint32_t kPages = 512;
constexpr uint32_t kBlocks = 78;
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

// ---- dumping values ----
inline void DumpText(Blob &b, const void *text)
{
    if (!text) {
        b.push_back(0xdead0000);
        return;
    }
    const char *chars = Slot<const char *>(const_cast<void *>(text), 5);
    b.push_back(uint32_t(std::strlen(chars)));
    for (const char *c = chars; *c; ++c) b.push_back(uint8_t(*c));
}
inline void DumpAny(Blob &b, void *any)
{
    if (!any) {
        b.push_back(0xdead0001);
        return;
    }
    const uint32_t type = Slot<uint32_t>(any, 4);
    b.push_back(type);
    if (type == gzany::kTypeString) DumpText(b, reinterpret_cast<void *>(uintptr_t(Word(any, 4))));
    else if (type == nGZNumerics::AnyVector3::kType)
        for (uint32_t i = 0; i < 3; ++i) b.push_back(Word(any, 4 + 4 * i));
    else if (type == gzany::kTypeUint32 || type == gzany::kTypeSint32 || type == gzany::kTypeFloat32)
        b.push_back(Word(any, 4)); // numbers: data
    else b.push_back(svcfx::Norm(Word(any, 4))); // a string set, a wrapped clone: a pointer
}
// An event by content: its id, every entry (key and value), the message face's object.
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
        DumpAny(b, value);
    }
    b.push_back(svcfx::Norm(P(e->AsMessage()->GetIGZUnknown())));
}
inline void LogEvent(uint32_t pointer) { DumpEvent(svcfx::gEv, reinterpret_cast<cITSAudioEvent *>(uintptr_t(pointer))); }

// A literal by its text (the image's and ours are at different addresses).
inline void LogText(const char *text)
{
    Ev(uint32_t(std::strlen(text)));
    for (const char *c = text; *c; ++c) Ev(uint8_t(*c));
}
// A log channel: the default one is the test's word at 0xff5f10, the others are texts.
constexpr uint32_t kDefaultChannel = 0x10f5;
inline void LogChannel(uint32_t channel)
{
    if (channel == kDefaultChannel) Ev(channel);
    else LogText(reinterpret_cast<const char *>(uintptr_t(channel)));
}
inline void LogFormatted(const char *format, va_list args)
{
    for (const char *f = format; *f; ++f) {
        if (*f != '%') continue;
        ++f;
        unsigned longs = 0;
        for (; *f && std::strchr("-+ #0123456789.lhI", *f); ++f) longs += *f == 'l';
        if (!*f) break;
        if (*f == '%') continue;
        if (*f == 's') {
            LogText(va_arg(args, const char *));
        } else if (longs >= 2) {
            const uint64_t v = va_arg(args, uint64_t);
            Ev(uint32_t(v));
            Ev(uint32_t(v >> 32));
        } else if (std::strchr("eEfFgGaA", *f)) { // a double: its bits
            const double v = va_arg(args, double);
            uint64_t bits;
            std::memcpy(&bits, &v, 8);
            Ev(uint32_t(bits));
            Ev(uint32_t(bits >> 32));
        } else if (*f == 'p') { // the one pointer conversion
            Ev(svcfx::Norm(va_arg(args, uint32_t)));
        } else { // the integer conversions: data
            Ev(va_arg(args, uint32_t));
        }
    }
}
inline void __cdecl LogLine(cRZStd *self, uint32_t channel, uint32_t level, const char *format, ...)
{
    Ev(0x10600);
    LogText(self->mFile);
    Ev(self->mLine);
    LogChannel(channel);
    Ev(level);
    LogText(format);
    va_list args;
    va_start(args, format);
    LogFormatted(format, args);
    va_end(args);
}
inline cRZString *__cdecl StandSprintf(cRZString *self, const char *format, ...)
{
    Ev(0x1ad6f7);
    LogText(format);
    va_list args;
    va_start(args, format);
    va_list copy;
    va_copy(copy, args);
    LogFormatted(format, copy);
    va_end(copy);
    char text[128];
    vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    self->mString = text;
    return self;
}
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

// ---- the thread signal (both sides) ----
inline void *gSignalVT[6];
inline void __fastcall SignalSignal(void *self, void *)
{
    Ev(0x51600001);
    Ev(svcfx::Norm(P(self)));
}
inline uint32_t __fastcall SignalWait(void *self, void *, uint32_t ms)
{
    Ev(0x51600003);
    Ev(svcfx::Norm(P(self)));
    Ev(ms);
    return Roll();
}
inline cRZThreadSignal *__fastcall StandSignal(cRZThreadSignal *self, void *, uint32_t manualReset)
{
    Ev(0x9ccaa9);
    Ev(svcfx::Norm(P(self)));
    Ev(manualReset);
    auto *w = reinterpret_cast<uint32_t *>(self);
    w[0] = P(gSignalVT);
    w[1] = 0x5150;
    return self;
}
inline void __fastcall StandSignalEnd(cRZThreadSignal *self, void *)
{
    Ev(0x9ccb13);
    Ev(svcfx::Norm(P(self)));
}

inline void *__cdecl GameNew(size_t n) { return ::operator new(n); }
inline void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

} // namespace audiosnd_fx
