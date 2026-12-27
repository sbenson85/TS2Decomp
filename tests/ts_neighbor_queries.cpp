// Differential tests for the neighbour queries (src/ts/NeighborQueries.*): the free functions that go from a neighbour, a
// person or a person-data id to the neighbour, its family, its person and its attributes. Fixture:
// tests/ts_services_fixture.h (the game's managers as recording fakes).
#include "game/vtable.h"
#include "ifaces/cITSPerson.h"
#include "ts/NeighborQueries.h"
#include "ts/cTSNeighbor.h"
#include "ts_services_fixture.h"

#include <cstdint>
#include <random>

namespace {
using namespace svcfx;

constexpr uint32_t kGlobalsCell = 0x10cc288; // TSGlobals
constexpr unsigned kSeeds = 400;

// The fakes.
enum : unsigned { kGlobals, kNeighbors, kNeighbor, kFamilies, kHood, kInventory, kToken, kObjectDefs, kObjects, kPerson };
constexpr ValueKinds kValueKinds[] = {{kInventory, "d"}};

// The inventory's tokens: the one found, and the end.
void *gTokens[2];

// FindToken / TokensEnd: an iterator (a token's address) into the caller's slot, whose address is the answer.
uint32_t FindToken(Obj *self, uint32_t *a)
{
    *reinterpret_cast<uint32_t *>(uintptr_t(a[0])) = P(&gTokens[self->value[0] & 1]);
    return a[0];
}
uint32_t TokensEnd(Obj *, uint32_t *a)
{
    *reinterpret_cast<uint32_t *>(uintptr_t(a[0])) = P(&gTokens[1]);
    return a[0];
}

// One seed's managers. `missing` picks at most one object that is not there (11: all are), so every early return is taken;
// the 16-bit answers carry noise above the word.
void BuildManagers(Globals &globals, std::mt19937 &rng, bool globalsMayMiss)
{
    const uint32_t missing = rng() % 12;
    auto there = [&](unsigned which, unsigned fake) { return missing == which ? nullptr : static_cast<const void *>(&F(fake)); };
    globals.Set(kGlobalsCell, globalsMayMiss ? there(0, kGlobals) : &F(kGlobals));
    Obj &app = F(kGlobals);
    app.Set(6, "", there(1, kHood));
    app.Set(9, "", there(2, kFamilies));
    app.Set(10, "", there(3, kNeighbors));
    app.Set(24, "", &F(kObjectDefs));
    app.Set(26, "", there(4, kObjects));
    F(kNeighbors).Set(16, "dd", there(5, kNeighbor));
    F(kNeighbors).Set(17, "d", there(6, kNeighbor));
    F(kNeighbor).Set(8, "", rng());
    F(kNeighbor).Set(15, "", rng());
    F(kNeighbor).Set(16, "d", rng());
    F(kFamilies).Set(11, "d", rng());
    F(kHood).Set(39, "d", there(7, kInventory));
    F(kInventory).value[0] = missing == 8; // the end: no such token
    F(kInventory).Set(25, "pdddddd", 0, FindToken);
    F(kInventory).Set(29, "p", 0, TokensEnd);
    gTokens[0] = const_cast<void *>(there(9, kToken));
    gTokens[1] = nullptr;
    const uint32_t count = rng() % 7; // properties: the number wanted is the fourth
    F(kToken).Set(18, "", (rng() & 0xffff0000) | (rng() % 16 ? count : 0x8000 + count));
    F(kToken).Set(21, "d", rng());
    F(kObjectDefs).Set(14, "d", rng());
    F(kObjects).Set(43, "d", missing == 10 || rng() % 3 == 0 ? nullptr : static_cast<const void *>(&F(kPerson)));
    F(kPerson).Set(10, "dd", rng());
    F(kPerson).Set(57, "", rng());
}

// Both sides on the same managers: the answer, every call and the reference counts.
template <class Call> void Compare(difftest::Context &ctx, const char *what, bool globalsMayMiss, Call &&call)
{
    for (uint32_t seed = 0; seed < kSeeds; ++seed) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            ResetAll();
            std::mt19937 rng(seed * 7919u + 5);
            Globals globals;
            BuildManagers(globals, rng, globalsMayMiss);
            const uint32_t answer = call(side == 0, rng);
            Blob &b = blobs[side];
            b.push_back(answer);
            b.insert(b.end(), gEv.begin(), gEv.end());
            CaptureFakes(b, kValueKinds);
        }
        Same(ctx, blobs[0], blobs[1], what, seed);
    }
}

// An answer that is one of the fakes (or none), as its record.
uint32_t Object(void *answer) { return Norm(P(answer)); }
} // namespace

DIFF_TEST(NeighborQueries_FamilyOfNeighbor, 0x54a5e0)
{
    Compare(ctx, "FamilyOfNeighbor", true, [&](bool original, std::mt19937 &rng) {
        const uint32_t id = rng();
        return P(original ? ctx.Original<void *(__cdecl *)(uint32_t)>(0x54a5e0)(id) : FamilyOfNeighbor(id));
    });
}

