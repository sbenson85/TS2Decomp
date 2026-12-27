// Differential tests for what the food dialogs do with the food itself (docs/subsystems/ui-game/object-and-lot-dialogs.md):
//   - the token filters (src/ui/FoodTokenFilters.h): Accept 0x6fd791, 0x700698, 0x700c64, 0x7150cf; the judging table's
//     constructor 0x714d62 and destructor 0x715009
//   - food:: (src/ts/FoodStorage.h): StoreInFridge 0x54b490, PutInJuicer 0x549c30, TakeOutOfJuicer 0x549dc0,
//     CurrentLotInventory 0x54a3c0
// tests/ui_winproc_food_dialogs.cpp runs them once more from the dialogs.
//
// Narrowings:
//   - 0x700c64: how often the leftovers' filter reads the definition's fields is not compared: 0x700cbe and 0x700ccc read
//     0x4b, and 0x4c for the kind 0x25, and 0x700ccf answers without looking at either (GetField only
//     reads, 0x41b670); ours leaves the reads out.
//   - 0x54b490, 0x549c30: every item has an object and a token, and there is a Sim and a lot: 0x54b545, 0x54b5af, 0x54b4f6 and
//     0x549c50 use them through null; the dialogs only pass what they hold.
#include "ui_winproc_food_dialogs_fx.h"

#include <cstdint>
#include <cstring>
#include <map>
#include <random>
#include <string>
#include <vector>

using namespace invfx;

