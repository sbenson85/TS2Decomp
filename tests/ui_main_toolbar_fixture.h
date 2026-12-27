#pragma once
// Shared by the tests of cTSMainToolbar's bodies and its classes (ui_main_toolbar_mode.cpp, ui_main_toolbar_messages.cpp,
// ui_main_toolbar_pie_menu.cpp, ui_main_toolbar_tools.cpp, ui_main_toolbar_pip.cpp): fakes of any slot count whose slots a
// test gives a kinds string and a value or a lambda. Every call is logged into svcfx's event log: the fake, the slot, the
// arguments by their kinds.
#include "code_patch.h"
#include "difftest.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "app/AppServices2.h"
#include "game/game.h"
#include "gz/cGZAny.h"
#include "gz/cIGZString.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIServiceManager.h"

#include <cstring>
#include <functional>
#include <random>
#include <string>
#include <utility>

namespace toolbar_fx {

using svcfx::Blob;
using svcfx::Ev;
using svcfx::Norm;
using svcfx::P;
using Sys = cTSMainToolbar;

template <class T = void> T *At(uint32_t word) { return reinterpret_cast<T *>(static_cast<uintptr_t>(word)); }

inline uint32_t FloatWord(float value)
{
    uint32_t word;
    std::memcpy(&word, &value, 4);
    return word;
}
inline float WordFloat(uint32_t word)
{
    float value;
    std::memcpy(&value, &word, 4);
    return value;
}
inline void LogText(const char *text)
{
    const auto size = static_cast<uint32_t>(std::strlen(text));
    Ev(size);
    for (uint32_t i = 0; i < size; ++i) Ev(static_cast<uint8_t>(text[i]));
}
inline std::string KeyText(uint32_t key) // a GZServiceString
{
    const auto *const s = At<const as2::RawString>(key);
    return std::string(s->mCapacity > 15 ? s->mPtr : s->mBuf, s->mSize);
}
// A cIGZAny (each side's own table): its type and its value, a string's by its text.
inline void LogAny(uint32_t any)
{
    if (!any) return Ev(0);
    const auto *const value = At<const cIGZAny>(any);
    const uint32_t table = vtpair::ToGame(*At<const uint32_t>(any)) - P(GameAddress<void>(0));
    Ev(table);
    if (table == gz::AnyBoolean::kGameVTable) return Ev(static_cast<const gz::AnyBoolean *>(value)->mValue);
    if (table == gz::AnyString::kGameVTable) return LogText(static_cast<const gz::AnyString *>(value)->mString->ToChar());
    Ev(0xbadbad);
}

// A fake object. The kinds of its arguments: 'd' data, 'b' its low byte, 'h' its low half, 'p' a pointer, 's' a text, 'S' a
// cIGZString, 'k' a GZServiceString, 'a' a cIGZAny, 'm' a cRZMessage2Standard, 'w' a window message's four words, 'x' left to
// the slot's own lambda.
struct Wide {
    static constexpr unsigned kSlots = 320;
    using Handler = std::function<uint32_t(uint32_t *)>;

    void *const *vt;
    uint32_t words[8]; // for the few objects read directly
    int32_t refs;
    uint32_t id;
    void *table[kSlots];
    const char *kinds[kSlots];
    Handler handler[kSlots];
    bool quiet[kSlots];

