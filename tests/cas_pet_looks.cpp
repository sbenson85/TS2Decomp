// Differential tests for the looks of pets in Create-a-Sim (src/cas/PetLooks.h, lane 261226zb): a dog's look for the other
// size of dog, and a breed at random. The world: tests/ui_sim_editor_fixture.h.
//
// Narrowing: the original tables also have the parts that are the same for both sizes, and 0xb5c300 writes such a modifier
// anew (0xb5c7e9). Ours keeps its text, which is the same when the text is as 0xb5f0b0 writes one, as every modifier of a
// Sim is (0xb5f0b0 is what slot 41 of the body part system writes them with). The weights are compared in that form.
#include "ui_sim_editor_fixture.h"

#include "cas/ModifierText.h"
#include "cas/PetLooks.h"
#include "cas/cTSBinCatalog.h"
#include "cas/cTSBinInfo.h"
#include "cas/cTSSimFragment.h"
#include "cas/cTSSimOutfitDataBreeds.h"

#include <random>

namespace simedit {
namespace {

using namespace nTSCASCore;

using Rng = std::mt19937;
using Convert = void(__cdecl *)(DogSize, const OutfitNameVector &, OutfitNameVector *);

// The names in one of the original's tables: rows of the large dogs' version, the small dogs' and what it is.
std::vector<std::string> TableNames(difftest::Context &ctx, uint32_t rva, uint32_t bytes)
{
    std::vector<std::string> names;
    const auto *const words = ctx.image.At<const char *const>(rva);
    for (uint32_t i = 0; i < bytes / 4; i += 3)
        for (int version = 0; version < 2; ++version) names.emplace_back(words[i + version]);
    return names;
}
cRZString Text(const std::string &text) { return cRZString(text.c_str()); }
cRZString Modifier(const std::string &name, int32_t kind, float weight)
{
    cRZString text;
    const cRZString nameText = Text(name);
    FormatModifierText(&nameText, &kind, &weight, &text);
    return text;
}

void Compare(difftest::Context &ctx, const char *what, uint32_t rva, Convert ours, DogSize from, const OutfitNameVector &names)
{
    std::vector<std::string> logs[2];
    for (const int side : {0, 1}) {
        gLog.clear();
        long blocks;
        {
            difftest::AllocationCounter counter;
            {
                OutfitNameVector out;
                out.push_back(Text("dropped, and longer than sixteen"));
                (side == 0 ? ctx.Original<Convert>(rva) : ours)(from, names, &out);
                Log(NamesText(out));
            }
            blocks = long(counter.Blocks());
        }
        Log("blocks " + N(int32_t(blocks)));
        logs[side] = gLog;
    }
    gLog.clear();
    SameLogs(ctx, std::string(what) + (from == DogSize::kLarge ? " from large" : " from small"), logs[0], logs[1]);
    if (logs[1].back() != "blocks 0") ctx.Fail("%s: ours leaves %s", what, logs[1].back().c_str());
}

// Each name on its own, then lists of them with others between.
void CompareNames(difftest::Context &ctx, const char *what, uint32_t rva, Convert ours, const std::vector<std::string> &names,
                  const std::function<cRZString(const std::string &, Rng &)> &text)
{
    Rng rng(rva);
    for (const DogSize from : {DogSize::kSmall, DogSize::kLarge}) {
        Compare(ctx, what, rva, ours, from, {});
        for (const std::string &name : names) {
            OutfitNameVector one;
            one.push_back(text(name, rng));
            Compare(ctx, what, rva, ours, from, one);
        }
        for (int i = 0; i < 100; ++i) {
            OutfitNameVector list;
            for (uint32_t n = rng() % 9; n != 0; --n)
                list.push_back(text(rng() % 4 ? names[rng() % names.size()] : "another " + N(int32_t(rng() % 5)), rng));
            Compare(ctx, what, rva, ours, from, list);
        }
    }
}

} // namespace

DIFF_TEST(PetLooks_Modifiers, 0xb5c300)
{
    Stands stands;
    const auto names = TableNames(ctx, 0xe8622c, 0x198);
    CompareNames(ctx, "modifiers", 0xb5c300, &ModifiersForOtherDogSize, names, [](const std::string &name, Rng &rng) {
        static constexpr float kWeights[] = {0.0f, 1.0f, 0.5f, -0.25f, 0.123456f, 3.0f};
        return Modifier(name, int32_t(rng() % 6), kWeights[rng() % 6]);
    });
    // Each kind there is, and some there are not.
    for (const DogSize from : {DogSize::kSmall, DogSize::kLarge})
        for (int32_t kind = -1; kind < 8; ++kind) {
            OutfitNameVector list;
            for (const std::string &name : names) list.push_back(Modifier(name, kind, 0.75f));
            Compare(ctx, "kinds", 0xb5c300, &ModifiersForOtherDogSize, from, list);
        }
    // Texts that are no modifiers.
    OutfitNameVector odd;
    for (const std::string &text : {std::string(), names[0], names[0] + ":", names[0] + ":2", names[1] + ":4", std::string("::")})
        odd.push_back(Text(text));
    for (const DogSize from : {DogSize::kSmall, DogSize::kLarge}) Compare(ctx, "odd", 0xb5c300, &ModifiersForOtherDogSize, from, odd);
}

DIFF_TEST(PetLooks_Collars, 0xb5b840)
{
    Stands stands;
    CompareNames(ctx, "collars", 0xb5b840, &CollarsForOtherDogSize, TableNames(ctx, 0xe863c4, 0x174),
                 [](const std::string &name, Rng &) { return Text(name); });
}

DIFF_TEST(PetLooks_FurPieces, 0xb5bda0)
{
    Stands stands;
    CompareNames(ctx, "fur pieces", 0xb5bda0, &FurPiecesForOtherDogSize, TableNames(ctx, 0xe8653c, 0x60),
                 [](const std::string &name, Rng &) { return Text(name); });
}

// ---- a breed at random ----

namespace {

struct BreedScene : Scene {
    Thing bins{"bins"}, bin{"bin"}, fragments_[5] = {Thing("fragment0"), Thing("fragment1"), Thing("fragment2"), Thing("fragment3"), Thing("fragment4")};
    Key keys[5];
    uint32_t fragmentCount = 5;
    bool hasBin = true;

