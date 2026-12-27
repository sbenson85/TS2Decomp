#pragma once
// The float parameter events' slot tests (tests/gz_float_events.cpp, tests/gz_vector4f_event.cpp): cFloatEvent,
// cVector2fEvent, cVector3fEvent and cVector4fEvent, each an nGZEvent::cIEventHeader with a vtable word and up to four
// floats. Values are random bit patterns with float edges (NaNs, infinities, zeros, denormals): every one must survive
// as bytes. Vtable words compare as pairs (tests/vt_pairs.h): our destructors leave our header's table, our copies
// carry our class's.
// - GameSlots: the hooked slots of the game's table (the adapters) against the originals, on objects with the game's
//   vtable: the result, the object's bytes and a destination's (a guard past it), the freed block.
// - OurSlots: our class through our vtable against the game's vtable (every slot, the folded ones included) on the
//   same values: what each slot answers, leaves or builds.
#include "code_patch.h"
#include "difftest.h"
#include "vt_pairs.h"

#include "game/game.h"
#include "gz/cIEventHeader.h"

#include <cstdint>
#include <cstring>
#include <random>

namespace paramevent {

constexpr uint32_t kHeaderVTable = 0xd9ca58; // nGZEvent::cIEventHeader's: what the base destructor leaves
constexpr size_t kRoom = 0x1c;               // an object or destination: the largest event (0x14) and two guard words

// One class: its game table, size, the game table's slot bodies, and the adapters hooked on them (nullptr: a folded
// slot, not hooked).
struct Spec {
    const char *name;
    uint32_t vtable, size;
    uint32_t slot[7];
    void *adapter[7];
    nGZEvent::cIEventHeader *(*make)(void *memory); // one of ours, its values then copied in as bytes
};

// A value word: random bits, or a float edge a quarter of the time.
inline uint32_t ValueWord(std::mt19937 &gen)
{
    static const uint32_t kEdges[] = {0x7fc00000, 0x7f800001, 0xffbfffff, 0x7f800000, 0xff800000,
                                      0x80000000, 0x00000000, 0x00000001, 0x807fffff, 0x3f800000};
    if (gen() % 4 == 0) return kEdges[gen() % (sizeof(kEdges) / sizeof(kEdges[0]))];
    return gen();
}

// An object of the game's class: its table, random values, random guard words past it.
inline void GameObject(std::mt19937 &gen, const Spec &s, uint8_t *object)
{
    const uint32_t vt = uint32_t(uintptr_t(GameAddress<void>(s.vtable)));
    std::memcpy(object, &vt, 4);
    for (size_t at = 4; at < kRoom; at += 4) {
        const uint32_t w = ValueWord(gen);
        std::memcpy(object + at, &w, 4);
    }
}

// Ours with the same values (and guard words) as a game object.
inline nGZEvent::cIEventHeader *OursLike(const Spec &s, const uint8_t *game, uint8_t *memory)
{
    std::memcpy(memory + s.size, game + s.size, kRoom - s.size);
    nGZEvent::cIEventHeader *const ours = s.make(memory);
    std::memcpy(memory + 4, game + 4, s.size - 4);
    return ours;
}

template <class R, class... A> R Thiscall(difftest::Context &ctx, uint32_t rva, void *self, A... args)
{
    return ctx.Original<R(__thiscall *)(void *, A...)>(rva)(self, args...);
}
template <class R, class... A> R Fastcall(void *f, void *self, A... args)
{
    return reinterpret_cast<R(__fastcall *)(void *, void *, A...)>(f)(self, nullptr, args...);
}
// A slot through the object's own vtable.
template <class R, class... A> R Slot(void *object, unsigned slot, A... args)
{
    using Fn = R(__thiscall *)(void *, A...);
    return reinterpret_cast<Fn>((*static_cast<void *const *const *>(object))[slot])(object, args...);
}

// The image's table holds the bodies the spec names.
inline void Table(difftest::Context &ctx, const Spec &s)
{
    const void *const *image = static_cast<const void *const *>(ctx.image.At(s.vtable));
    for (unsigned i = 0; i < 7; ++i) {
        ++ctx.cases;
        if (image[i] != ctx.image.At(s.slot[i])) ctx.Fail("%s: the image's slot %u is not 0x%x", s.name, i, s.slot[i]);
    }
}

// Slot 0 with flags & 1 on two heap copies of `object`, the first freed by `first`, the second by `second`: each frees
// its own block once, sized, and returns it; ours never reaches the game's delete.
template <class F, class G> void FreeBoth(difftest::Context &ctx, const Spec &s, const uint8_t *a, const uint8_t *b,
                                          uint32_t flags, unsigned round, F first, G second)
{
    shape::DeleteRecorder deletes;
    void *const ha = ::operator new(s.size);
    void *const hb = ::operator new(s.size);
    std::memcpy(ha, a, s.size);
    std::memcpy(hb, b, s.size);
    deletes.Begin();
    void *const ra = first(ha, flags);
    deletes.End();
    const bool freedA = deletes.Count() == 1 && deletes.Is(0, ha, s.size);
    uint8_t leftA[0x14];
    std::memcpy(leftA, ha, s.size); // the recorder keeps the block
    deletes.Release();
    deletes.Begin();
    void *const rb = second(hb, flags);
    deletes.End();
    const bool freedB = deletes.Count() == 1 && deletes.Is(0, hb, s.size);
    const int fromImage = deletes.FromImage();
    uint8_t leftB[0x14];
    std::memcpy(leftB, hb, s.size);
    deletes.Release();
    ++ctx.cases;
    if (!freedA || !freedB) ctx.Fail("%s slot 0 round %u flags 0x%x: a side did not free its 0x%x-byte block once", s.name, round, flags, s.size);
    if (fromImage != 0) ctx.Fail("%s slot 0 round %u: ours reached the game's delete", s.name, round);
    if (ra != ha || rb != hb) ctx.Fail("%s slot 0 round %u: returns %p / %p, expected %p / %p", s.name, round, ra, rb, ha, hb);
    if (vtpair::FirstDiffBytes(leftA, leftB, s.size) != s.size) ctx.Fail("%s slot 0 round %u: the freed blocks differ", s.name, round);
}

// The hooked slots: the adapters against the originals, on the game's objects.
inline void GameSlots(difftest::Context &ctx, const Spec &s, uint32_t seed)
{
    Table(ctx, s);
    std::mt19937 gen(seed);
    for (unsigned round = 0; round < 200; ++round) {
        alignas(8) uint8_t a[kRoom], b[kRoom], other[kRoom], da[kRoom], db[kRoom];
        GameObject(gen, s, a);
        std::memcpy(b, a, kRoom);
        GameObject(gen, s, other);
        const uint32_t fill = gen();
        for (unsigned slot = 0; slot < 7; ++slot) {
            if (!s.adapter[slot]) continue;
            ++ctx.cases;
            for (size_t at = 0; at < kRoom; at += 4) {
                std::memcpy(da + at, &fill, 4);
                std::memcpy(db + at, &fill, 4);
            }
            uint32_t ra = 0, rb = 0;
            switch (slot) {
            case 0: {
                const uint32_t flags = gen();
                if (flags & 1) {
                    FreeBoth(ctx, s, a, b, flags, round,
                             [&](void *p, uint32_t f) { return Thiscall<void *>(ctx, s.slot[0], p, f); },
                             [&](void *p, uint32_t f) { return Fastcall<void *>(s.adapter[0], p, f); });
                    ra = rb = 1;
                } else {
                    // The object stays, its vtable word the header's; this returned.
                    ra = Thiscall<void *>(ctx, s.slot[0], a, flags) == static_cast<void *>(a);
                    rb = Fastcall<void *>(s.adapter[0], b, flags) == static_cast<void *>(b);
                    if (!vtpair::IsTableOf(vtpair::WordAt(a), vtpair::Side::Original, kHeaderVTable) ||
                        !vtpair::IsTableOf(vtpair::WordAt(b), vtpair::Side::Ours, kHeaderVTable))
                        ctx.Fail("%s slot 0 round %u: vtables left %08x / %08x", s.name, round, vtpair::WordAt(a), vtpair::WordAt(b));
                    if (vtpair::FirstDiffBytes(a, b, kRoom) != kRoom) ctx.Fail("%s slot 0 round %u: the objects differ", s.name, round);
                    GameObject(gen, s, a); // the next slots run on an object of the class again
                    std::memcpy(b, a, kRoom);
                }
                break;
            }
            case 1:
            case 2:
                // The values copied into the destination (an object of the class, guards past it) from `other`.
                std::memcpy(da, a, s.size);
                std::memcpy(db, a, s.size);
                Thiscall<void>(ctx, s.slot[slot], da, static_cast<const void *>(other));
                rb = Fastcall<void *>(s.adapter[slot], db, static_cast<const void *>(other)) == static_cast<void *>(db);
                ra = 1;
                break;
            case 3:
                ra = Thiscall<uint32_t>(ctx, s.slot[3], a);
                rb = Fastcall<uint32_t>(s.adapter[3], b);
                break;
            case 6:
                Thiscall<void>(ctx, s.slot[6], a, static_cast<void *>(da));
                rb = Fastcall<void *>(s.adapter[6], b, static_cast<void *>(db)) == static_cast<void *>(db);
                ra = 1;
                if (!vtpair::IsTableOf(vtpair::WordAt(db), vtpair::Side::Ours, s.vtable))
                    ctx.Fail("%s slot 6 round %u: our copy carries %08x", s.name, round, vtpair::WordAt(db));
                break;
            }
            if (ra != rb) ctx.Fail("%s slot %u round %u: result %08x / %08x", s.name, slot, round, ra, rb);
            if (const size_t at = vtpair::FirstDiffBytes(a, b, kRoom); at != kRoom)
                ctx.Fail("%s slot %u round %u: the object differs at %zu", s.name, slot, round, at);
            if (const size_t at = vtpair::FirstDiffBytes(da, db, kRoom); at != kRoom)
                ctx.Fail("%s slot %u round %u: the destination differs at %zu (%02x / %02x)", s.name, slot, round, at, da[at], db[at]);
            if (!ctx.failures.empty()) return;
        }
    }
}

// Our class through our vtable against the game's vtable, every slot, on the same values.
inline void OurSlots(difftest::Context &ctx, const Spec &s, uint32_t seed)
{
    std::mt19937 gen(seed);
    for (unsigned round = 0; round < 200; ++round) {
        alignas(8) uint8_t game[kRoom], from[kRoom], oursMemory[kRoom], oursFrom[kRoom];
        GameObject(gen, s, game);
        GameObject(gen, s, from);
        nGZEvent::cIEventHeader *const ours = OursLike(s, game, oursMemory);
        nGZEvent::cIEventHeader *const oursSource = OursLike(s, from, oursFrom);
        ++ctx.cases;
        if (!vtpair::IsTableOf(vtpair::WordAt(ours), vtpair::Side::Ours, s.vtable))
            ctx.Fail("%s round %u: our object carries %08x", s.name, round, vtpair::WordAt(ours));
        // 3, 4, 5: the type and sizes.
        for (unsigned slot = 3; slot <= 5; ++slot) {
            ++ctx.cases;
            const uint32_t x = Slot<uint32_t>(game, slot), y = Slot<uint32_t>(ours, slot);
            if (x != y) ctx.Fail("%s slot %u round %u: %08x / %08x", s.name, slot, round, x, y);
        }
        // 6: a copy in caller memory (guards past it), of the same class and values.
        {
            ++ctx.cases;
            alignas(8) uint8_t gameCopy[kRoom], ourCopy[kRoom];
            const uint32_t fill = gen();
            for (size_t at = 0; at < kRoom; at += 4) {
                std::memcpy(gameCopy + at, &fill, 4);
                std::memcpy(ourCopy + at, &fill, 4);
            }
            Slot<void>(game, 6, static_cast<void *>(gameCopy));
            void *const made = Slot<void *>(ours, 6, static_cast<void *>(ourCopy));
            if (made != ourCopy) ctx.Fail("%s round %u: our copy is not built in the memory given", s.name, round);
            if (vtpair::FirstDiffBytes(gameCopy, ourCopy, kRoom) != kRoom) ctx.Fail("%s slot 6 round %u: the copies differ", s.name, round);
        }
        // 1 and 2: the values taken from another object of the class.
        for (unsigned slot = 1; slot <= 2; ++slot) {
            ++ctx.cases;
            alignas(8) uint8_t g[kRoom];
            std::memcpy(g, game, kRoom);
            Slot<void>(g, slot, static_cast<const void *>(from));
            void *const r = Slot<void *>(ours, slot, static_cast<const nGZEvent::cIEventHeader *>(oursSource));
            if (r != ours) ctx.Fail("%s slot %u round %u: our copy returns %p, not this", s.name, slot, round, r);
            if (vtpair::FirstDiffBytes(g, oursMemory, kRoom) != kRoom) ctx.Fail("%s slot %u round %u: the copies differ", s.name, slot, round);
            OursLike(s, game, oursMemory); // back to the first values
        }
        // 0, flags & 1 clear: the object stays, the header's table left, this returned.
        {
            ++ctx.cases;
            const uint32_t flags = gen() & ~1u;
            alignas(8) uint8_t g[kRoom];
            std::memcpy(g, game, kRoom);
            void *const ra = Slot<void *>(g, 0, flags);
            void *const rb = Slot<void *>(ours, 0, flags);
            if (ra != g || rb != ours) ctx.Fail("%s slot 0 round %u: returns %p / %p", s.name, round, ra, rb);
            if (!vtpair::IsTableOf(vtpair::WordAt(g), vtpair::Side::Original, kHeaderVTable) ||
                !vtpair::IsTableOf(vtpair::WordAt(ours), vtpair::Side::Ours, kHeaderVTable))
                ctx.Fail("%s slot 0 round %u: vtables left %08x / %08x", s.name, round, vtpair::WordAt(g), vtpair::WordAt(ours));
            if (vtpair::FirstDiffBytes(g, oursMemory, kRoom) != kRoom) ctx.Fail("%s slot 0 round %u: the objects differ", s.name, round);
        }
        // 0, flags & 1: each frees its block once, sized.
        {
            const uint32_t flags = gen() | 1u;
            OursLike(s, game, oursMemory);
            FreeBoth(ctx, s, game, oursMemory, flags, round, [](void *p, uint32_t f) { return Slot<void *>(p, 0, f); },
                     [](void *p, uint32_t f) { return Slot<void *>(p, 0, f); });
        }
        if (!ctx.failures.empty()) return;
    }
}

} // namespace paramevent
