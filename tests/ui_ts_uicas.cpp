// Differential tests for the Create-a-Sim UI functions in src/ui/TSUICAS.*. Each case builds the same object state
// twice, runs the original on one copy and ours on the other, and compares the result (al, or the full eax where
// the original's eax is a defined value), the log of virtual calls (slot, object, arguments), the output pointers
// and the object bytes.
//
// Virtual calls go to recording fakes. The fakes are __fastcall functions, so they pop their stack arguments the
// way a thiscall callee does. The fake objects are shared by both copies (their addresses are the same), so only
// the copies themselves need per-side tags.
#include "difftest.h"
#include "ui/CASPartFilters.h"
#include "ui/UIWinProcs.h"
#include "ui/cTSUICASComponent.h"
#include "ui/cTSUICASComponentAccessories.h"
#include "ui/cTSUICASComponentArchetypes.h"
#include "ui/cTSUICASComponentBabyMaker.h"
#include "ui/cTSUICASComponentBodyOptions.h"
#include "ui/cTSUICASComponentClothing.h"
#include "ui/cTSUICASComponentGenetics.h"
#include "ui/cTSUICASComponentHair.h"
#include "ui/cTSUICASComponentModifiers.h"
#include "ui/cTSUICASComponentOverlays.h"
#include "ui/cTSUICASComponentPersonality.h"
#include "ui/cTSUICASComponentPetBin.h"
#include "ui/cTSUICASComponentPetCoatColors.h"
#include "ui/cTSUICASComponentPetCoatLayers.h"
#include "ui/cTSUICASComponentPetGenetics.h"
#include "ui/cTSUICASComponentSimBin.h"
#include "ui/cTSUICASComponentSkinTone.h"

#include <cstring>
#include <random>
#include <vector>

namespace {

// ---------------------------------------------------------------------------------------------------------
// Recording.

struct Event {
    int slot;
    int tag;
    uint32_t a, b;
    bool operator==(const Event &o) const { return slot == o.slot && tag == o.tag && a == o.a && b == o.b; }
};

struct TagEntry {
    const void *object;
    int tag;
};

std::vector<Event> gLog;
std::vector<TagEntry> gTags;

int TagOf(const void *self)
{
    for (const TagEntry &t : gTags)
        if (t.object == self) return t.tag;
    return -1;
}

void Record(int slot, const void *self, uint32_t a = 0, uint32_t b = 0)
{
    gLog.push_back({slot, TagOf(self), a, b});
}

// ---------------------------------------------------------------------------------------------------------
// Fake objects. Each has a vtable pointer at +0; the vtables are sized to the slots the code under test calls.

struct FakeObject {
    void *vt;
    uint32_t pad[3];
};

FakeObject gFake[4];   // Release targets; tags 100..103
void *gVtSelf[4];   // [1] AddRef, [2] Release: the vtable of the objects under test
void *gVtFake[4];   // [1] AddRef, [2] Release: the vtable of gFake

uint32_t __fastcall FakeAddRef(void *self, void *)
{
    Record(1, self);
    return 2;
}

uint32_t __fastcall FakeRelease(void *self, void *)
{
    Record(2, self);
    return 1;
}

void InitFakes()
{
    gVtSelf[1] = reinterpret_cast<void *>(&FakeAddRef);
    gVtSelf[2] = reinterpret_cast<void *>(&FakeRelease);
    gVtFake[1] = reinterpret_cast<void *>(&FakeAddRef);
    gVtFake[2] = reinterpret_cast<void *>(&FakeRelease);
    for (FakeObject &f : gFake) f.vt = gVtFake;
}

// The fake tags, shared by both copies. `side` is the copy under test, with tag 1.
void SetTags(const void *side)
{
    gTags.clear();
    for (int i = 0; i < 4; ++i) gTags.push_back({&gFake[i], 100 + i});
    gTags.push_back({side, 1});
}

// Edge-biased 32-bit values.
uint32_t Edge(std::mt19937 &rng, int i)
{
    static const uint32_t kEdges[] = {0u, 1u, 0xffffffffu, 0x7fffffffu, 0x80000000u, 0x0000ffffu};
    if (i < static_cast<int>(sizeof(kEdges) / sizeof(kEdges[0])) && i % 2 == 0) return kEdges[i];
    return static_cast<uint32_t>(rng());
}

void FillRandom(std::mt19937 &rng, uint8_t *p, size_t n)
{
    for (size_t i = 0; i < n; ++i) p[i] = static_cast<uint8_t>(rng());
}

// A value that points into an object buffer becomes an offset from that buffer, so the two copies compare equal.
uint32_t RelTo(uint32_t v, const void *base, size_t size)
{
    const uintptr_t b = reinterpret_cast<uintptr_t>(base);
    if (v >= b && v < b + size) return 0x40000000u | static_cast<uint32_t>(v - b);
    return v;
}

// A riid for a QueryInterface: the matching id, the 1 that the base class also matches, or some other value.
uint32_t PickRiid(std::mt19937 &rng, int i, uint32_t match)
{
    switch (i % 5) {
    case 0: return match;
    case 1: return 1u;
    case 2: return Edge(rng, i);
    default: return static_cast<uint32_t>(rng());
    }
}

// A QueryInterface object: a random buffer whose first dword is the test vtable.
void MakeQiObject(std::mt19937 &rng, uint8_t *buf, size_t size)
{
    FillRandom(rng, buf, size);
    void *vt = gVtSelf;
    std::memcpy(buf, &vt, sizeof(void *));
}

// Runs a QueryInterface pair (original, ours) on identical copies, and compares the bool, the calls, the two
// output pointers and the object bytes.
template <typename Ours>
void CheckQi(difftest::Context &ctx, const char *what, bool (__thiscall *orig)(void *, uint32_t, void **), Ours ours,
             uint32_t riid, bool nullPpv, uint8_t *a, uint8_t *b, size_t size, std::mt19937 &rng)
{
    void *outA[2], *outB[2];
    for (int k = 0; k < 2; ++k) outA[k] = outB[k] = reinterpret_cast<void *>(static_cast<uintptr_t>(rng()));

    SetTags(a);
    gLog.clear();
    bool ra = orig(a, riid, nullPpv ? nullptr : &outA[0]);
    std::vector<Event> la = gLog;

    SetTags(b);
    gLog.clear();
    bool rb = ours(b, riid, nullPpv ? nullptr : &outB[0]);
    std::vector<Event> lb = gLog;

    ++ctx.cases;
    if (ra != rb) ctx.Fail("%s riid %x: al original %d, ours %d", what, riid, ra, rb);
    if (!(la == lb)) ctx.Fail("%s riid %x: calls differ (original %zu, ours %zu)", what, riid, la.size(), lb.size());
    if (!nullPpv)
        for (int k = 0; k < 2; ++k)
            if (RelTo(reinterpret_cast<uintptr_t>(outA[k]), a, size) != RelTo(reinterpret_cast<uintptr_t>(outB[k]), b, size))
                ctx.Fail("%s riid %x: out[%d] differs", what, riid, k);
    if (std::memcmp(a, b, size) != 0) ctx.Fail("%s riid %x: object changed", what, riid);
}

} // namespace