DIFF_TEST(NeighborQueries_NeighborOfPerson, 0x54a950)
{
    Compare(ctx, "NeighborOfPerson", true, [&](bool original, std::mt19937 &rng) {
        auto *person = As<ifaces::cITSPerson>(rng() % 8 ? &F(kPerson) : nullptr);
        return Object(original ? ctx.Original<void *(__cdecl *)(void *)>(0x54a950)(person) : NeighborOfPerson(person));
    });
}

DIFF_TEST(NeighborQueries_NeighborExtraMembers, 0x54aa00)
{
    Compare(ctx, "NeighborExtraMembers", false, [&](bool original, std::mt19937 &rng) {
        const uint32_t id = rng();
        return original ? ctx.Original<uint32_t(__cdecl *)(uint32_t)>(0x54aa00)(id) : NeighborExtraMembers(id);
    });
}

DIFF_TEST(NeighborQueries_PersonDataOf, 0x54aad0)
{
    Compare(ctx, "PersonDataOf", false, [&](bool original, std::mt19937 &rng) {
        const uint32_t id = rng();
        return P(original ? ctx.Original<void *(__cdecl *)(uint32_t)>(0x54aad0)(id) : PersonDataOf(id));
    });
}

DIFF_TEST(NeighborQueries_PersonAttribute, 0x54ab60)
{
    Compare(ctx, "PersonAttribute", false, [&](bool original, std::mt19937 &rng) {
        // The managers asked unchecked are always there.
        F(kGlobals).Set(10, "", &F(kNeighbors));
        F(kGlobals).Set(26, "", &F(kObjects));
        const uint32_t id = rng(), field = rng();
        return original ? ctx.Original<uint32_t(__cdecl *)(uint32_t, uint32_t)>(0x54ab60)(id, field) : PersonAttribute(id, field);
    });
}

DIFF_TEST(NeighborQueries_IsBigfoot, 0x54b0b0)
{
    uint32_t bigfeet = 0;
    Compare(ctx, "IsBigfoot", true, [&](bool original, std::mt19937 &rng) {
        auto *const person = rng() % 8 ? &F(kPerson) : nullptr;
        // Only al is the answer.
        const uint32_t answer = (original ? ctx.Original<uint32_t(__cdecl *)(void *)>(0x54b0b0)(person)
                                          : IsBigfoot(As<ifaces::cITSPerson>(person))) & 0xff;
        bigfeet += answer;
        return answer;
    });
    ++ctx.cases;
    if (!bigfeet || bigfeet == 2 * kSeeds) ctx.Fail("%u of them are Bigfoot", bigfeet);
}

DIFF_TEST(NeighborQueries_IsBigfootNeighbor, 0x54b050)
{
    uint32_t bigfeet = 0;
    Compare(ctx, "IsBigfootNeighbor", false, [&](bool original, std::mt19937 &rng) {
        // The table of objects is asked unchecked.
        F(kGlobals).Set(26, "", &F(kObjects));
        auto *const neighbor = rng() % 8 ? &F(kNeighbor) : nullptr;
        // Only al is the answer.
        const uint32_t answer = (original ? ctx.Original<uint32_t(__cdecl *)(void *)>(0x54b050)(neighbor)
                                          : IsBigfootNeighbor(As<cITSNeighbor>(neighbor))) & 0xff;
        bigfeet += answer;
        return answer;
    });
    ++ctx.cases;
    if (!bigfeet || bigfeet == 2 * kSeeds) ctx.Fail("%u of them are Bigfoot", bigfeet);
}

DIFF_TEST(NeighborQueries_PersonOfNeighbor, 0x54ac40)
{
    Compare(ctx, "PersonOfNeighbor", true, [&](bool original, std::mt19937 &rng) {
        auto *neighbor = As<cITSNeighbor>(rng() % 8 ? &F(kNeighbor) : nullptr);
        return Object(original ? ctx.Original<void *(__cdecl *)(void *)>(0x54ac40)(neighbor) : PersonOfNeighbor(neighbor));
    });
}

// Narrowing: the token found is always there. The original counts and asks one without a check for null (0x54ad00, at
// 0x54ad7d: the check at 0x54ad74 is only the count's).
DIFF_TEST(NeighborQueries_SecondaryAspirationOfNeighbor, 0x54ad00)
{
    uint32_t found = 0;
    Compare(ctx, "SecondaryAspirationOfNeighbor", false, [&](bool original, std::mt19937 &rng) {
        // The managers asked unchecked are always there.
        F(kGlobals).Set(6, "", &F(kHood));
        F(kHood).Set(39, "d", &F(kInventory));
        gTokens[0] = &F(kToken);
        found += F(kInventory).value[0] == 0;
        // Only ax is the answer.
        const uint32_t answer =
            original ? ctx.Original<uint32_t(__cdecl *)(void *)>(0x54ad00)(&F(kNeighbor))
                     : static_cast<uint32_t>(SecondaryAspirationOfNeighbor(As<cITSNeighbor>(&F(kNeighbor))));
        return answer & 0xffff;
    });
    ++ctx.cases;
    if (!found || found == 2 * kSeeds) ctx.Fail("%u of them have one", found);
}