    BreedScene(difftest::Context &context, int whichSide, bool directRoute) : Scene(context, whichSide, directRoute)
    {
        Know(bins);
        Know(bin);
        cells.Set(0x10faf78, bins.get());
        for (uint32_t i = 0; i < 5; ++i) {
            Know(fragments_[i]);
            keys[i] = K(0xac598eac, 7, i, 0);
            fragments_[i].Answer(&cITSSimFragment::GetObjectKey, [this, i] { return U(&keys[i]); });
        }
        // Not Thing::On: what the list and the filter's memory take is given back by the caller, so it is counted.
        const int slot = SlotNumber(&cITSBinCatalog::GetBinFragments);
        bins.obj.table[size_t(slot)] = cc_test::cfx::Tramp(3, slot);
        bins.obj.handlers[size_t(slot)] = [this](void *, const uint32_t *a) {
            auto &found = *reinterpret_cast<BinList *>(uintptr_t(a[1]));
            Log("bins.GetBinFragments(" + Tag(a[0]) + "," + N(int32_t(found.size())) + ")");
            auto *const filter = reinterpret_cast<cITSSimFragmentFilter *>(uintptr_t(a[2]));
            for (uint32_t i = 0; i < fragmentCount; ++i) {
                const bool accepted = filter->Accept(fragments_[i].As<cIGZUnknown>());
                Log("accepts " + N(accepted));
                found.push_back(BinRef(fragments_[i].As<cIGZUnknown>()));
            }
            return 1u;
        };
    }
    std::string Tag(uint32_t word) { return simedit::Tag(reinterpret_cast<const void *>(uintptr_t(word))); }
    void Finish() {}
};

bool __cdecl StandBreedBin(cITSBinInfo **out)
{
    auto &scene = static_cast<BreedScene &>(*gScene);
    Log("GetBreedBin()");
    if (!scene.hasBin) return false;
    scene.bin.HandOut(U(out));
    return true;
}

} // namespace

DIFF_TEST(PetLooks_PickRandomBreed, 0xb5e100)
{
    Stands stands;
    shape::StandIn getBin{0xb5dea0, &GetBreedBin, &StandBreedBin};
    // Each side's generator reads the clock at the first call, and is then used as often as the other's.
    gRZRandomClockSeedOverride = [](int, uint32_t) { return uint32_t(ImageClock()); };
    for (int i = 0; i < 120; ++i) {
        const uint32_t kind = i % 6;
        Both<BreedScene>(
            ctx, "draw " + N(i),
            [&](BreedScene &s) {
                s.hasBin = kind != 1;
                s.fragmentCount = kind == 2 ? 0 : 1 + uint32_t(i) % 5;
                s.storedLoads = kind != 3;
                s.stored.ages = 1u << (i % 5);
                s.stored.genders = 1 + uint32_t(i) % 3;
                s.stored.species = 1u << (i % 4);
                ClearLog();
                Outfit *out = nullptr;
                using Pick = bool(__cdecl *)(uint32_t, uint32_t, uint32_t, Outfit **);
                const Pick pick = s.side == 0 ? s.ctx.Original<Pick>(0xb5e100) : &PickRandomBreed;
                const bool found = s.Counted([&] { return pick(kind == 4 ? 0x1f : 4, kind == 5 ? 2 : 3, 0xe, &out); });
                Log("found " + N(found) + " " + simedit::Tag(out));
                if (out) out->Release();
            },
            true);
    }
}

} // namespace simedit
