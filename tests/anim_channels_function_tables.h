// Our compiler's tables for cChannelFunction and cChannelFunctionHair (lane 261123c; tests/vtable_faces.h), shared by
// the family's tests: MSVC names each vftable by the base path that introduced it (the class's own primary, the
// cIGZUnknown face, the cIChannelFunction face) and each vbtable by its subobject. A dumped word that is one of ours is
// recorded as the image's table of the same face (MappedWords); the slots tests call through our tables (OwnSlot).
#pragma once
#include "anim_channels_fixture.h"
#include "game/game.h"
#include "vtable_faces.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <random>
#include <vector>

#define CHANNEL_FUNCTION_TABLES(X)                                                                                         \
    X(FnVt, "??_7cChannelFunction@nGZSceneDBAnim@@6B@", 0xe6237c)                                                          \
    X(FnVtUnknown, "??_7cChannelFunction@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe62384)                                      \
    X(FnVtFace, "??_7cChannelFunction@nGZSceneDBAnim@@6BcIChannelFunction@1@@", 0xe62394)                                  \
    X(FnVbt, "??_8cChannelFunction@nGZSceneDBAnim@@7B01@@", 0xe623bc)                                                      \
    X(FnVbtFace, "??_8cChannelFunction@nGZSceneDBAnim@@7BcIChannelFunction@1@@", 0xe623c8)                                 \
    X(HairVt, "??_7cChannelFunctionHair@nGZSceneDBAnim@@6B@", 0xe64400)                                                    \
    X(HairVtUnknown, "??_7cChannelFunctionHair@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe64418)                                \
    X(HairVtFace, "??_7cChannelFunctionHair@nGZSceneDBAnim@@6BcIChannelFunction@1@@", 0xe64428)                            \
    X(HairVbt, "??_8cChannelFunctionHair@nGZSceneDBAnim@@7BcChannelFunction@1@@", 0xe64450)                                \
    X(HairVbtFace, "??_8cChannelFunctionHair@nGZSceneDBAnim@@7BcIChannelFunction@1@@", 0xe64460)                           \
    X(HairVbtHair, "??_8cChannelFunctionHair@nGZSceneDBAnim@@7BcIChannelFunctionHair@1@@", 0xe64468)
VTFACES_TABLES(CHANNEL_FUNCTION_TABLES);

