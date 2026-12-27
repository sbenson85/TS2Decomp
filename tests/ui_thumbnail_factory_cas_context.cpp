// Differential tests for cTSUIThumbnailFactoryCASContext (src/ui/cTSUIThumbnailFactoryCASContext.h), the description of a
// Create-a-Sim picture (0xb4 bytes, vtable 0xdf53f0).
//
// An object of each side runs the same calls through its side's table; the answers of every getter and the words of the
// object are compared after each. Create runs through its hook row too. Nothing is stood in for: AgeFlagsToCode,
// GenderFlagsToCode and SpeciesFlagsToCode run on both sides.
//
// Where a test asks less than the same answers:
//   - 0x7389eb (the constructor) sets one byte at +0xa4 (0x738a7e); the three behind it, as the memory had them, are not
//     compared.
//   - 0x7399c7 (QueryInterface) stores through a null `out` (0x7399df); not run.
//   - 0x739a90, 0x739a17, 0x739ab3, 0x739b53, 0x739b72 and 0x5c2b3e (the setters of keys) copy through a null key (0x739a99,
//     0x739a20, 0x739abc, 0x739b5c, 0x739b7b, 0x5c2b47); not run.
//   - 0x739ac5 (SetOutfit): how often the outfit's getters are asked is not compared (first at 0x739ae1).
#include "ui_ts_uicas_component_fx.h"
#include "vt_pairs.h"

#include "ui/cTSUIThumbnailFactoryCASContext.h"

#include <cstring>
#include <iterator>
#include <random>

using namespace uipanelfx;
using Description = cTSUIThumbnailFactoryCASContext;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSUIThumbnailFactoryCASContext", Description::kVTable, &Description::OwnVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr size_t kSlotCount = 42;
constexpr uint32_t kFactory = 0x739656;

// The object's words but for its table and its string (compared as text).
std::string Words(const void *object)
{
    uint32_t words[sizeof(Description) / 4];
    std::memcpy(words, object, sizeof words);
    words[0xa4 / 4] &= 0xff; // a bool and three bytes nobody sets
    std::string text;
    for (size_t i = 1; i < std::size(words); ++i)
        if (i < 0x7c / 4 || i >= 0x9c / 4) text += " " + X(words[i]);
    return text;
}

void LogAll(void *object)
{
    difftest::NotCounted quiet;
    Log("words" + Words(object));
    std::string text = "answers";
    for (unsigned slot : {3, 5, 7, 9, 11, 17, 19}) text += " " + X(CallSlot<uint32_t>(object, slot));
    for (unsigned slot : {13, 15, 23, 25, 27, 35}) text += " " + KeyText(*CallSlot<const Key *>(object, slot));
    for (unsigned slot : {29, 31}) text += " " + X(CallSlot<uint16_t>(object, slot));
    const uint64_t id = CallSlot<uint64_t>(object, 33);
    text += " id " + X(static_cast<uint32_t>(id >> 32)) + X(static_cast<uint32_t>(id));
    for (uint32_t mask : {0u, 1u, 2u, 3u, 0x80000000u}) text += " " + N(CallSlot<uint32_t>(object, 37, mask));
    Log(text + " keeps " + N(CallSlot<bool>(object, 40)) + " '" + CallSlot<const char *>(object, 21) + "'");
}

// Runs `scenario(object, side)` on an object of each side, made on patterned memory by the factory's allocation.
template <class Scenario> void Compare(difftest::Context &ctx, const std::string &what, Scenario scenario)
{
    const PanelStands stands;
    std::vector<std::string> original;
    for (Route route : {Route::kOriginal, Route::kOurs}) {
        gLog.clear();
        int64_t blocks;
        {
            difftest::AllocationCounter counter;
            using Make = void *(__cdecl *)();
            void *const object = route == Route::kOriginal
                                     ? ctx.Original<Make>(kFactory)()
                                     : reinterpret_cast<Make>(hookedtable::HookAt(kFactory)->replacement)();
            uint32_t table;
            std::memcpy(&table, object, sizeof table);
            if (table != U(route == Route::kOriginal ? GameAddress<void>(Description::kVTable) : Description::OwnVTable()))
                ctx.Fail("%s (%s): another table", what.c_str(), RouteName(route));
            CallSlot<uint32_t>(object, 1);
            scenario(object, route);
            blocks = counter.Blocks();
        }
        ++ctx.cases;
        if (blocks != 0) ctx.Fail("%s (%s): %d blocks left", what.c_str(), RouteName(route), static_cast<int>(blocks));
        if (route == Route::kOriginal) original = gLog;
        else SameLogs(ctx, what, original, gLog);
    }
}