// ---------------------------------------------------------------------------------------------------------
// cTSUICASComponentPetCoatLayerEntry::QueryInterface, 0x602f64. Null ppv: false. riid 0xf15b2506: store this,
// AddRef. Otherwise RZUnknownQueryInterface::QueryInterfaceUnknown (riid 1 matches there).

DIFF_TEST(cTSUICASComponentPetCoatLayerEntry_QueryInterface, 0x602f64)
{
    auto orig = ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(0x602f64);
    InitFakes();
    std::mt19937 rng(9401);
    for (int i = 0; i < 400; ++i) {
        uint8_t a[0x80], b[0x80];
        MakeQiObject(rng, a, sizeof(a));
        std::memcpy(b, a, sizeof(a));
        CheckQi(ctx, "PetCoatLayerEntry QI", orig,
                [](void *self, uint32_t riid, void **ppv) {
                    return nTSUICAS::PetCoatLayersAdapters::QueryEntry(
                        static_cast<nTSUICAS::cTSUICASComponentPetCoatLayerEntry *>(self), nullptr, riid, ppv);
                },
                PickRiid(rng, i, 0xf15b2506u), i % 7 == 0, a, b, sizeof(a), rng);
    }
}

// ---------------------------------------------------------------------------------------------------------
// cTSUICASComponentPetCoatLayerThumbnail::QueryInterface, 0x602f92. Null ppv: false. riid 0x115b2117: store this,
// AddRef. Otherwise qi::TSWinProcGridThumbnailQueryInterface (0x75dc5b): riid 0x11670ab9 stores this, anything
// else goes to the cRZWinProc4 fall-through (riid 1 and 0x22e85d8e store this).

