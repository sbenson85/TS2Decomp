// Differential tests for what the standard action tool asks about sims, objects and the lot
// (src/ts/StandardActionQueries.h), and for where it lets a sim stand (src/ts/GoHerePlacement.h). The world:
// tests/ts_user_tool_standard_action_fx.h.
#include "ts_user_tool_standard_action_fx.h"

#include "ts/GoHerePlacement.h"
#include "ts/StandardActionQueries.h"

#include <cstdint>
#include <cstring>

using namespace actionfx;

namespace {

constexpr uint32_t kTrials = 600;

// Compares ours with the original at the RVA in the world; `body(rng, call)` logs what the call gave.
template <class Ours, class Body>
void CompareCalls(difftest::Context &ctx, uint32_t rva, Ours ours, size_t outcomes, uint32_t trials, Body body)
{
    ActionServices services;
    const auto original = Original(ctx, rva, ours);
    CompareSeeded(ctx, outcomes, trials, [&](Rng &rng) {
        services.Reset(rng);
        body(rng, gSide ? ours : original);
        LogTexts();
    });
}

FakeObject *AnyObject(Rng &rng) { return ObjectAt(int(rng.Below(kObjects))); }

Tile AnyTile(Rng &rng) { return {int32_t(rng.Below(12)), int32_t(rng.Below(12)), int32_t(rng.Below(3)), 0, {}}; }

uint64_t gYes, gNo;
void Count(bool answer) { ++(answer ? gYes : gNo); }
void RequireBothAnswers(difftest::Context &ctx, uint64_t count)
{
    fuzz::RequireOccurred(ctx, "the answer was yes", gYes, count);
    fuzz::RequireOccurred(ctx, "the answer was no", gNo, count);
    gYes = gNo = 0;
}

} // namespace

// ---- the sims and the camera ----

DIFF_TEST(StandardAction_SelectedPerson, 0x68c554)
{
    CompareCalls(ctx, 0x68c554, &standardaction::SelectedPerson, 4, 100,
                 [](Rng &, auto call) { Log("selected %s", Name(call()).c_str()); });
}
DIFF_TEST(StandardAction_HasHouseholdNumber, 0x54b300)
{
    CompareCalls(ctx, 0x54b300, &standardaction::HasHouseholdNumber, 8, 400, [](Rng &rng, auto call) {
        Sim &sim = A().sim[rng.Below(kSims)];
        const bool household = call(AsPerson(sim));
        Log("%d is a household's: %d", int16_t(sim.familyNumber), household);
        Count(household);
    });
    RequireBothAnswers(ctx, 50);
}
DIFF_TEST(StandardAction_IsFirstPersonCamera, 0xc24eb0)
{
    CompareCalls(ctx, 0xc24eb0, &standardaction::IsFirstPersonCamera, 2, 400, [](Rng &rng, auto call) {
        A().isFirstPerson = rng.Chance(60);
        // Before the game has made its scene, nobody looks through a camera.
        if (rng.Chance(10)) *GameAddress<const void *>(0x10cc458) = nullptr;
        const bool answer = call();
        *GameAddress<const void *>(0x10cc458) = &W().sceneSystem;
        Log("first person %d", answer);
        Count(answer);
    });
    RequireBothAnswers(ctx, 50);
}

// ---- the lot ----

DIFF_TEST(StandardAction_HasDeepSnow, 0x68c58d)
{
    CompareCalls(ctx, 0x68c58d, &standardaction::HasDeepSnow, 2, 400, [](Rng &, auto call) {
        const bool snow = call();
        Log("snow %d", snow);
        Count(snow);
    });
    RequireBothAnswers(ctx, 50);
}
DIFF_TEST(StandardAction_IsOpenAirTile, 0x7e1850)
{
    CompareCalls(ctx, 0x7e1850, &standardaction::IsOpenAirTile, 50, kTrials, [](Rng &rng, auto call) {
        const Tile tile = AnyTile(rng);
        const bool answer = call(&tile);
        Log("%d %d %d is open air: %d", tile.x, tile.y, tile.level, answer);
        Count(answer);
    });
    RequireBothAnswers(ctx, 100);
}
DIFF_TEST(StandardAction_PickLotImposter, 0x68bf4c)
{
    CompareCalls(ctx, 0x68bf4c, &standardaction::PickLotImposter, 150, 1500, [](Rng &rng, auto call) {
        const int32_t mouse[2] = {int32_t(rng.Below(640)), int32_t(rng.Below(480))};
        float point[3] = {-1.0f, -2.0f, -3.0f};
        void *lot = nullptr;
        auto *const window = rng.Chance(95) ? reinterpret_cast<cITSWinSceneGraph *>(&W().window) : nullptr;
        // A window without a scene.
        static Table bare = [] {
            Table table = T().window;
            table.On(35, [](Plain *, void *) -> void * { return nullptr; });
            return table;
        }();
        if (rng.Chance(5)) W().window.vt = bare.Slots();
        const bool found = call(mouse, point, window, 0x1234567, &lot);
        Log("lot %d %s at %s", found, Name(lot).c_str(), Words(point, 3).c_str());
        if (lot) static_cast<Plain *>(lot)->count.Drop();
        Count(found);
    });
    RequireBothAnswers(ctx, 200);
}