namespace {

// ---- Accept of the first three: every virtual call is logged (slot, receiver, argument) and answered from a script -----

struct Asked {
    int slot;
    const void *self;
    uint32_t argument;
    bool operator==(const Asked &) const = default;
};
struct Script {
    uint32_t flags, guid, category, kind, counted, other;
    void *selector, *definition;
};
std::vector<Asked> gAsked;
Script gScript;
int gManagerReferences;
bool gReadsAreLogged;

uint32_t __fastcall TokenGuid(const void *self, void *) { return gAsked.push_back({6, self, 0}), gScript.guid; }
uint32_t __fastcall TokenFlags(const void *self, void *) { return gAsked.push_back({8, self, 0}), gScript.flags; }
uint32_t __fastcall TokenCategory(const void *self, void *) { return gAsked.push_back({15, self, 0}), gScript.category; }
void *__fastcall FindRecord(const void *self, void *, uint32_t guid)
{
    return gAsked.push_back({14, self, guid}), gScript.selector;
}
uint32_t __fastcall ManagerAddRef(const void *, void *) { return static_cast<uint32_t>(++gManagerReferences); }
uint32_t __fastcall ManagerRelease(const void *, void *) { return static_cast<uint32_t>(--gManagerReferences); }
void *__fastcall SelectorDefinition(const void *self, void *) { return gAsked.push_back({4, self, 0}), gScript.definition; }
uint32_t __fastcall DefinitionField(const void *self, void *, uint32_t field)
{
    if (gReadsAreLogged) gAsked.push_back({3, self, field});
    return field == 0x4b ? gScript.kind : field == 0x4c ? gScript.counted : gScript.other;
}

template <class F> void *Slot(F *body) { return reinterpret_cast<void *>(body); }

uint32_t RandomField(std::mt19937 &rng)
{
    static const uint32_t kValues[] = {0x7c, 0xaa, 0x25, 0, 1, 0x7d, 0xab, 0x24};
    return rng() % 5 == 0 ? rng() : kValues[rng() % 8];
}

struct RawFilter {
    void **table;
    const void *definitions;
};

// The result (al), the sequence of calls, the references to the table and the filter itself, for random flag words (with
// garbage above their 16 bits), categories, kinds and missing things.
template <class Filter> void CheckAccept(difftest::Context &ctx, uint32_t rva, uint32_t seed, bool isLeftover)
{
    void *tokenTable[16] = {}, *managerTable[16] = {}, *selectorTable[5] = {}, *definitionTable[4] = {};
    tokenTable[6] = Slot(&TokenGuid), tokenTable[8] = Slot(&TokenFlags), tokenTable[15] = Slot(&TokenCategory);
    managerTable[1] = Slot(&ManagerAddRef), managerTable[2] = Slot(&ManagerRelease), managerTable[14] = Slot(&FindRecord);
    selectorTable[4] = Slot(&SelectorDefinition);
    definitionTable[3] = Slot(&DefinitionField);
    void **manager = managerTable, **token = tokenTable, **selector = selectorTable, **definition = definitionTable;
    gReadsAreLogged = !isLeftover;
    const auto original = ctx.Original<bool(__thiscall *)(void *, void *)>(rva);
    int accepted = 0;
    for (uint32_t round : fuzz::Seeds(20000)) {
        std::mt19937 rng(seed ^ round * 2654435761u);
        gScript.flags = (rng() & 0xfff80000u) | (rng() % 4 == 0 ? rng() & 0xffff : rng() % 8);
        gScript.category = (rng() & 0xffff0000u) | (rng() % 3 == 0 ? rng() & 0xffff : rng() % 3);
        gScript.guid = rng();
        gScript.selector = rng() % 5 == 0 ? nullptr : &selector;
        gScript.definition = isLeftover && rng() % 5 == 0 ? nullptr : &definition; // the others use it unchecked
        gScript.kind = RandomField(rng), gScript.counted = RandomField(rng), gScript.other = rng();
        void *const asked = rng() % 20 == 0 ? nullptr : &token;

        gManagerReferences = 0;
        RawFilter theirs{nullptr, &manager};
        gAsked.clear();
        const bool expected = original(&theirs, asked);
        const std::vector<Asked> calls = gAsked;
        gAsked.clear();
        bool answer;
        int held;
        {
            Filter ours(reinterpret_cast<ifaces::GscObjectDefTable *>(&manager));
            held = gManagerReferences;
            answer = CallSlot<bool>(&ours, 0, asked);
            if (gManagerReferences != held) ctx.Fail("%x: Accept counts the table", rva);
        }
        ++ctx.cases;
        accepted += expected;
        if (expected != answer || calls != gAsked || held != isLeftover || gManagerReferences != 0 || theirs.definitions != &manager)
            ctx.Fail("%x, flags %x category %x selector %p definition %p kind %x counted %x: original %d (%zu calls), ours %d "
                     "(%zu calls), %d references held, %d left",
                     rva, gScript.flags, gScript.category, gScript.selector, gScript.definition, gScript.kind, gScript.counted,
                     expected, calls.size(), answer, gAsked.size(), held, gManagerReferences);
    }
    fuzz::RequireOccurred(ctx, "a token was accepted", static_cast<uint64_t>(accepted), 100);
}

// ---- the judging table's filter ----------------------------------------------------------------------------------------

struct Dish {
    int16_t quality;
    cITSInventoryToken *token;
};
struct JudgingView { // the private members of cTSFoodJudgingTokenFilter
    void **table;
    const void *definitions;
    std::map<int32_t, Dish> best;
    std::map<cITSInventoryToken *, bool> pending;
};
static_assert(sizeof(JudgingView) == sizeof(cTSFoodJudgingTokenFilter));

std::string PlaceOf(cITSInventoryToken *token)
{
    const auto &list = gKitchen->world.items.list;
    for (size_t i = 0; i < list.size(); ++i) {
        if (list[i].Get() == token) return Count(i);
    }
    return token ? "elsewhere" : "none";
}
void LogJudging(const JudgingView &filter)
{
    std::string line = "definitions " + NameOf(U(filter.definitions)) + ", best";
    for (const auto &[guid, dish] : filter.best) line += " " + X(static_cast<uint32_t>(guid)) + ":" + N(dish.quality) + "/" + PlaceOf(dish.token);
    line += ", pending";
    std::set<std::string> places; // in the tokens' order: the map's is of their addresses
    for (const auto &[token, isPending] : filter.pending) places.insert(PlaceOf(token) + (isPending ? "+" : "-"));
    for (const std::string &place : places) line += " " + place;
    Log(line);
}

// Builds the filter for `person`, asks it for every token twice, and lets it go, on both sides.
void CompareJudging(difftest::Context &ctx, const std::string &what, const std::function<void(KitchenFixture &)> &build,
                    bool nobody, int *accepted)
{
    std::vector<std::string> original;
    for (int side = 0; side < 2; ++side) {
        InventoryWorld world(ctx);
        build(Kitchen(world));
        gLog.clear();
        gLog.reserve(kLogLines);
        alignas(8) uint8_t memory[sizeof(cTSFoodJudgingTokenFilter)];
        std::memset(memory, 0xcd, sizeof memory);
        auto &view = reinterpret_cast<JudgingView &>(memory);
        cITSPerson *const person = nobody ? nullptr : world.sim.person.As<cITSPerson>();
        difftest::AllocationCounter counter;
        if (side == 0) {
            ctx.Original<void *(__thiscall *)(void *, cITSPerson *)>(0x714d62)(memory, person);
        } else {
            ::new (memory) cTSFoodJudgingTokenFilter(person);
        }
        LogJudging(view);
        std::vector<cITSInventoryToken *> tokens{nullptr};
        for (const auto &token : world.items.list) tokens.push_back(token.Get());
        for (int time = 0; time < 2; ++time) {
            for (cITSInventoryToken *token : tokens) {
                const bool answer = CallSlot<bool>(memory, 0, token);
                Log("accepts " + PlaceOf(token) + " " + N(answer));
                if (accepted) *accepted += answer;
            }
        }
        LogJudging(view);
        if (side == 0) {
            ctx.Original<void(__thiscall *)(void *)>(0x715009)(memory);
        } else {
            reinterpret_cast<cTSFoodJudgingTokenFilter *>(memory)->~cTSFoodJudgingTokenFilter();
        }
        { std::vector<cITSInventoryToken *>().swap(tokens); }
        const int64_t blocks = counter.Blocks();
        Expect(ctx, 0, static_cast<uint32_t>(blocks), what + ": blocks left");
        world.TakeEverythingOut();
        world.LogReferences();
        if (side == 0) {
            original = gLog;
        } else {
            SameLogs(ctx, what, original, gLog);
        }
    }
}

// ---- food:: ------------------------------------------------------------------------------------------------------------

using Ids = std::vector<int16_t>;

// Runs `scenario(side, world, kitchen)` on both sides and compares the logs, in which `expected` must be.
template <class Scenario>
void CompareFood(difftest::Context &ctx, const std::string &what, const std::string &expected, Scenario scenario)
{
    std::vector<std::string> original;
    for (int side = 0; side < 2; ++side) {
        InventoryWorld world(ctx);
        KitchenFixture &kitchen = Kitchen(world);
        CarryFood(kitchen);
        gLog.clear();
        scenario(side, world, kitchen);
        std::string line = "tokens";
        for (const auto &token : world.items.list) line += " " + TokenText(token.Get());
        Log(line);
        for (int32_t id : {400, 401}) {
            for (const auto &[word, value] : kitchen.Object(id).ownerWords) Log("word " + N(word) + " is " + N(static_cast<int16_t>(value)));
        }
        world.TakeEverythingOut();
        world.LogReferences();
        if (side == 0) {
            original = gLog;
            bool found = false;
            for (const std::string &entry : original) found = found || entry.find(expected) != std::string::npos;
            Expect(ctx, 1, found, what + ": the original's log has '" + expected + "'");
        } else {
            SameLogs(ctx, what, original, gLog);
        }
    }
}

} // namespace

