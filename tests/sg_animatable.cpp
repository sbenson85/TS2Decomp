// Differential tests for the vtordisp thunks of nTSSG::cAnimatable's virtual-base faces (the tables at +424, +432 and
// +444) that lead to getters. Each thunk computes this - vtordisp - N (the vtordisp is the dword at this - 4) and then
// reads a field of the result or returns its address. Since lane 261127v the class is ours: its tables hold our
// compiler's thunks, and the image's (each listed here by RVA) are no longer hooked (docs/verification.md, compiler
// adjustor thunks only in our tables). Each case makes one of our objects (cAnimatable::Create), copies its bytes to two
// buffers, fills every byte that is not one of our table or vbtable pointers with drawn ones, writes a vtordisp of 0, 4 or
// 8, and runs the image's thunk on one copy and our table's slot (the same face, the same slot) on the other.
// Checked: the result (the full 32 bits for dword and address results, the float bits for float results, which both
// return in st0, and only al for the byte result, since the image's thunk writes nothing else), and that neither side
// wrote to its buffer.
#include "code_patch.h"
#include "difftest.h"
#include "sg/cAnimatable.h"
#include "sg/cCompositionTreeNodeImpl.h"

#include <windows.h>

#include <cstdint>
#include <cstring>
#include <random>

namespace {

using nTSSG::cAnimatable;

constexpr uint32_t kSize = cAnimatable::kSize;

// The result as bits, for comparison. Addresses are compared as offsets from the buffer they point into.
uint32_t Bits(uint32_t v, const uint8_t *) { return v; }
uint32_t Bits(uint8_t v, const uint8_t *) { return v; }
uint32_t Bits(float v, const uint8_t *)
{
    uint32_t b;
    std::memcpy(&b, &v, sizeof(b));
    return b;
}
uint32_t Bits(void *p, const uint8_t *base)
{
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p) - reinterpret_cast<uintptr_t>(base));
}

// Our module's image (its tables and vbtables lie in it).
bool InOurModule(uint32_t w)
{
    static const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    static const uintptr_t size = [] {
        const auto *dos = reinterpret_cast<const IMAGE_DOS_HEADER *>(base);
        const auto *nt = reinterpret_cast<const IMAGE_NT_HEADERS *>(base + dos->e_lfanew);
        return uintptr_t(nt->OptionalHeader.SizeOfImage);
    }();
    return w >= base && w < base + size;
}

// One of our objects' bytes: the table and vbtable words kept, the rest drawn; the vtordisp before `face` set.
struct Image {
    alignas(16) uint8_t bytes[kSize];
};
Image gMade;

void MakeTemplate()
{
    nTSSG::cIObject *const face = cAnimatable::Create();
    auto *const self = reinterpret_cast<uint8_t *>(face) - cAnimatable::kObjectFace;
    std::memcpy(gMade.bytes, self, kSize);
    nTSSG::animatable_faces::cAnimatableAdapters::DeletingDestructor(self, nullptr, 1);
}

void Fill(uint8_t *buf, std::mt19937 &rng, uint32_t face, uint32_t disp)
{
    for (uint32_t at = 0; at < kSize; at += 4) {
        uint32_t w;
        std::memcpy(&w, gMade.bytes + at, 4);
        if (!InOurModule(w)) w = uint32_t(rng());
        std::memcpy(buf + at, &w, 4);
    }
    std::memcpy(buf + face - 4, &disp, sizeof(disp));
}

// A thunk whose result is returned in eax, al, st0 or as an address (R).
template <typename R>
void CheckThunk(difftest::Context &ctx, const char *name, uint32_t rva, uint32_t face, unsigned slot, std::mt19937 &rng,
                int trials)
{
    using Fn = R(__thiscall *)(void *);
    auto orig = ctx.Original<Fn>(rva);
    static const uint32_t kDisps[3] = {0, 4, 8};
    for (int i = 0; i < trials; ++i) {
        Image init, a, b;
        Fill(init.bytes, rng, face, kDisps[rng() % 3]);
        a = init;
        b = init;
        void *const tableB = *reinterpret_cast<void **>(b.bytes + face);
        const Fn ours = reinterpret_cast<const Fn *>(tableB)[slot];
        R ra = orig(a.bytes + face);
        R rb = ours(b.bytes + face);
        ++ctx.cases;
        uint32_t xa = Bits(ra, a.bytes);
        uint32_t xb = Bits(rb, b.bytes);
        if (xa != xb) ctx.Fail("%s: original 0x%08x, ours 0x%08x", name, xa, xb);
        if (std::memcmp(a.bytes, init.bytes, kSize) != 0) ctx.Fail("%s: the original wrote to its buffer", name);
        if (std::memcmp(b.bytes, init.bytes, kSize) != 0) ctx.Fail("%s: ours wrote to its buffer", name);
    }
}