DIFF_TEST(cTSUICASComponentPetCoatLayerThumbnail_QueryInterface, 0x602f92)
{
    auto orig = ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(0x602f92);
    InitFakes();
    std::mt19937 rng(9402);
    for (int i = 0; i < 400; ++i) {
        uint8_t a[0x80], b[0x80];
        MakeQiObject(rng, a, sizeof(a));
        std::memcpy(b, a, sizeof(a));
        uint32_t riid = PickRiid(rng, i, 0x115b2117u);
        if (i % 4 == 2) riid = (i % 8 == 2) ? 0x11670ab9u : 0x22e85d8eu;
        CheckQi(ctx, "PetCoatLayerThumbnail QI", orig,
                [](void *self, uint32_t riid, void **ppv) {
                    return nTSUICAS::PetCoatLayersAdapters::QueryThumbnail(
                        static_cast<nTSUICAS::cTSUICASComponentPetCoatLayerThumbnail *>(self), nullptr, riid, ppv);
                },
                riid, i % 7 == 0, a, b, sizeof(a), rng);
    }
}

// ---------------------------------------------------------------------------------------------------------
// cTSFragmentFilterBase::QueryInterface, 0x759042. Null ppv: false. riid 0x50b4ee7f: store this + 8 (this is
// never null here: the original AddRefs it), AddRef this. Otherwise RZUnknownQueryInterface::QueryInterfaceUnknown.

DIFF_TEST(cTSFragmentFilterBase_QueryInterface, 0x759042)
{
    auto orig = ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(0x759042);
    InitFakes();
    std::mt19937 rng(9403);
    for (int i = 0; i < 400; ++i) {
        uint8_t a[0x80], b[0x80];
        MakeQiObject(rng, a, sizeof(a));
        std::memcpy(b, a, sizeof(a));
        CheckQi(ctx, "cTSFragmentFilterBase QI", orig,
                [](void *self, uint32_t riid, void **ppv) {
                    return nTSUICAS::CASPartFilterAdapters::QueryBaseInterface(
                        static_cast<nTSUICAS::cTSFragmentFilterBase *>(self), nullptr, riid, ppv);
                },
                PickRiid(rng, i, 0x50b4ee7fu), i % 7 == 0, a, b, sizeof(a), rng);
    }
}

// ---------------------------------------------------------------------------------------------------------
// The QueryInterface chain that ends at cTSUICASComponent::QueryInterface (0x75907f) and cTSUIWinHandler::
// QueryInterface (0x755d3c). Each function here stores its own riid (this + offset, with the refcount increment
// inline, or the virtual AddRef in 0x755d3c) and tail-jumps on any other riid. The riids tried are the function's
// own, the ids of the links further down (0x4bb92321, 0x8bd4f230), the ids cGZWin stores (1, 0x22ba0121,
// 0xe98b2f57) and random ones. The cGZWin ids store through ppv with no null check, and the contract requires a
// non-null ppv, so a null ppv is not used with them: the original faults there (a missing check on a required
// argument, not a state a caller reaches).

uint32_t PickChainRiid(std::mt19937 &rng, int i, uint32_t match)
{
    static const uint32_t kChain[] = {0x4bb92321u, 0x8bd4f230u, 1u, 0x22ba0121u, 0xe98b2f57u};
    switch (i % 7) {
    case 0:
    case 1: return match;
    case 2: return kChain[(i / 7) % 5];
    case 3: return Edge(rng, i);
    default: return static_cast<uint32_t>(rng());
    }
}

template <typename Ours>
void RunChain(difftest::Context &ctx, const char *what, uint32_t rva, uint32_t match, uint32_t seed, Ours ours)
{
    auto orig = ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(rva);
    InitFakes();
    std::mt19937 rng(seed);
    for (int i = 0; i < 400; ++i) {
        uint8_t a[0x400], b[0x400];
        MakeQiObject(rng, a, sizeof(a));
        std::memcpy(b, a, sizeof(a));
        uint32_t riid = PickChainRiid(rng, i, match);
        bool nullPpv = i % 5 == 0 && riid != 1u && riid != 0x22ba0121u && riid != 0xe98b2f57u;
        CheckQi(ctx, what, orig, ours, riid, nullPpv, a, b, sizeof(a), rng);
    }
}

// cTSUIWinHandler::QueryInterface, 0x755d3c. riid 0x8bd4f230 stores this + 0xf8 and AddRefs (virtual); others go to
// the cGZWin QueryInterface (0x9325d8).
DIFF_TEST(cTSUIWinHandler_QueryInterface, 0x755d3c)
{
    RunChain(ctx, "cTSUIWinHandler QI", 0x755d3c, 0x8bd4f230u, 9400, [](void *self, uint32_t riid, void **ppv) {
        return cTSUIWinHandlerAdapters::QueryInterface(static_cast<cTSUIWinHandler *>(self), nullptr, riid, ppv);
    });
}