DIFF_TEST(FridgeTokenFilter_Accept, 0x6fd791) { CheckAccept<cTSFridgeTokenFilter>(ctx, 0x6fd791, 0x49430002, false); }
DIFF_TEST(JuicerTokenFilter_Accept, 0x700698) { CheckAccept<cTSJuicerTokenFilter>(ctx, 0x700698, 0x49430003, false); }
DIFF_TEST(LeftoverTokenFilter_Accept, 0x700c64) { CheckAccept<cTSLeftoverTokenFilter>(ctx, 0x700c64, 0x49430004, true); }

DIFF_TEST(FoodJudgingTokenFilter_Best, 0x714d62) // and 0x715009, 0x7150cf
{
    InventoryStands stands;
    using Build = std::function<void(KitchenFixture &)>;
    CompareJudging(ctx, "nobody", [](KitchenFixture &k) { k.CarryPlate(kDishGuid, 1, 601, kSoupGuid, 5, 9, 0); }, true, nullptr);
    CompareJudging(ctx, "no inventory", [](KitchenFixture &k) { k.world.sim.inventory = nullptr; }, false, nullptr);
    CompareJudging(ctx, "no plates", [](KitchenFixture &k) { CarryFood(k); }, false, nullptr);
    // One plate: what makes it count, at each limit.
    for (uint32_t plate : {kDishGuid, kOtherDishGuid, kSoupGuid}) {
        for (uint16_t flags : {0, 1, 2, 3, 4, 5, 9}) {
            CompareJudging(ctx, "flags " + N(flags), [&](KitchenFixture &k) { k.CarryPlate(plate, flags, 601, kSoupGuid, 5, 9, 0); },
                           false, nullptr);
        }
    }
    for (uint16_t word : {0, 4, 5, 0x7fff, 0x8000, 0xffff}) {
        CompareJudging(ctx, "word 0xd " + N(word), [&](KitchenFixture &k) { k.CarryPlate(kDishGuid, 1, 601, kPieGuid, -7, word, 0); },
                       false, nullptr);
    }
    // A negative object id, a plate whose object can't be made, an empty one, and a food the judges never see.
    CompareJudging(ctx, "odd plates", [](KitchenFixture &k) {
        k.CarryPlate(kDishGuid, 1, 0x8601, kPieGuid, 3, 9, 0);
        k.Carry(kDishGuid, 1, 0);
        k.Carry(kOtherDishGuid, 1, 602);
        k.CarryPlate(kDishGuid, 1, 603, kNotJudgedGuid, 30, 9, 0);
    }, false, nullptr);
    // Some plates with two or three kinds of food, some of it spoiled, often equally good.
    int accepted = 0;
    for (uint32_t seed : fuzz::Seeds(60)) {
        const Build build = [seed](KitchenFixture &k) {
            std::mt19937 rng(seed);
            const uint32_t foods[] = {kSoupGuid, kPieGuid, kSoupGuid, kNotJudgedGuid};
            const uint16_t spoiled[] = {0, 0, 0, 4, 1, 2, 3, 0xfffc};
            const int16_t qualities[] = {-2, -1, 0, 1, 2, 300, 0x7fff};
            const auto plates = rng() % 9;
            for (uint32_t i = 0; i < plates; ++i) {
                if (rng() % 6 == 0) k.Carry(kFruitGuid, 1, static_cast<uint16_t>(800 + i));
                k.CarryPlate(rng() % 2 ? kDishGuid : kOtherDishGuid, rng() % 8 == 0 ? 5 : 1, static_cast<uint16_t>(601 + i),
                             foods[rng() % 4], qualities[rng() % 7], static_cast<uint16_t>(rng() % 8 + 2), spoiled[rng() % 8]);
            }
        };
        CompareJudging(ctx, "plates, seed " + Count(seed), build, false, &accepted);
    }
    fuzz::RequireOccurred(ctx, "a dish was accepted", static_cast<uint64_t>(accepted), 40);
}