    void Reset(uint32_t newId)
    {
        id = newId;
        refs = 100;
        vt = table;
        for (uint32_t &w : words) w = 0;
        for (unsigned i = 0; i < kSlots; ++i) {
            kinds[i] = "";
            handler[i] = nullptr;
            quiet[i] = false;
        }
        SetUnset(std::make_integer_sequence<unsigned, kSlots>());
        On<1>("", [this](uint32_t *) { return static_cast<uint32_t>(++refs); });
        On<2>("", [this](uint32_t *) { return static_cast<uint32_t>(--refs); });
    }
    template <unsigned Slot, size_t N> void On(const char (&argumentKinds)[N], Handler fn)
    {
        table[Slot] = Code<Slot>(std::make_integer_sequence<unsigned, N - 1>());
        kinds[Slot] = argumentKinds;
        handler[Slot] = std::move(fn);
    }
    template <unsigned Slot, size_t N> void On(const char (&argumentKinds)[N], uint32_t result = 0)
    {
        On<Slot>(argumentKinds, [result](uint32_t *) { return result; });
    }
    // A slot that returns a float.
    template <unsigned Slot, size_t N> void OnFloat(const char (&argumentKinds)[N], float result)
    {
        On<Slot>(argumentKinds, FloatWord(result));
        table[Slot] = FloatCode<Slot>(std::make_integer_sequence<unsigned, N - 1>());
    }
    template <unsigned Slot> void Returns(const Wide *object)
    {
        On<Slot>("", P(object));
    }
    // Slot 0 (QueryInterface): `object`, counted, for `iid`; anything else, or null, refused.
    void Queries(uint32_t iid, Wide *object)
    {
        On<0>("dx", [iid, object](uint32_t *a) { return a[0] == iid ? Hand(object, a[1]) : 0u; });
    }
    // Hands `object` out, counted, through the out pointer.
    static uint32_t Hand(Wide *object, uint32_t out)
    {
        *At<const void *>(out) = object;
        if (object) ++object->refs;
        return object ? 0x101u : 0x100u; // a bool in al
    }
    void Quiet(unsigned slot) { quiet[slot] = true; }
    // Another face of the object, `offset` bytes in: calls `face`'s slots. (It takes the place of one of the fake's own slots.)
    void FaceAt(uint32_t offset, const Wide &face)
    {
        void *const *const slots = face.table;
        std::memcpy(reinterpret_cast<uint8_t *>(this) + offset, &slots, sizeof(slots));
    }

private:
    template <unsigned... I> void SetUnset(std::integer_sequence<unsigned, I...>)
    {
        ((table[I] = reinterpret_cast<void *>(&Unset<I>)), ...);
    }
    template <unsigned Slot> static void __fastcall Unset(void *const *const *self)
    {
        std::fprintf(stderr, "toolbar_fx: fake %u has slot %u called, which the test has not set\n", Of(self)->id, Slot);
        std::fflush(stderr);
        std::abort();
    }
    static Wide *Of(void *const *const *self)
    {
        return reinterpret_cast<Wide *>(reinterpret_cast<uint8_t *>(const_cast<void **>(*self)) - offsetof(Wide, table));
    }
    template <unsigned Slot, unsigned... I> static void *Code(std::integer_sequence<unsigned, I...>)
    {
        return reinterpret_cast<void *>(&Call<Slot, I...>);
    }
    template <unsigned Slot, unsigned... I>
    static uint32_t __fastcall Call(void *const *const *self, void *, shape::StackWord<I>... arguments)
    {
        uint32_t a[] = {arguments..., 0u};
        Wide *const fake = Of(self);
        if (!fake->quiet[Slot]) {
            if (svcfx::gTrace) std::fprintf(stderr, "call %u.%u (%08x %08x)\n", fake->id, Slot, a[0], sizeof...(I) > 1 ? a[1] : 0);
            Ev(svcfx::evCall);
            Ev(fake->id);
            if (static_cast<const void *>(self) != fake) Ev(Norm(P(self))); // the toolbar's own face
            Ev(Slot);
            for (unsigned i = 0; i < sizeof...(I); ++i) fake->LogArgument(Slot, fake->kinds[Slot][i], a[i]);
        }
        return fake->handler[Slot](a);
    }
    template <unsigned Slot, unsigned... I> static void *FloatCode(std::integer_sequence<unsigned, I...>)
    {
        return reinterpret_cast<void *>(&CallFloat<Slot, I...>);
    }
    template <unsigned Slot, unsigned... I>
    static float __fastcall CallFloat(void *const *const *self, void *edx, shape::StackWord<I>... arguments)
    {
        return WordFloat(Call<Slot, I...>(self, edx, arguments...));
    }
    void LogArgument(unsigned slot, char kind, uint32_t word)
    {
        switch (kind) {
        case 'd': return Ev(word);
        case 'b': return Ev(word & 0xff);
        case 'h': return Ev(word & 0xffff);
        case 'p': return Ev(Norm(word));
        case 's': return LogText(At<const char>(word));
        case 'S': return LogText(At<cIGZString>(word)->ToChar());
        case 'k': return LogText(KeyText(word).c_str());
        case 'a': return LogAny(word);
        case 'm': return svcfx::LogMessage(word);
        case 'w':
            for (unsigned i = 0; i < 4; ++i) Ev(At<const uint32_t>(word)[i]);
            return;
        case 'x': return;
        default:
            std::fprintf(stderr, "toolbar_fx: fake %u slot %u: unknown kind '%c'\n", id, slot, kind);
            std::abort();
        }
    }
};

// ---- the toolbar as a block of memory ----

// The toolbar's words: 'p' the members that point to something, 'd' the rest (the message ids and the title stay empty).
constexpr char kToolbarKinds[] = "dddddddd dddddddd ddpddddd dddddppd " // +0x00
                                  "dddppppd ddddddpp ddddddpp pppppppp " // +0x80
                                  "pddddddd dddd";                       // +0x100
static_assert(Sys::kSize == 0x130, "the kinds string");

// A toolbar of zeros whose cITSMainToolbar face calls `face`'s slots.
struct Block {
    alignas(8) uint8_t bytes[Sys::kSize];