// Stands in for a setter of the table: logs its value.
template <unsigned Slot> void __fastcall LoggedSetter(void *, void *, uint32_t value)
{
    Log("slot " + N(Slot) + ": " + (Slot == 14 || Slot == 16 ? KeyText(value) : X(value)));
}

} // namespace

// Release is 0x7399eb.
DIFF_TEST(ThumbnailFactoryCasContext_CreateAndCount, 0x739656)
{
    Compare(ctx, "create and count", [](void *object, Route) {
        LogAll(object);
        for (uint32_t riid : {1u, Description::kIid, Description::kClassId, 0u, 0x1234u}) {
            void *out = &out;
            const bool found = CallSlot<bool>(object, 0, riid, &out);
            Log(X(riid) + ": " + N(found) + (out == object ? " itself" : out == &out ? " untouched" : " other"));
        }
        for (int step = 0; step < 2; ++step) Log("count " + N(CallSlot<uint32_t>(object, 1)));
        for (uint32_t count = 1; count != 0; Log("count " + N(count))) count = CallSlot<uint32_t>(object, 2);
    });
}

// The constructor fills all of the object: it is run on memory that holds something else.
DIFF_TEST(ThumbnailFactoryCasContext_Life, 0x7389eb)
{
    const PanelStands stands;
    std::string words[2];
    for (int side = 0; side < 2; ++side) {
        alignas(8) uint8_t memory[sizeof(Description)];
        std::memset(memory, 0xcd, sizeof memory);
        void *const made = side == 0 ? ctx.Original<void *(__thiscall *)(void *)>(0x7389eb)(memory) : ::new (memory) Description;
        ++ctx.cases;
        if (made != memory) ctx.Fail("side %d: another address", side);
        words[side] = Words(memory);

        // The destructor lets go of the outfit and the fragment, and frees the name.
        Obj outfit("outfit"), fragment("fragment");
        gLog.clear();
        {
            difftest::AllocationCounter counter;
            CallSlot<void>(memory, 22, "a name longer than the sixteen bytes a string holds");
            CallSlot<void>(memory, 20, &fragment);
            reinterpret_cast<Description *>(memory)->SetFragment(nullptr);
            CallSlot<void>(memory, 20, &fragment);
            uint32_t word = U(&outfit);
            std::memcpy(memory + 0x60, &word, sizeof word);
            outfit.refs = 1;
            if (side == 0) ctx.Original<void(__thiscall *)(void *)>(0x738b74)(memory);
            else reinterpret_cast<Description *>(memory)->Description::~Description();
            if (counter.Blocks() != 0) ctx.Fail("side %d: %d blocks left", side, static_cast<int>(counter.Blocks()));
        }
        if (outfit.refs != 0 || fragment.refs != 0) ctx.Fail("side %d: references %d %d", side, outfit.refs, fragment.refs);
    }
    if (words[0] != words[1]) ctx.Fail("original%s\nours    %s", words[0].c_str(), words[1].c_str());
}
DIFF_TEST(ThumbnailFactoryCasContext_DeletingDestructor, 0x738c01)
{
    const PanelStands stands;
    for (uint32_t flags : {0u, 1u, 2u, 3u})
        for (int side = 0; side < 2; ++side) {
            alignas(8) uint8_t memory[sizeof(Description)];
            if (side == 0) ctx.Original<void *(__thiscall *)(void *)>(0x7389eb)(memory);
            else ::new (memory) Description;
            bool freed = false;
            const bool same = hookedtable::DeleteHeapCopy(memory, sizeof memory, 41, flags, freed);
            ++ctx.cases;
            if (!same || freed != ((flags & 1) != 0)) ctx.Fail("side %d, flags %u: same %d, freed %d", side, flags, same, freed);
        }
}