// ---- objects ----

DIFF_TEST(StandardAction_CreateMarker, 0x68d975)
{
    CompareCalls(ctx, 0x68d975, &standardaction::CreateMarker, 16, 400, [](Rng &rng, auto call) {
        const uint32_t flags = rng.Below(16);
        const int16_t id = call(uint8_t(flags));
        Log("marker for %u: %d", flags, id);
        Count(id != 0);
    });
    RequireBothAnswers(ctx, 10);
}
DIFF_TEST(StandardAction_IsOutOfStockSign, 0x68c601)
{
    CompareCalls(ctx, 0x68c601, &standardaction::IsOutOfStockSign, 12, 400, [](Rng &rng, auto call) {
        FakeObject *const object = AnyObject(rng);
        const bool sign = call(object);
        Log("%s is a sign: %d", Name(object).c_str(), sign);
        Count(sign);
    });
    RequireBothAnswers(ctx, 50);
}
DIFF_TEST(StandardAction_IsNamedToPlayer, 0x68c56a)
{
    CompareCalls(ctx, 0x68c56a, &standardaction::IsNamedToPlayer, 12, 400, [](Rng &rng, auto call) {
        FakeObject *const object = AnyObject(rng);
        const bool named = call(object);
        Log("%s is named: %d", Name(object).c_str(), named);
        Count(named);
    });
    RequireBothAnswers(ctx, 50);
}
DIFF_TEST(StandardAction_DescribeOutOfStock, 0x68c18f)
{
    CompareCalls(ctx, 0x68c18f, &standardaction::DescribeOutOfStock, 12, kTrials, [](Rng &rng, auto call) {
        FakeObject *const object = AnyObject(rng);
        const auto article = int16_t(object->attribute[0x10]);
        if (article >= 0 && rng.Chance(8)) ObjectAt(article)->info = nullptr;
        cRZString text("before");
        const bool described = call(object, text.AsInterface());
        Log("sold out %d: %s", described, text.ToChar());
        Count(described);
    });
    RequireBothAnswers(ctx, 50);
}
// The level's text calls cTSUserToolObjectForSale::DescribePriceLevel (0x54cda0), with PriceLevelFactor stood in on both sides.
DIFF_TEST(StandardAction_DescribePrice, 0x68bea2)
{
    CompareCalls(ctx, 0x68bea2, &standardaction::DescribePrice, 30, kTrials, [](Rng &rng, auto call) {
        FakeObject *const object = rng.Chance(95) ? AnyObject(rng) : nullptr;
        A().forSale |= rng.Next();
        cRZString text("before");
        const bool described = call(object, text.AsInterface());
        Log("price %d: %s", described, text.ToChar());
        Count(described);
    });
    RequireBothAnswers(ctx, 50);
}
DIFF_TEST(StandardAction_GetNothingToDoText, 0x68da51)
{
    CompareCalls(ctx, 0x68da51, &standardaction::GetNothingToDoText, 8, 400, [](Rng &rng, auto call) {
        // A text that was there before is let go.
        cIGZString *text = nullptr;
        if (rng.Chance(50)) {
            TextAt(kMoney)->AddRef();
            text = TextAt(kMoney)->AsInterface();
        }
        const bool found = call(rng.Chance(50), &text);
        Log("text %d: %s", found, text ? text->ToChar() : "(null)");
        if (text) text->Release();
        Count(found);
    });
    RequireBothAnswers(ctx, 50);
}
DIFF_TEST(StandardAction_SetAskedWithShift, 0x68dcae)
{
    CompareCalls(ctx, 0x68dcae, &standardaction::SetAskedWithShift, 100, 400, [](Rng &rng, auto call) {
        FakeObject *const object = AnyObject(rng);
        object->stateFlags = rng.Next() << 8 | rng.Next();
        call(object, rng.Chance(50));
        Log("flags %#x", object->stateFlags);
    });
}
DIFF_TEST(StandardAction_SetAskedWithShiftOnParts, 0x68dc28)
{
    uint64_t several = 0;
    CompareCalls(ctx, 0x68dc28, &standardaction::SetAskedWithShiftOnParts, 100, 400, [&](Rng &rng, auto call) {
        FakeObject *const object = AnyObject(rng);
        call(object, rng.Chance(50));
        several += object->multiTile && object->tracker->lead->next;
    });
    fuzz::RequireOccurred(ctx, "the object had several parts", several, 100);
}
DIFF_TEST(StandardAction_SendObjectClicked, 0x68daa9)
{
    CompareCalls(ctx, 0x68daa9, &standardaction::SendObjectClicked, 50, 300, [](Rng &rng, auto call) {
        FakeObject *const object = rng.Chance(85) ? AnyObject(rng) : nullptr;
        FakeObject *const marker = rng.Chance(50) ? AnyObject(rng) : nullptr;
        // Object ids are 16-bit words that go into the message with their sign.
        if (object && rng.Chance(20)) object->id = -3;
        if (marker && rng.Chance(20)) marker->id = -7;
        call(object, marker);
    });
}