    void Reset(Wide &face)
    {
        std::memset(bytes, 0, sizeof(bytes));
        Put(0x1c, P(face.table));
    }
    void Put(uint32_t offset, uint32_t word) { std::memcpy(bytes + offset, &word, 4); }
    void Put(uint32_t offset, Wide *object) { Put(offset, P(object)); }
    uint32_t Word(uint32_t offset) const
    {
        uint32_t word;
        std::memcpy(&word, bytes + offset, 4);
        return word;
    }
    // A counted member: the reference is the fake's first hundred's.
    void *Face() { return &bytes[0x1c]; }
    Sys &Ours() { return *reinterpret_cast<Sys *>(bytes); }
    void Log(Blob &b)
    {
        for (uint32_t offset = 0; offset < Sys::kSize; offset += 4) {
            uint32_t word;
            std::memcpy(&word, bytes + offset, 4);
            if (offset == 0x1c) word = 0; // the face's table: the test's
            if (offset == 0x80 || offset == 0x84) continue; // the tick list: the test's own check
            svcfx::Field(b, word, kToolbarKinds, offset);
        }
    }
};

// ---- the services ----

template <uint32_t Cell> void *__cdecl CellGetter() { return *GameAddress<void *>(Cell); }

// The framework (0x10c9378): its slot 5 hands out the settings (two faces), the canvas and the property manager by their
// ids; its command line has no switches but the test's. Asking for a service is not logged.
constexpr uint32_t kFrameworkCell = 0x10c9378;
constexpr uint32_t kSettingsIid = 0x4bb0d269;        // AcquireSettingsService 0x1cbaf3
constexpr uint32_t kPropertyManagerIid = 0x6bb22f38; // AcquireTestingService 0x1cbace
constexpr uint32_t kCanvasIid = 0x5b637209;          // AcquireViewService 0x18ae10

// Makes `framework` the framework: `services` by interface id (null: refused), `commandLine` its slot 21.
inline void UseAsFramework(Wide &framework, Wide &commandLine, std::vector<std::pair<uint32_t, Wide *>> services)
{
    framework.On<5>("ddx", [services](uint32_t *a) {
        for (const auto &[iid, service] : services)
            if (a[1] == iid) return Wide::Hand(service, a[2]);
        return Wide::Hand(nullptr, a[2]);
    });
    framework.Quiet(5);
    framework.Returns<21>(&commandLine);
    framework.Quiet(21);
    commandLine.On<8>("xxx"); // -XBreak: never there (docs/contracts/xbreak-drm.md)
    commandLine.Quiet(8);
    for (const auto &[iid, service] : services)
        if (service) service->Quiet(1), service->Quiet(2);
}

inline void Finish(Blob &b)
{
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    svcfx::gEv.clear();
    svcfx::gRanges.clear();
}

} // namespace toolbar_fx
