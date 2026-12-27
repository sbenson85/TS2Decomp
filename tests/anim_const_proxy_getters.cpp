// Differential tests for the plain getters of the constant animation's record proxies: cIKChainConstProxy,
// cIKTargetConstProxy and cEventChannelConstProxy (nGZSceneDBAnim). Each slot that takes nothing and only answers a
// field, a field's address or a face of the owner, and the chain's two target lookups by index. Most of the image's
// bodies here are shared with unrelated classes, so they have no test of their own by RVA.
//
// Both sides call the slot on the same record (random bytes), under the image's vtable and then under our class's, so
// the answers are compared as they are. The owner is a stand-in: random words, its vbptr leading to a vbtable of
// distinct distances (which face of the owner is answered shows). A null owner answers null for its faces.

#include "difftest.h"
#include "sg/cEventChannelConstProxy.h"
#include "sg/cIKChainConstProxy.h"
#include "sg/cIKTargetConstProxy.h"
#include "shape.h"

#include <cstdint>
#include <cstring>
#include <random>

namespace {

using namespace nGZSceneDBAnim;

constexpr uint32_t kOwnerVbptr = 0x1c; // cSGResource's, at the same place in cAnimResourceConst

struct Getter {
    unsigned slot;
    const char *name;
    bool ownerFace = false; // answers null without an owner
};

struct Fixture {
    uint32_t vbtable[4];
    uint32_t owner[0x40];
    uint8_t record[0x50];

    void Draw(std::mt19937 &rng, bool withOwner)
    {
        for (unsigned i = 0; i < 4; ++i) vbtable[i] = 0x100 * (i + 1) + rng() % 0x40 * 4;
        for (uint32_t &word : owner) word = rng();
        owner[kOwnerVbptr / 4] = shape::P(vbtable);
        for (uint8_t &byte : record) byte = uint8_t(rng());
        SetWord(4, withOwner ? shape::P(owner) : 0);
    }
    void SetWord(uint32_t at, uint32_t word) { std::memcpy(record + at, &word, sizeof(word)); }

    template <class... Args> uint32_t Call(const void *const *vtable, unsigned slot, Args... args)
    {
        SetWord(0, shape::P(vtable));
        return reinterpret_cast<uint32_t(__thiscall *)(void *, Args...)>(const_cast<void *>(vtable[slot]))(record,
                                                                                                          args...);
    }
};

template <class Proxy> const void *const *OurVtable()
{
    static const uint32_t face[] = {0};
    return shape::Ours<Proxy>(face).face[0];
}

template <class Proxy, size_t N>
void TestGetters(difftest::Context &ctx, uint32_t imageVtable, const Getter (&getters)[N])
{
    const auto *const original = static_cast<const void *const *>(ctx.image.At(imageVtable));
    const void *const *const ours = OurVtable<Proxy>();
    std::mt19937 rng(imageVtable);
    static Fixture fixture;
    for (const Getter &getter : getters) {
        for (int i = 0; i < 200; ++i) {
            const bool withOwner = !getter.ownerFace || i % 4 != 0;
            fixture.Draw(rng, withOwner);
            const Fixture before = fixture;
            const uint32_t expected = fixture.Call(original, getter.slot);
            const uint32_t got = fixture.Call(ours, getter.slot);
            ++ctx.cases;
            if (expected != got)
                ctx.Fail("slot %u %s: original %08x, ours %08x%s", getter.slot, getter.name, expected, got,
                         withOwner ? "" : " (no owner)");
            if (std::memcmp(before.vbtable, fixture.vbtable, sizeof(before.vbtable)) != 0 ||
                std::memcmp(before.owner, fixture.owner, sizeof(before.owner)) != 0 ||
                std::memcmp(before.record + 4, fixture.record + 4, sizeof(before.record) - 4) != 0)
                ctx.Fail("slot %u %s: wrote to the record or its owner", getter.slot, getter.name);
        }
    }
}

} // namespace

DIFF_TEST(IKChainConstProxy_Getters, 0xa33110)
{
    static const Getter getters[] = {
        {1, "AddRef"},           {2, "Release"},           {6, "GetOwnerInfo", true}, {25, "GetOwner"},
        {26, "GetName"},         {27, "GetSwappedName"},   {28, "GetName3"},          {29, "GetSwappedName3"},
        {30, "GetName5"},        {31, "GetSwappedName5"},  {32, "GetName7"},          {33, "GetName8"},
        {34, "GetName9"},        {35, "GetNameCrc"},       {36, "GetSwappedNameCrc"}, {37, "GetName3Crc"},
        {38, "GetName5Crc"},     {39, "GetSwappedName3Crc"}, {40, "GetSwappedName5Crc"}, {41, "GetName7Crc"},
        {42, "GetName8Crc"},     {43, "GetSwappedName8Crc"}, {44, "GetName9Crc"},     {45, "GetRef"},
        {47, "GetTargetCount"},
    };
    TestGetters<cIKChainConstProxy>(ctx, 0xe685a4, getters);

    const auto *const original = static_cast<const void *const *>(ctx.image.At(0xe685a4));
    const void *const *const ours = OurVtable<cIKChainConstProxy>();
    std::mt19937 rng(23);
    static Fixture fixture;
    for (int i = 0; i < 400; ++i) {
        fixture.Draw(rng, true);
        const unsigned slot = i % 2 ? 24 : 23; // GetTargetAt, GetTargetAtConst
        const uint32_t index = rng() % 4 ? rng() % 64 : rng();
        const uint32_t expected = fixture.Call(original, slot, index);
        const uint32_t got = fixture.Call(ours, slot, index);
        ++ctx.cases;
        if (expected != got) ctx.Fail("slot %u, target %u: original %08x, ours %08x", slot, index, expected, got);
    }
}

DIFF_TEST(IKTargetConstProxy_Getters, 0xa32de0)
{
    static const Getter getters[] = {
        {1, "AddRef"},    {2, "Release"},  {6, "GetOwnerInfo", true}, {15, "GetFlag"},
        {16, "GetName"},  {17, "GetSwappedName"}, {18, "GetName3"},   {19, "GetName4"},
        {20, "GetName5"}, {21, "GetName6"}, {22, "GetCrc1"},          {23, "GetCrc2"},
        {24, "GetCrc3"},  {25, "GetCrc4"}, {26, "GetCrc5"},           {27, "GetCrc6"},
    };
    TestGetters<cIKTargetConstProxy>(ctx, 0xe68504, getters);
}

DIFF_TEST(EventChannelConstProxy_Getters, 0xa29330)
{
    static const Getter getters[] = {
        {1, "AddRef"},    {2, "Release"}, {14, "AsPersist"}, {15, "AsPersistConst"}, {17, "GetOwner", true},
        {23, "GetOwnerInfo", true},
    };
    TestGetters<cEventChannelConstProxy>(ctx, 0xe67f50, getters);
}