constexpr uint32_t k424 = cAnimatable::kAggregateFace, k432 = cAnimatable::kObjectFace,
                   k444 = cAnimatable::kAnimatableFace;

} // namespace

// Slot 55 of +432, thunk 0x26e018: dword.
DIFF_TEST(cAnimatable_Vf432_55, 0x26e018)
{
    MakeTemplate();
    std::mt19937 rng(0x7a01);
    CheckThunk<uint32_t>(ctx, "Vf432_55", 0x26e018, k432, 55, rng, 20000);
}

// Slot 25 of +444, thunk 0x26fbdf: dword, no N.
DIFF_TEST(cAnimatable_Vf444_25, 0x26fbdf)
{
    MakeTemplate();
    std::mt19937 rng(0x7a02);
    CheckThunk<uint32_t>(ctx, "Vf444_25", 0x26fbdf, k444, 25, rng, 20000);
}

// Slot 20 of +432, thunk 0x26fc04: dword.
DIFF_TEST(cAnimatable_Vf432_20, 0x26fc04)
{
    MakeTemplate();
    std::mt19937 rng(0x7a03);
    CheckThunk<uint32_t>(ctx, "Vf432_20", 0x26fc04, k432, 20, rng, 20000);
}

// Slot 126 of +432, thunk 0x26fda5: float in st0.
DIFF_TEST(cAnimatable_Vf432_126, 0x26fda5)
{
    MakeTemplate();
    std::mt19937 rng(0x7a04);
    CheckThunk<float>(ctx, "Vf432_126", 0x26fda5, k432, 126, rng, 20000);
}

// Slot 26 of +444, thunk 0x26fdb0: float in st0, no N.
DIFF_TEST(cAnimatable_Vf444_26, 0x26fdb0)
{
    MakeTemplate();
    std::mt19937 rng(0x7a05);
    CheckThunk<float>(ctx, "Vf444_26", 0x26fdb0, k444, 26, rng, 20000);
}

// Slot 39 of +432, thunk 0x270558: dword.
DIFF_TEST(cAnimatable_Vf432_39, 0x270558)
{
    MakeTemplate();
    std::mt19937 rng(0x7a06);
    CheckThunk<uint32_t>(ctx, "Vf432_39", 0x270558, k432, 39, rng, 20000);
}

// Slot 134 of +432, thunk 0x271dac: byte in al (the rest of eax is not part of the result).
DIFF_TEST(cAnimatable_Vf432_134, 0x271dac)
{
    MakeTemplate();
    std::mt19937 rng(0x7a07);
    CheckThunk<uint8_t>(ctx, "Vf432_134", 0x271dac, k432, 134, rng, 20000);
}

// Slot 49 of +432, thunk 0x272197: dword.
DIFF_TEST(cAnimatable_Vf432_49, 0x272197)
{
    MakeTemplate();
    std::mt19937 rng(0x7a08);
    CheckThunk<uint32_t>(ctx, "Vf432_49", 0x272197, k432, 49, rng, 20000);
}

// Slot 37 of +432, thunk 0x2721a5: dword.
DIFF_TEST(cAnimatable_Vf432_37, 0x2721a5)
{
    MakeTemplate();
    std::mt19937 rng(0x7a09);
    CheckThunk<uint32_t>(ctx, "Vf432_37", 0x2721a5, k432, 37, rng, 20000);
}

// Slot 10 of +424, thunk 0x27253f: no result. The body (ret 0) never writes eax, so the return is not compared;
// both sides must leave their buffers unchanged.
DIFF_TEST(cAnimatable_Vf424_10, 0x27253f)
{
    MakeTemplate();
    using Fn = void(__thiscall *)(void *);
    auto orig = ctx.Original<Fn>(0x27253f);
    std::mt19937 rng(0x7a0a);
    static const uint32_t kDisps[3] = {0, 4, 8};
    for (int i = 0; i < 20000; ++i) {
        Image init, a, b;
        Fill(init.bytes, rng, k424, kDisps[rng() % 3]);
        a = init;
        b = init;
        const Fn ours = (*reinterpret_cast<const Fn *const *>(b.bytes + k424))[10];
        orig(a.bytes + k424);
        ours(b.bytes + k424);
        ++ctx.cases;
        if (std::memcmp(a.bytes, init.bytes, kSize) != 0) ctx.Fail("Vf424_10: the original wrote to its buffer");
        if (std::memcmp(b.bytes, init.bytes, kSize) != 0) ctx.Fail("Vf424_10: ours wrote to its buffer");
    }
}