DIFF_TEST(FoodStorage_StoreInFridge, 0x54b490)
{
    InventoryStands stands;
    const auto store = [&](const std::string &what, const std::string &expected, uint16_t before, const Ids &objectIds,
                           const Ids &tokens, const std::function<void(KitchenFixture &)> &tweak) {
        CompareFood(ctx, what, expected, [&](int side, InventoryWorld &world, KitchenFixture &kitchen) {
            kitchen.Object(400).ownerWords[3] = before;
            tweak(kitchen);
            const auto run = side == 0 ? ctx.Original<decltype(&food::StoreInFridge)>(0x54b490) : &food::StoreInFridge;
            run(world.sim.person.As<cITSPerson>(), kitchen.Object(400).As<cITSObject>(), objectIds, tokens);
        });
    };
    const auto asItIs = [](KitchenFixture &) {};
    const Ids everything{301, 302, 304, -0x7ffd, 306, 308, 309}, places{0, 1, 3, 5, 6, 8, 9};
    store("nothing", "PurgeMarkedTokens", 100, {}, {}, asItIs);
    store("everything", "lot.AddEntryCount(0x302,309,0x1,1)", 100, everything, places, asItIs);
    store("no tree", "Get Fresh Food Points", 100, everything, places, [](KitchenFixture &k) { k.Object(301).hasPointsTree = false; });
    // The most the fridge holds, a word below zero, and points below zero.
    for (uint16_t before : {29958, 29959, 29960, 29961, 32767, 0, 0xff00, 0x8000}) {
        for (uint16_t points : {0, 40, 0x7fff, 0xffd8, 0x8000}) {
            store("a word of " + N(before) + " and " + N(points) + " points", "SetOwnerWord(3,", before, {301}, {0},
                  [&](KitchenFixture &k) { k.Object(301).points = points; });
        }
    }
}