// cTSUICASComponent::QueryInterface, 0x75907f. riid 0x4bb92321 stores this + 0x168 and increments the refcount at +0xc;
// others go to cTSUIWinHandler::QueryInterface.
DIFF_TEST(cTSUICASComponent_QueryInterface, 0x75907f)
{
    RunChain(ctx, "cTSUICASComponent QI", 0x75907f, 0x4bb92321u, 9401, [](void *self, uint32_t riid, void **ppv) {
        return nTSUICAS::cTSUICASComponentAdapters::QueryInterface(static_cast<nTSUICAS::cTSUICASComponent *>(self), nullptr,
                                                                  riid, ppv);
    });
}

DIFF_TEST(cTSUICASComponentSimBin_QueryInterface, 0x5f1f44)
{
    RunChain(ctx, "SimBin QI", 0x5f1f44, 0x4c6c9c85u, 9402, [](void *self, uint32_t riid, void **ppv) {
        return nTSUICAS::cTSUICASComponentSimBinAdapters::QueryInterface(
            static_cast<nTSUICAS::cTSUICASComponentSimBin *>(self), nullptr, riid, ppv);
    });
}

DIFF_TEST(cTSUICASComponentBabyMaker_QueryInterface, 0x5f3570)
{
    RunChain(ctx, "BabyMaker QI", 0x5f3570, 0xec76abc6u, 9403, [](void *self, uint32_t riid, void **ppv) {
        return nTSUICAS::cTSUICASComponentBabyMakerAdapters::QueryInterface(
            static_cast<nTSUICAS::cTSUICASComponentBabyMaker *>(self), nullptr, riid, ppv);
    });
}

DIFF_TEST(cTSUICASComponentArchetypes_QueryInterface, 0x5f67bc)
{
    RunChain(ctx, "Archetypes QI", 0x5f67bc, 0xecb8974au, 9404, [](void *self, uint32_t riid, void **ppv) {
        return nTSUICAS::cTSUICASComponentArchetypesAdapters::QueryInterface(
            static_cast<nTSUICAS::cTSUICASComponentArchetypes *>(self), nullptr, riid, ppv);
    });
}

DIFF_TEST(cTSUICASComponentModifiers_QueryInterface, 0x5f8da6)
{
    RunChain(ctx, "Modifiers QI", 0x5f8da6, 0xcca4d188u, 9405, [](void *self, uint32_t riid, void **ppv) {
        return nTSUICAS::cTSUICASComponentModifiersAdapters::QueryInterface(
            static_cast<nTSUICAS::cTSUICASComponentModifiers *>(self), nullptr, riid, ppv);
    });
}

DIFF_TEST(cTSUICASComponentOverlays_QueryInterface, 0x5fb48e)
{
    RunChain(ctx, "Overlays QI", 0x5fb48e, 0x6ca51defu, 9406, [](void *self, uint32_t riid, void **ppv) {
        return nTSUICAS::cTSUICASComponentOverlaysAdapters::QueryInterface(
            static_cast<nTSUICAS::cTSUICASComponentOverlays *>(self), nullptr, riid, ppv);
    });
}

DIFF_TEST(cTSUICASComponentBin_QueryInterface, 0x5fcc7a)
{
    RunChain(ctx, "Bin QI", 0x5fcc7a, 0x2caa06e1u, 9407, [](void *self, uint32_t riid, void **ppv) {
        return nTSUICAS::cTSUICASComponentBinAdapters::QueryInterface(static_cast<nTSUICAS::cTSUICASComponentBin *>(self),
                                                                     nullptr, riid, ppv);
    });
}

DIFF_TEST(cTSUICASComponentSkinTone_QueryInterface, 0x5ff548)
{
    RunChain(ctx, "SkinTone QI", 0x5ff548, 0x0d123d4eu, 9408, [](void *self, uint32_t riid, void **ppv) {
        return nTSUICAS::cTSUICASComponentSkinToneAdapters::QueryInterface(
            static_cast<nTSUICAS::cTSUICASComponentSkinTone *>(self), nullptr, riid, ppv);
    });
}

DIFF_TEST(cTSUICASComponentPetCoatColors_QueryInterface, 0x602f00)
{
    RunChain(ctx, "PetCoatColors QI", 0x602f00, 0x713ba27bu, 9409, [](void *self, uint32_t riid, void **ppv) {
        return nTSUICAS::cTSUICASComponentPetCoatColorsAdapters::QueryInterface(
            static_cast<nTSUICAS::cTSUICASComponentPetCoatColors *>(self), nullptr, riid, ppv);
    });
}