// Slot 33 of +432, thunk 0x273339: dword.
DIFF_TEST(cAnimatable_Vf432_33, 0x273339)
{
    MakeTemplate();
    std::mt19937 rng(0x7a0b);
    CheckThunk<uint32_t>(ctx, "Vf432_33", 0x273339, k432, 33, rng, 20000);
}

// Slot 68 of +432, thunk 0x2737dc: dword.
DIFF_TEST(cAnimatable_Vf432_68, 0x2737dc)
{
    MakeTemplate();
    std::mt19937 rng(0x7a0c);
    CheckThunk<uint32_t>(ctx, "Vf432_68", 0x2737dc, k432, 68, rng, 20000);
}

// Slot 76 of +432, thunk 0x2737ea: dword.
DIFF_TEST(cAnimatable_Vf432_76, 0x2737ea)
{
    MakeTemplate();
    std::mt19937 rng(0x7a0d);
    CheckThunk<uint32_t>(ctx, "Vf432_76", 0x2737ea, k432, 76, rng, 20000);
}

// Slot 35 of +432, thunk 0x274062: dword.
DIFF_TEST(cAnimatable_Vf432_35, 0x274062)
{
    MakeTemplate();
    std::mt19937 rng(0x7a0e);
    CheckThunk<uint32_t>(ctx, "Vf432_35", 0x274062, k432, 35, rng, 20000);
}

// Slot 27 of +444, thunk 0x274070, no N: the address this - vtordisp - 0x6c.
DIFF_TEST(cAnimatable_Vf444_27, 0x274070)
{
    MakeTemplate();
    std::mt19937 rng(0x7a0f);
    CheckThunk<void *>(ctx, "Vf444_27", 0x274070, k444, 27, rng, 20000);
}

// Slot 53 of +432, thunk 0x275176: GetLocalTransform (the body 0x267740 copies the node's 28-byte transform to the
// caller's out and returns it). Compared: the returned address (as an offset into the out buffer), the out bytes, and
// that neither side wrote to the object.
DIFF_TEST(cAnimatable_Vf432_53, 0x275176)
{
    MakeTemplate();
    using Fn = void *(__thiscall *)(void *, void *);
    auto orig = ctx.Original<Fn>(0x275176);
    std::mt19937 rng(0x7a10);
    static const uint32_t kDisps[3] = {0, 4, 8};
    for (int i = 0; i < 20000; ++i) {
        Image init, a, b;
        Fill(init.bytes, rng, k432, kDisps[rng() % 3]);
        a = init;
        b = init;
        uint32_t outA[8], outB[8];
        for (uint32_t &w : outA) w = uint32_t(rng());
        std::memcpy(outB, outA, sizeof outA);
        const Fn ours = (*reinterpret_cast<const Fn *const *>(b.bytes + k432))[53];
        const uint32_t ra = Bits(orig(a.bytes + k432, outA), reinterpret_cast<const uint8_t *>(outA));
        const uint32_t rb = Bits(ours(b.bytes + k432, outB), reinterpret_cast<const uint8_t *>(outB));
        ++ctx.cases;
        if (ra != rb) ctx.Fail("Vf432_53: original returned out+0x%x, ours out+0x%x", ra, rb);
        if (std::memcmp(outA, outB, sizeof outA) != 0) ctx.Fail("Vf432_53: the transforms differ");
        if (std::memcmp(a.bytes, init.bytes, kSize) != 0) ctx.Fail("Vf432_53: the original wrote to its buffer");
        if (std::memcmp(b.bytes, init.bytes, kSize) != 0) ctx.Fail("Vf432_53: ours wrote to its buffer");
    }
}