DIFF_TEST(FoodStorage_Juicer, 0x549c30) // and 0x549dc0
{
    InventoryStands stands;
    const Ids everything{301, 302, 304, -0x7ffd, 306, 308}, places{0, 1, 3, 5, 6, 8};
    for (bool withJuicer : {true, false}) {
        for (const Ids &objectIds : {everything, Ids{}}) {
            CompareFood(ctx, withJuicer ? "put in" : "put in without a juicer", "PurgeMarkedTokens",
                        [&](int side, InventoryWorld &world, KitchenFixture &kitchen) {
                const auto run = side == 0 ? ctx.Original<decltype(&food::PutInJuicer)>(0x549c30) : &food::PutInJuicer;
                run(world.sim.person.As<cITSPerson>(), withJuicer ? kitchen.Object(401).As<cITSObject>() : nullptr, objectIds, places);
            });
            for (bool withPerson : {true, false}) {
                CompareFood(ctx, "take out", withJuicer && withPerson && !objectIds.empty() ? "juicer.treeSim.CallTree(" : "tokens",
                            [&](int side, InventoryWorld &world, KitchenFixture &kitchen) {
                    const auto run = side == 0 ? ctx.Original<decltype(&food::TakeOutOfJuicer)>(0x549dc0) : &food::TakeOutOfJuicer;
                    run(withJuicer ? kitchen.Object(401).As<cITSObject>() : nullptr,
                        withPerson ? world.sim.person.As<cITSPerson>() : nullptr, objectIds);
                });
            }
        }
    }
}

DIFF_TEST(FoodStorage_CurrentLotInventory, 0x54a3c0)
{
    InventoryStands stands;
    const std::function<void(KitchenFixture &)> tweaks[] = {
        [](KitchenFixture &) {},
        [](KitchenFixture &k) { k.playedLot = 0x99; },
        [](KitchenFixture &k) { k.extras.controllerObj = nullptr; },
        [](KitchenFixture &k) { k.world.neighborhoodObj = nullptr; },
    };
    for (const auto &tweak : tweaks) {
        CompareFood(ctx, "the lot's inventory", "is the lot's", [&](int side, InventoryWorld &, KitchenFixture &kitchen) {
            tweak(kitchen);
            const auto run = side == 0 ? ctx.Original<decltype(&food::CurrentLotInventory)>(0x54a3c0) : &food::CurrentLotInventory;
            cITSInventory *const found = run();
            Log("is the lot's " + N(found == &kitchen.lotInventory) + ", none " + N(found == nullptr));
        });
    }
}