namespace chfnfx {

// A word that is one of our tables as the image's table of the same face; any other word unchanged.
inline uint32_t MapWord(uint32_t w) { return VTFACES_MAP(CHANNEL_FUNCTION_TABLES, w, w); }

// The words of [at, at + bytes) appended, a word that is one of our tables recorded as the image's.
inline void MappedWords(std::vector<uint32_t> &blob, const void *at, size_t bytes)
{
    for (size_t i = 0; i + 4 <= bytes; i += 4) {
        uint32_t w;
        std::memcpy(&w, static_cast<const uint8_t *>(at) + i, 4);
        blob.push_back(MapWord(w));
    }
}

// Slot `slot` of our compiler's table for the image's table `tableRva`.
inline void *OwnSlot(uint32_t tableRva, unsigned slot)
{
    const void *table = nullptr;
    switch (tableRva) {
    case 0xe6237c: table = &VTF_FnVt; break;
    case 0xe62384: table = &VTF_FnVtUnknown; break;
    case 0xe62394: table = &VTF_FnVtFace; break;
    case 0xe64400: table = &VTF_HairVt; break;
    case 0xe64418: table = &VTF_HairVtUnknown; break;
    case 0xe64428: table = &VTF_HairVtFace; break;
    }
    return table ? static_cast<void *const *>(table)[slot] : nullptr;
}

// The slots tests (AnimChannels_Function_Slots, AnimChannels_HairChannel_Slots) set this: our side then calls the slot of
// our compiler's table instead of the hook row's adapter.
inline bool gOwnTables = false;
inline void *Ours(void *adapter, uint32_t tableRva, unsigned slot) { return gOwnTables ? OwnSlot(tableRva, slot) : adapter; }

struct OwnTables {
    OwnTables() { gOwnTables = true; }
    ~OwnTables() { gOwnTables = false; }
};

// ---- slots the image folds with other classes' bodies (no hook rows): the image's table slot against ours ----

// The object's primary slot 0 when a Release reaches 0: logs the object and the flags.
inline uint32_t __fastcall LoggedDelete(void *self, void *, uint32_t flags)
{
    svcfx::gEv.push_back(0xde1e7e00u);
    svcfx::gEv.push_back(svcfx::P(self));
    svcfx::gEv.push_back(flags);
    return svcfx::P(self);
}
inline void *const gLoggedDeleteTable[1] = {reinterpret_cast<void *>(&LoggedDelete)};

// Slot `slot` of the face table `table` on the face at obj + faceOffset, with `args` (0 or 1) stack words; `ret` 'v'
// (eax not recorded) or 'd'. The object is seeded with garbage, its time word (+0xc) the no-time marker in a quarter of
// the cases; the vtordisp word before the face (our thunk reads it) is 0 on both sides, as the constructor leaves it.
inline void TestFoldedSlot(difftest::Context &ctx, const char *what, uint8_t *obj, size_t bytes, uint32_t table,
                           ptrdiff_t faceOffset, unsigned slot, unsigned args, char ret,
                           void *(*own)(uint32_t, unsigned) = OwnSlot)
{
    using namespace anfx;
    void *const fns[2] = {ctx.Original<void *const *>(table)[slot], own(table, slot)};
    Scope scope;
    for (uint32_t seed = 0; seed < 100; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t arg = seed % 5 == 0 ? 0x80000100u : rng();
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 5 + 3);
            StartSide();
            for (size_t i = 0; i < bytes; i += 4) Put(obj + i, fill());
            if (seed % 4 == 0) Put(obj + 0xc, 0x80000100u);
            uint8_t *const face = obj + faceOffset;
            Put(face - 4, 0u);
            uint32_t result = 0;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] {
                if (args) result = reinterpret_cast<uint32_t(__fastcall *)(void *, void *, uint32_t)>(fns[side])(face, nullptr, arg);
                else result = reinterpret_cast<uint32_t(__fastcall *)(void *, void *)>(fns[side])(face, nullptr);
            })));
            b.push_back(ret == 'v' ? 0 : result);
            Words(b, obj, bytes);
            EndSide(b);
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], what, seed)) return;
    }
}

// In both helpers `own` gives our compiler's slot for an image table (another family's tables, e.g. nTSSG::cChannelFunction's).
// AddRef (slot 1) or Release (slot 2) of the unknown table `table` on the face at obj + faceOffset: the count at +8
// (0, 1, small or garbage), the object's primary table a logging slot 0 (Release at 0 deletes the object, flag 1).
inline void TestFoldedRefCount(difftest::Context &ctx, const char *what, uint8_t *obj, size_t bytes, uint32_t table,
                               ptrdiff_t faceOffset, bool release,
                               void *(*own)(uint32_t, unsigned) = OwnSlot)
{
    using namespace anfx;
    using Fn = uint32_t(__thiscall *)(void *);
    const unsigned slot = release ? 2 : 1;
    const Fn fns[2] = {reinterpret_cast<Fn>(ctx.Original<void *const *>(table)[slot]), reinterpret_cast<Fn>(own(table, slot))};
    Scope scope;
    static const char *const names[] = {"left", "deleted"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t count = rng() % 3 == 0 ? 1 : rng() % 4 == 0 ? 0xffffffffu : rng() % 2 ? rng() % 6 : rng();
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 5);
            StartSide();
            for (size_t i = 0; i < bytes; i += 4) Put(obj + i, fill());
            PutP(obj, gLoggedDeleteTable);
            Put(obj + 8, count);
            uint8_t *const face = obj + faceOffset;
            Put(face - 4, 0u);
            uint32_t result = 0;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](face); })));
            b.push_back(result);
            Words(b, obj, bytes);
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            EndSide(b);
        }
        paths.Hit(release && count == 1 ? 1 : 0);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], what, seed)) return;
    }
    if (release) paths.Check(ctx, what);
}

} // namespace chfnfx