DIFF_TEST(cTSUICASComponentPetBin_QueryInterface, 0x6051a0)
{
    RunChain(ctx, "PetBin QI", 0x6051a0, 0x91802019u, 9410, [](void *self, uint32_t riid, void **ppv) {
        return nTSUICAS::cTSUICASComponentPetBinAdapters::QueryInterface(
            static_cast<nTSUICAS::cTSUICASComponentPetBin *>(self), nullptr, riid, ppv);
    });
}

DIFF_TEST(cTSUICASComponentBodyOptions_QueryInterface, 0x60610f)
{
    RunChain(ctx, "BodyOptions QI", 0x60610f, 0x719a9d02u, 9411, [](void *self, uint32_t riid, void **ppv) {
        return nTSUICAS::cTSUICASComponentBodyOptionsAdapters::QueryInterface(static_cast<nTSUICAS::cTSUICASComponentBodyOptions *>(self), nullptr,
                                                                             riid, ppv);
    });
}

DIFF_TEST(cTSUICASComponentClothing_QueryInterface, 0x5ecf40)
{
    RunChain(ctx, "Clothing QI", 0x5ecf40, 0x8c6bd3edu, 9412, [](void *self, uint32_t riid, void **ppv) {
        return nTSUICAS::cTSUICASComponentClothingAdapters::QueryInterface(static_cast<nTSUICAS::cTSUICASComponentClothing *>(self), nullptr,
                                                                             riid, ppv);
    });
}

DIFF_TEST(cTSUICASComponentPersonality_QueryInterface, 0x5ee467)
{
    RunChain(ctx, "Personality QI", 0x5ee467, 0x0c6bf669u, 9413, [](void *self, uint32_t riid, void **ppv) {
        return nTSUICAS::cTSUICASComponentPersonalityAdapters::QueryInterface(
            static_cast<nTSUICAS::cTSUICASComponentPersonality *>(self), nullptr, riid, ppv);
    });
}

DIFF_TEST(cTSUICASComponentGenetics_QueryInterface, 0x5efa4c)
{
    RunChain(ctx, "Genetics QI", 0x5efa4c, 0x8c6c07d7u, 9414, [](void *self, uint32_t riid, void **ppv) {
        return nTSUICAS::cTSUICASComponentGeneticsAdapters::QueryInterface(
            static_cast<nTSUICAS::cTSUICASComponentGenetics *>(self), nullptr, riid, ppv);
    });
}

DIFF_TEST(cTSUICASComponentAccessories_QueryInterface, 0x5f1471)
{
    RunChain(ctx, "Accessories QI", 0x5f1471, 0x4c6c0893u, 9415, [](void *self, uint32_t riid, void **ppv) {
        return nTSUICAS::cTSUICASComponentAccessoriesAdapters::QueryInterface(static_cast<nTSUICAS::cTSUICASComponentAccessories *>(self), nullptr,
                                                                             riid, ppv);
    });
}

DIFF_TEST(cTSUICASComponentHair_QueryInterface, 0x5fe291)
{
    RunChain(ctx, "Hair QI", 0x5fe291, 0x0ced66f0u, 9416, [](void *self, uint32_t riid, void **ppv) {
        return nTSUICAS::cTSUICASComponentHairAdapters::QueryInterface(static_cast<nTSUICAS::cTSUICASComponentHair *>(self), nullptr,
                                                                             riid, ppv);
    });
}

DIFF_TEST(cTSUICASComponentPetGenetics_QueryInterface, 0x600f33)
{
    RunChain(ctx, "PetGenetics QI", 0x600f33, 0x11390e39u, 9417, [](void *self, uint32_t riid, void **ppv) {
        return nTSUICAS::cTSUICASComponentPetGeneticsAdapters::QueryInterface(
            static_cast<nTSUICAS::cTSUICASComponentPetGenetics *>(self), nullptr, riid, ppv);
    });
}

// cTSHairFilter::QueryInterface, 0x5fe25b. riid 0xd0b524cc stores this and AddRefs (virtual); others go to
// cTSFragmentFilterBase::QueryInterface (0x759042), and a null ppv returns false before the riid is looked at.
DIFF_TEST(cTSHairFilter_QueryInterface, 0x5fe25b)
{
    RunChain(ctx, "HairFilter QI", 0x5fe25b, 0xd0b524ccu, 9418, [](void *self, uint32_t riid, void **ppv) {
        return nTSUICAS::CASPartFilterAdapters::QueryHairInterface(static_cast<nTSUICAS::cTSHairFilter *>(self), nullptr, riid, ppv);
    });
}