// Slot 44 of +432, thunk 0x26e026: MakeIterator44 (the body 0x259bc0, the cIObjectV template's, ours
// cObject::MakeIterator44, which hand the object's composition Impl, out, the node, order and filter to the Impl's
// iterator builder 0xa37e40, ours cCompositionTreeNodeImpl::MakeTreeIterators). The builder stands in on both sides,
// logs its arguments and returns out, as it does. A vtordisp d is what a construction-time call sees: the face d bytes
// past where the object's layout puts it, so the object (a filled copy of the made one) is placed d bytes lower in the
// buffer and the face is called at the same buffer offset, with d in the word before it. Compared: the Impl and the
// node (as offsets from the object), out, order, filter, the return, and that neither side wrote to its buffer.
namespace {
struct BuildLog {
    uint32_t calls = 0, impl = ~0u, out = ~0u, node = ~0u, order = ~0u, filter = ~0u;
    bool operator==(const BuildLog &) const = default;
};
BuildLog gBuild;
uintptr_t gBuildBase = 0;
void *__fastcall StandBuild44(void *impl, void *, void *out, void *node, uint32_t order, void *filter)
{
    ++gBuild.calls;
    gBuild.impl = uint32_t(reinterpret_cast<uintptr_t>(impl) - gBuildBase);
    gBuild.out = uint32_t(reinterpret_cast<uintptr_t>(out));
    gBuild.node = uint32_t(reinterpret_cast<uintptr_t>(node) - gBuildBase);
    gBuild.order = order;
    gBuild.filter = uint32_t(reinterpret_cast<uintptr_t>(filter));
    return out; // as the builder does (its range is returned in out)
}
struct Shifted {
    alignas(16) uint8_t bytes[kSize + 16];
};
} // namespace

DIFF_TEST(cAnimatable_Vf432_44, 0x26e026)
{
    MakeTemplate();
    shape::StandIn build(0xa37e40, &nGZSceneGraph::cCompositionTreeNodeImpl::MakeTreeIterators, &StandBuild44);
    using Fn = void *(__thiscall *)(void *, void *, uint32_t, const void *);
    auto orig = ctx.Original<Fn>(0x26e026);
    const Fn ours = (*reinterpret_cast<const Fn *const *>(gMade.bytes + k432))[44];
    std::mt19937 rng(0x7a12);
    static const uint32_t kDisps[3] = {0, 4, 8};
    for (int i = 0; i < 20000; ++i) {
        const uint32_t disp = kDisps[rng() % 3];
        const uint32_t top = 8 - disp; // the object's offset in the buffer; the face is at 8 + k432 either way
        Image filled;
        Fill(filled.bytes, rng, k432, 0);
        Shifted init{}, a, b;
        std::memcpy(init.bytes + top, filled.bytes, kSize);
        std::memcpy(init.bytes + 8 + k432 - 4, &disp, 4);
        a = init;
        b = init;
        void *const out = reinterpret_cast<void *>(uintptr_t(rng()));
        const uint32_t order = rng();
        const void *const filter = reinterpret_cast<const void *>(uintptr_t(rng()));
        BuildLog logs[2];
        gBuild = {};
        gBuildBase = reinterpret_cast<uintptr_t>(a.bytes + top);
        const uint32_t ra = uint32_t(reinterpret_cast<uintptr_t>(orig(a.bytes + 8 + k432, out, order, filter)));
        logs[0] = gBuild;
        gBuild = {};
        gBuildBase = reinterpret_cast<uintptr_t>(b.bytes + top);
        const uint32_t rb = uint32_t(reinterpret_cast<uintptr_t>(ours(b.bytes + 8 + k432, out, order, filter)));
        logs[1] = gBuild;
        ++ctx.cases;
        if (ra != rb) ctx.Fail("Vf432_44: original returned 0x%x, ours 0x%x", ra, rb);
        if (!(logs[0] == logs[1]))
            ctx.Fail("Vf432_44 (vtordisp %u): builder called %u/%u times, Impl +0x%x vs +0x%x, node +0x%x vs +0x%x",
                     disp, logs[0].calls, logs[1].calls, logs[0].impl, logs[1].impl, logs[0].node, logs[1].node);
        if (logs[0].calls != 1) ctx.Fail("Vf432_44: the original called the builder %u times", logs[0].calls);
        if (std::memcmp(a.bytes, init.bytes, sizeof init.bytes) != 0) ctx.Fail("Vf432_44: the original wrote to its buffer");
        if (std::memcmp(b.bytes, init.bytes, sizeof init.bytes) != 0) ctx.Fail("Vf432_44: ours wrote to its buffer");
    }
}