// ---- where a sim stands ----

// The objects about the point stand on whole tiles with rectangles on the 1/8 grid, and most margins are on it too, so that
// a point lies on an edge, and as far from one side as from the other, now and then.
DIFF_TEST(StandardAction_PushClearOfObjects, 0x7e9e40)
{
    uint64_t moved = 0, stayed = 0, doors = 0;
    CompareCalls(ctx, 0x7e9e40, &gohere::PushClearOfObjects, 400, 4000, [&](Rng &rng, auto call) {
        static constexpr float kMargins[] = {0.0f, 0.125f, 0.25f, 0.4f, 0.4f, 0.5f};
        FakeObject *const subject = AnyObject(rng);
        const WorldPoint point = {float(16 + rng.Below(64)) * 0.125f, float(16 + rng.Below(64)) * 0.125f, int32_t(rng.Below(3))};
        for (int i = 0; i < kObjects; ++i) {
            ObjectAt(i)->fixed[0] = int32_t(point.x) + int32_t(rng.Below(3)) - 1;
            ObjectAt(i)->fixed[1] = int32_t(point.y) + int32_t(rng.Below(3)) - 1;
        }
        const float margin = rng.Pick(kMargins);
        const bool ignorePeople = rng.Chance(40), avoidDoors = rng.Chance(60);
        const uint64_t before = A().pushes;
        WorldPoint out = {-1.0f, -1.0f, -1};
        const WorldPoint *const result = call(&out, subject, &point, margin, ignorePeople, avoidDoors);
        Log("from %s to %s, %d", Words(&point, 3).c_str(), Words(&out, 3).c_str(), result == &out);
        ++(std::memcmp(&point, &out, sizeof(out)) ? moved : stayed);
        doors += avoidDoors && A().pushes != before;
    });
    fuzz::RequireOccurred(ctx, "the point moved", moved, 500);
    fuzz::RequireOccurred(ctx, "the point stayed", stayed, 500);
    fuzz::RequireOccurred(ctx, "the point was near a door or an object", doors, 500);
}
DIFF_TEST(StandardAction_PushClearOfWalls, 0x68d50e)
{
    uint64_t moved = 0;
    CompareCalls(ctx, 0x68d50e, &gohere::PushClearOfWalls, 400, 4000, [&](Rng &rng, auto call) {
        static constexpr float kMargins[] = {0.25f, 0.45f, 0.45f, 0.5f, 0.0f};
        const auto place = [&rng] {
            return rng.Chance(80) ? float(32 + rng.Below(128)) * 0.0625f : float(2000 + rng.Below(8000)) / 1000.0f;
        };
        const WorldPoint point = {place(), place(), int32_t(rng.Below(3))};
        if (rng.Chance(50)) A().walls = 0x01041041u << rng.Below(6); // one wall of each tile
        const float margin = rng.Pick(kMargins);
        WorldPoint out = {-1.0f, -1.0f, -1};
        const WorldPoint *const result = call(&out, AsPerson(A().sim[0]), &point, margin);
        Log("from %s to %s, %d", Words(&point, 3).c_str(), Words(&out, 3).c_str(), result == &out);
        moved += std::memcmp(&point, &out, sizeof(out)) != 0;
    });
    fuzz::RequireOccurred(ctx, "the point moved", moved, 1000);
}