// Every setter, in random order with random values; all getters after each: 0x5c2b3e, 0x739a90, 0x739a17, 0x739b53, 0x739b72
// and 0x739ab3 for keys, 0x739a85 for the fragment, 0x739a05 for the name (0x739697), 0x739aa2 for the id (0x739925),
// 0x739a3d for the default parts (0x73991a and 0x7398ff), 0x739b65 for the body (0x739933), and 0x73992e's parts.
DIFF_TEST(ThumbnailFactoryCasContext_Fields, 0x739a3d)
{
    static const char *const kNames[] = {"", "short", "a name longer than the sixteen bytes a string holds", nullptr};
    uint64_t outfitsSet = 0, choicesMade = 0, namesKept = 0;
    for (uint32_t seed : fuzz::Seeds(60)) {
        Outfit outfits[2];
        Obj fragments[2] = {Obj("fragment0"), Obj("fragment1")};
        Compare(ctx, "fields " + N(static_cast<int32_t>(seed)), [&](void *object, Route) {
            std::mt19937 rng(seed * 31337u + 5);
            for (int step = 0; step < 40; ++step) {
                const auto word = [&rng] { return rng() % 3 ? static_cast<uint32_t>(rng()) : static_cast<uint32_t>(rng() % 5); };
                const Key key = MakeKey(word(), word(), word(), word());
                switch (rng() % 7) {
                case 0: {
                    constexpr unsigned kWordSlots[] = {4, 6, 8, 10, 12, 30, 32};
                    CallSlot<void>(object, kWordSlots[rng() % std::size(kWordSlots)], word());
                    break;
                }
                case 1: {
                    constexpr unsigned kKeySlots[] = {14, 16, 24, 26, 28, 36};
                    CallSlot<void>(object, kKeySlots[rng() % std::size(kKeySlots)], &key);
                    break;
                }
                case 2: {
                    const char *const name = kNames[rng() % std::size(kNames)];
                    namesKept += !name && *CallSlot<const char *>(object, 21) != '\0';
                    CallSlot<void>(object, 22, name);
                    break;
                }
                case 3: CallSlot<void>(object, 34, static_cast<uint64_t>(word()) << 32 | word()); break;
                case 4: {
                    const uint32_t mask = word(), choice = rng() % 4;
                    CallSlot<void>(object, 38, mask, choice);
                    choicesMade += CallSlot<uint32_t>(object, 37, mask) != 0;
                    break;
                }
                case 5: CallSlot<void>(object, 39, Junk(rng() % 2 != 0)); break;
                case 6: {
                    const uint32_t which = rng() % 3;
                    CallSlot<void>(object, 20, which == 2 ? nullptr : &fragments[which]);
                    Outfit *const outfit = rng() % 3 ? &outfits[which % 2] : nullptr;
                    if (outfit) {
                        outfit->ages = rng() % 8 ? 1u << rng() % 8 : word();
                        outfit->genders = word();
                        outfit->species = rng() % 8 ? 1u << rng() % 4 : word();
                        outfit->category = word();
                        outfit->skinTone = key;
                        outfit->hairTone = MakeKey(word(), word(), word(), word());
                    }
                    CallSlot<void>(object, 18, outfit);
                    outfitsSet += outfit != nullptr;
                    break;
                }
                }
                LogAll(object);
            }
            Log("references " + N(outfits[0].refs) + N(outfits[1].refs) + N(fragments[0].refs) + N(fragments[1].refs));
            CallSlot<uint32_t>(object, 2);
            Log("then " + N(outfits[0].refs) + N(outfits[1].refs) + N(fragments[0].refs) + N(fragments[1].refs));
        });
    }
    fuzz::RequireOccurred(ctx, "an outfit was set", outfitsSet, 100);
    fuzz::RequireOccurred(ctx, "a choice was made", choicesMade, 100);
    fuzz::RequireOccurred(ctx, "null kept a name", namesKept, 20);
}

// SetOutfit goes through the setters of the table.
DIFF_TEST(ThumbnailFactoryCasContext_SetOutfit, 0x739ac5)
{
    static void *gTable[kSlotCount];
    for (bool null : {false, true}) {
        Outfit outfit;
        Compare(ctx, "setters", [&](void *object, Route) {
            void **const table = *static_cast<void ***>(object);
            std::copy(table, table + kSlotCount, gTable);
            gTable[8] = reinterpret_cast<void *>(&LoggedSetter<8>);
            gTable[10] = reinterpret_cast<void *>(&LoggedSetter<10>);
            gTable[12] = reinterpret_cast<void *>(&LoggedSetter<12>);
            gTable[14] = reinterpret_cast<void *>(&LoggedSetter<14>);
            gTable[16] = reinterpret_cast<void *>(&LoggedSetter<16>);
            gTable[30] = reinterpret_cast<void *>(&LoggedSetter<30>);
            *static_cast<void ***>(object) = gTable;
            CallSlot<void>(object, 18, null ? nullptr : &outfit);
            *static_cast<void ***>(object) = table;
            Log(N(outfit.refs) + " references");
            CallSlot<uint32_t>(object, 2);
        });
    }
}
