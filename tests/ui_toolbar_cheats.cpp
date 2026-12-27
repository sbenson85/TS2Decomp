// The user interface's cheats (src/ui/ToolbarCheats.h), what is not about neighbourhoods, lots or Sims: the switches
// (0x771a53, 0x7712ec, 0x76ed93, 0x770490, 0x76eff4), the picture's effects (0x76eec3, 0x771be8, 0x770779, 0x770dac and the
// clamp 0x76ec20), unlockCareerRewards (0x771b4b, 0x778437), integrationVersion (0x770d2d), dumpNPCCount (0x7705c0),
// textDebugging (0x771865, 0x77310a); the names, descriptions and helps of all; the constructors and destructors of the two with
// members (0x76e8f2, 0x76ea77, 0x76eabf, 0x76eb66, 0x76eb88) and the registration (0x7731f6).
//
// Method and what is compared: tests/ui_toolbar_cheats_fx.h. Stood in for on both sides, each with a test of its own: the
// rewards' questions (0x777f79, 0x778103, 0x7782e6), PersonOfNeighbor (0x54ac40) and the getter of the cheat system
// (0x1d0979); of the registration the testing cheats' (0xb39640).
//
// Narrowings:
// 0x76ecd9, 0x76ecdf, 0x76ece5, 0x76ecf1, 0x76ecf7, 0x76ecfd, 0x76ed03, 0x76ed09, 0x76ed0f, 0x76ed15, 0x76ed1b, 0x76ed21,
// 0x76ed27, 0x76ed2d, 0x76ed33, 0x76ed3b, 0x76ed41, 0x76ed47, 0x76ed4d, 0x76ed53, 0x76ed79, 0x76ed81, 0x76ed87, 0x76ed8d (the
// descriptions and helps; each only loads its text): that there is one and that the help is it, not its words. Ours are other
// sentences (DEVIATION(prose)). 0x76eceb is syntax alone and is compared.
// 0x76e8f2 (the option spec's description and helps): the patterns, the destinations and the tables, not the prose.
// 0x7705c0: no type of NPC outside the array (0x770662 counts it elsewhere in the frame), and a last neighbor (0x7706c4 reads
// it unchecked).
// 0x7731f6 without a cheat system: the original leaks its commands (0x7732f3 goes past the call), ours deletes
// them; no command is given to anyone.
#include "ui_toolbar_cheats_fx.h"

#include "app/cTSWinCheatConsole.h"
#include "sg/cTSSGSystemHelpers.h"
#include "ts/NeighborQueries.h"
#include "ts/cTSCustomContentSupportProducts.h"
#include "ts/CheatOptionSpec.h"
#include "ts/cTSStringSet.h"
#include "ui/RewardProducts.h"

#include <limits>
#include <new>
#include <set>

#define DECLARE(Class, Rva) extern "C" const OwnedVTable ts2_##Class##_vftable;
TOOLBAR_CHEATS(DECLARE)
#undef DECLARE
#pragma comment(linker, "/alternatename:_ts2_cQuitCheat_vftable=??_7cQuitCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cCreateNeighborhoodCheat_vftable=??_7cCreateNeighborhoodCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cDeleteNeighborhoodCheat_vftable=??_7cDeleteNeighborhoodCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cInstallNeighborhoodCheat_vftable=??_7cInstallNeighborhoodCheat@@6B@")
#pragma comment(linker,                                                                                                \
                "/alternatename:_ts2_cChangeNeighborhoodTypeCheat_vftable=??_7cChangeNeighborhoodTypeCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cChangeLotZoningCheat_vftable=??_7cChangeLotZoningCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cDeleteAllCharactersCheat_vftable=??_7cDeleteAllCharactersCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cLoadLotCheat_vftable=??_7cLoadLotCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cSimDNACheat_vftable=??_7cSimDNACheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cSimOutfitCheat_vftable=??_7cSimOutfitCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cAgingCheat_vftable=??_7cAgingCheat@@6B@")
#pragma comment(linker,                                                                                                \
                "/alternatename:_ts2_cDisablePuppyKittenAgingCheat_vftable=??_7cDisablePuppyKittenAgingCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cBloomCheat_vftable=??_7cBloomCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cVignetteCheat_vftable=??_7cVignetteCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cFilmGrainCheat_vftable=??_7cFilmGrainCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cLetterboxCheat_vftable=??_7cLetterboxCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cShowHeadlinesCheat_vftable=??_7cShowHeadlinesCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cUnlockCareerRewardsCheat_vftable=??_7cUnlockCareerRewardsCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cIntegrationVersionCheat_vftable=??_7cIntegrationVersionCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cTextDebuggingCheat_vftable=??_7cTextDebuggingCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cBugJarTimeDecayCheat_vftable=??_7cBugJarTimeDecayCheat@@6B@")
#pragma comment(linker,                                                                                                \
                "/alternatename:_ts2_cInstallAllVacationNeighborhoodCheat_vftable=??_7cInstallAllVacationNeighborhoodCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cDumpNPCCountCheat_vftable=??_7cDumpNPCCountCheat@@6B@")
#pragma comment(linker,                                                                                                \
                "/alternatename:_ts2_cChangeLotClassificationCheat_vftable=??_7cChangeLotClassificationCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cPrintLotClassCheat_vftable=??_7cPrintLotClassCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cClearLotClassValueCheat_vftable=??_7cClearLotClassValueCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cToggleQuarterTile_vftable=??_7cToggleQuarterTile@@6B@")

using namespace cheatfx;

namespace {

const vtpair::Entry kVtPairs[] = {
#define PAIR(Class, Rva) {#Class, Rva, []() -> const void * { return &ts2_##Class##_vftable; }},
    TOOLBAR_CHEATS(PAIR)
#undef PAIR
};
REGISTER_VT_PAIRS(kVtPairs);

FAKE_IFACE(kSimulation, 78, {11, "SetFlagA9", "b"}, {13, "SetFlagAA", "b"}, {71, "GetObjectResource", "auuuW0", Ret::Byte},
           {77, "SetFlagF4", "b"});
FAKE_IFACE(kCamera, 25, {21, "SetBloomParams", "ffff"}, {22, "SetVignetteParams", "fff"}, {23, "SetFilmGrainParam", "f"},
           {24, "SetLetterboxParam", "f"});
FAKE_IFACE(kCatalog, 14, {11, "GetObjectCount", ""}, {13, "GetObjectAt", "u"});
FAKE_IFACE(kNeighborManager, 17, {15, "NextNeighborId", "ub"}, {16, "GetNeighbor", "ub"});
FAKE_IFACE(kNeighbor, 17, {10, "GetPersonData", ""}, {16, "GetAttribute", "u"});
FAKE_IFACE(kPerson, 11, {10, "GetPersonData", "uu"});
FAKE_IFACE(kDefinition, 74, {18, "GetBehavior", ""}, {29, "GetTreeTable", "b"}, {31, "SetTreeTable", "a"},
           {35, "GetTreeTableId", ""}, {73, "GetPortalIndex", ""});
FAKE_IFACE(kBehavior, 12, {10, "GetSemiGlobalGroup", ""}, {11, "GetPrivateGroup", ""});
FAKE_IFACE(kTreeConstants, 19, {18, "GetConstant", "u"});
FAKE_IFACE(kResources, 11, {3, "GetResource", "W4uW0uu", Ret::Byte}, {10, "ForgetResource", "W4", Ret::Byte});
FAKE_IFACE(kStringSet, 34, {33, "SetShowSource", "b"});
FAKE_IFACE(kFolder, 20, {11, "GetAllObjectCount", ""}, {13, "GetObjectAt", "u"}, {19, "GetPortalAt", "u"});
FAKE_IFACE(kCheatSystem, 5, {4, "AddCommand", "W0"});

constexpr uint32_t kTreeConstantsIid = 0x5c1286d6, kStringSetIid = 0xfb4cb0de;
constexpr unsigned kMany = 12;

// A product of the catalog that sells the definition of its number, or says it sells no object.
struct Product final : cIObjectProduct {
    uint32_t index = 0;
    bool sellsObject = true;
    int32_t refs = 100;

    bool QueryInterface(uint32_t iid, void **out) override
    {
        Note("a product is asked for", {index, iid});
        if (iid != kInterfaceId || !sellsObject) return false;
        *out = static_cast<cIObjectProduct *>(this);
        ++refs;
        return true;
    }
    uint32_t AddRef() override { return uint32_t(++refs); }
    uint32_t Release() override { return uint32_t(--refs); }
    void UnidentifiedObjectSlot0() override { std::abort(); }
    cITSObjectSelector *GetSelector() override;

    void SetSideValues(uint32_t, uint32_t, uint32_t) override { std::abort(); }
    void SetKindOneFlag(uint32_t) override { std::abort(); }
    void SetMaterialValue(uint32_t) override { std::abort(); }
    void NoteNamedMaterial() override { std::abort(); }
    void SetObjectSortValue(uint32_t) override { std::abort(); }
    void SetFireplaceValue(uint32_t) override { std::abort(); }
    int32_t SortKey() override { std::abort(); }
    float ScoreScale() override { std::abort(); }
    float ScoreBase() override { std::abort(); }
    bool GetSideValues(uint32_t, uint32_t *, uint32_t *, uint32_t *) override { std::abort(); }
    bool IsSubstitute() override { std::abort(); }
    bool SortsFirst() override { std::abort(); }
    const char *GetMaterialName() override { std::abort(); }
    bool GetResource(uint32_t *) override { std::abort(); }
#define UNUSED(Slot) void UnidentifiedMaterialSlot##Slot() override { std::abort(); }
    UNUSED(1) UNUSED(2) UNUSED(3) UNUSED(4) UNUSED(5) UNUSED(6) UNUSED(8) UNUSED(10) UNUSED(11) UNUSED(12) UNUSED(14)
    UNUSED(17) UNUSED(18) UNUSED(19) UNUSED(23) UNUSED(24) UNUSED(25) UNUSED(27) UNUSED(30) UNUSED(32) UNUSED(33)
#undef UNUSED

    // The face the rewards' questions are asked with.
    cITSProduct *Face() { return reinterpret_cast<cITSProduct *>(static_cast<cIContentProduct *>(this)); }
};

struct Parts {
    Fake simulation, camera, catalog, neighborManager, treeConstants, resources, folder, cheatSystem;
    Product products[kMany];
    Fake neighbors[kMany], persons[kMany], definitions[kMany], behaviors[kMany], strings[kMany];
    int16_t ids[kMany + 1]; // the neighbours', a 0 at the end
    int32_t data[2][256];   // a neighbour's attributes, a person's data
    bool isReward[kMany], isUnlocked[kMany], onLot[kMany], hasStrings[kMany];
    bool hasCheatSystem;
};
Parts gP;

template <size_t N> uint32_t IndexOf(const Fake (&fakes)[N], const void *object)
{
    for (uint32_t i = 0; i < N; ++i)
        if (object == &fakes[i]) return i;
    return 0;
}

const char *const kSwitchWords[] = {"on", "off", "true", "false", "1", "0", "ON", "Off", "other"};

// A command with none, one or two of `words`.
template <size_t N> std::string Line(Rng &rng, const char *name, const char *const (&words)[N])
{
    std::string line = name;
    for (unsigned n = Chance(rng, 80) ? 1 : rng() % 3; n > 0; --n) line += std::string(" ") + Pick(rng, words);
    return line;
}

} // namespace

// ---- the switches ----

DIFF_TEST(ToolbarCheats_QuarterTile, 0x771a53)
{
    Execute<cToggleQuarterTile>(ctx, 0x771a53, 200, {"SetProperty", "thrown"}, [](drawfx::Cells &, Rng &rng) {
        return Line(rng, "setQuarterTilePlacement", kSwitchWords);
    });
}

DIFF_TEST(ToolbarCheats_ShowHeadlines, 0x7712ec)
{
    Execute<cShowHeadlinesCheat>(
        ctx, 0x7712ec, 200, {"SetProperty", "SetNotificationsVisible"}, [](drawfx::Cells &cells, Rng &rng) {
            if (Chance(rng, 20)) W().services[0x4bb0d269] = nullptr;
            if (Chance(rng, 20)) W().uiServices.Returns(3, 0u);
            if (Chance(rng, 20)) W().services[0xebd09b07] = nullptr, cells.Set(kUIServicesCell, 0u);
            return Line(rng, "showHeadlines", kSwitchWords);
        });
}

namespace {

template <class Cheat> void SimulationSwitch(difftest::Context &ctx, uint32_t rva, const char *slot)
{
    Execute<Cheat>(ctx, rva, 200, {slot, "sent"}, [](drawfx::Cells &cells, Rng &rng) {
        gP.simulation.Reset<kSimulation>(20);
        cells.Set(kSimulationCell, Chance(rng, 80) ? &gP.simulation : nullptr);
        if (Chance(rng, 20)) W().services[0x4bb0d269] = nullptr;
        return Line(rng, "cheat", kSwitchWords);
    });
}

} // namespace

DIFF_TEST(ToolbarCheats_Aging, 0x76ed93) { SimulationSwitch<cAgingCheat>(ctx, 0x76ed93, "SetFlagA9"); }
DIFF_TEST(ToolbarCheats_DisablePuppyKittenAging, 0x770490)
{
    SimulationSwitch<cDisablePuppyKittenAgingCheat>(ctx, 0x770490, "SetFlagAA");
}
DIFF_TEST(ToolbarCheats_BugJarTimeDecay, 0x76eff4) { SimulationSwitch<cBugJarTimeDecayCheat>(ctx, 0x76eff4, "SetFlagF4"); }

// ---- the picture's effects ----

namespace {

template <class Cheat> void Effect(difftest::Context &ctx, uint32_t rva, unsigned count, const char *slot)
{
    static const char *const kNumbers[] = {"-3", "-0.01", "0", "0.25", "0.399", "0.4", "0.401", "0.999", "1", "1.001", "20",
                                           "1e30"};
    Execute<Cheat>(ctx, rva, 300, {slot}, [count](drawfx::Cells &, Rng &rng) {
        gP.camera.Reset<kCamera>(21);
        W().globals.Returns(22, Chance(rng, 85) ? &gP.camera : nullptr);
        if (Chance(rng, 10)) W().services[0x7a3e566d] = nullptr;
        std::string line = "cheat";
        for (unsigned n = Chance(rng, 80) ? count : rng() % 6; n > 0; --n) line += std::string(" ") + Pick(rng, kNumbers);
        return line;
    });
}

} // namespace

DIFF_TEST(ToolbarCheats_Bloom, 0x76eec3) { Effect<cBloomCheat>(ctx, 0x76eec3, 4, "SetBloomParams"); }
DIFF_TEST(ToolbarCheats_Vignette, 0x771be8) { Effect<cVignetteCheat>(ctx, 0x771be8, 3, "SetVignetteParams"); }
DIFF_TEST(ToolbarCheats_FilmGrain, 0x770779) { Effect<cFilmGrainCheat>(ctx, 0x770779, 1, "SetFilmGrainParam"); }
DIFF_TEST(ToolbarCheats_Letterbox, 0x770dac) { Effect<cLetterboxCheat>(ctx, 0x770dac, 1, "SetLetterboxParam"); }

DIFF_TEST(ToolbarCheats_Clamp, 0x76ec20)
{
    const auto original = ctx.Original<void(__cdecl *)(float *, float, float)>(0x76ec20);
    const float values[] = {-std::numeric_limits<float>::infinity(), -1.0f, -0.0f, 0.0f, 0.2f, 0.4f, 0.41f, 1.0f, 1.5f,
                            std::numeric_limits<float>::infinity()};
    for (const float value : values) {
        for (const float low : {0.0f, 0.3f}) {
            for (const float high : {0.4f, 1.0f}) {
                float theirs = value, ours = value;
                original(&theirs, low, high);
                toolbarcheats::Clamp(&ours, low, high);
                ++ctx.cases;
                if (std::memcmp(&theirs, &ours, sizeof ours) != 0)
                    ctx.Fail("Clamp(%g, %g, %g): original %g, ours %g", value, low, high, theirs, ours);
            }
        }
    }
}

// ---- unlockCareerRewards ----

namespace {

cITSObjectSelector *Product::GetSelector() { return reinterpret_cast<cITSObjectSelector *>(&gP.definitions[index]); }
uint32_t ProductIndex(const cITSProduct *product)
{
    for (Product &one : gP.products)
        if (one.Face() == product) return one.index;
    return kMany;
}

bool __cdecl StandIsReward(cITSProduct *product)
{
    Note("IsCareerReward", ProductIndex(product));
    return product && gP.isReward[ProductIndex(product)];
}
bool __cdecl StandIsUnlocked(cITSProduct *product)
{
    Note("IsCareerRewardUnlocked", ProductIndex(product));
    return gP.isUnlocked[ProductIndex(product)];
}
bool __cdecl StandMoveToken(cITSObjectSelector *selector, bool giveBack)
{
    Note("MoveCareerRewardToken", {Ptr(selector), uint32_t(giveBack)});
    return IndexOf(gP.definitions, selector) % 2 != 0;
}

struct RewardStands {
    shape::StandIn isReward{0x777f79, static_cast<bool(__cdecl *)(cITSProduct *)>(&IsCareerReward), &StandIsReward};
    shape::StandIn isUnlocked{0x778103, static_cast<bool(__cdecl *)(cITSProduct *)>(&IsCareerRewardUnlocked), &StandIsUnlocked};
    shape::StandIn move{0x7782e6, static_cast<bool(__cdecl *)(cITSObjectSelector *, bool)>(&MoveCareerRewardToken),
                        &StandMoveToken};
};

void BuildProducts(Rng &rng)
{
    for (unsigned i = 0; i < kMany; ++i) {
        gP.definitions[i].Reset<kDefinition>(100 + i);
        gP.products[i].index = i;
        gP.products[i].refs = 100;
        gP.products[i].sellsObject = Chance(rng, 80);
        gP.isReward[i] = Chance(rng, 60);
        gP.isUnlocked[i] = Chance(rng, 40);
    }
}

} // namespace

DIFF_TEST(ToolbarCheats_UnlockCareerRewards, 0x771b4b)
{
    const RewardStands stands;
    Execute<cUnlockCareerRewardsCheat>(ctx, 0x771b4b, 200, {"MoveCareerRewardToken"}, [](drawfx::Cells &cells, Rng &rng) {
        BuildProducts(rng);
        gP.catalog.Reset<kCatalog>(22);
        gP.catalog.value[0] = rng() % (2 * kMany);
        gP.catalog.Returns(11, Chance(rng, 5) ? uint32_t(-1) : rng() % (kMany + 1));
        gP.catalog.On(13, [](Fake &, const uint32_t *a) {
            // Now and then there is none.
            return a[0] == gP.catalog.value[0] ? 0u : drawfx::P(static_cast<cIObjectProduct *>(&gP.products[a[0] % kMany]));
        });
        W().globals.Returns(16, Chance(rng, 90) ? &gP.catalog : nullptr);
        if (Chance(rng, 5)) W().services[0x7a3e566d] = nullptr, cells.Set(kGlobalsCell, 0u);
        return std::string("unlockCareerRewards");
    });
}

DIFF_TEST(ToolbarCheats_MoveCareerRewardToken, 0x778437)
{
    const RewardStands stands;
    const auto original = ctx.Original<bool(__cdecl *)(cITSProduct *, bool)>(0x778437);
    static uint32_t which;
    static bool giveBack;
    const auto run = [](bool(__cdecl *move)(cITSProduct *, bool)) {
        auto *const product = which == kMany ? nullptr : gP.products[which].Face();
        Note("moved", uint32_t(move(product, giveBack)));
        for (const Product &one : gP.products) Note("a product's references", uint32_t(one.refs));
    };
    Compare(
        ctx, "MoveCareerRewardToken", 200, {"MoveCareerRewardToken"},
        [](drawfx::Cells &, Rng &rng) {
            BuildProducts(rng);
            which = rng() % (kMany + 1);
            giveBack = Chance(rng, 50);
        },
        [&] { run(original); }, [&] { run(&toolbarcheats::MoveCareerRewardToken); });
}

// ---- integrationVersion, dumpNPCCount ----

DIFF_TEST(ToolbarCheats_IntegrationVersion, 0x770d2d)
{
    Execute<cIntegrationVersionCheat>(ctx, 0x770d2d, 2, {"log", "a table's text"},
                                      [](drawfx::Cells &, Rng &) { return std::string("integrationVersion"); });
}

namespace {

constexpr uint32_t kFamilyData = 0x3d, kNPCTypeData = 0x9b;

ifaces::cITSPerson *__cdecl StandPersonOfNeighbor(cITSNeighbor *neighbor)
{
    Note("PersonOfNeighbor", Ptr(neighbor));
    const uint32_t i = IndexOf(gP.neighbors, neighbor);
    return neighbor && gP.onLot[i] ? reinterpret_cast<ifaces::cITSPerson *>(&gP.persons[i]) : nullptr;
}

} // namespace

DIFF_TEST(ToolbarCheats_DumpNPCCount, 0x7705c0)
{
    const shape::StandIn person{0x54ac40, &PersonOfNeighbor, &StandPersonOfNeighbor};
    Execute<cDumpNPCCountCheat>(
        ctx, 0x7705c0, 400, {"log", "GetAttribute", "PersonOfNeighbor", "GetObjectResource", "a type's names"},
        [](drawfx::Cells &cells, Rng &rng) {
            static const int16_t kFamilies[] = {0x7fff, 0x7ffe, 0, -1};
            static const int16_t kTypes[] = {-1, 0, 1, 2, 98, 99};
            const unsigned count = 1 + rng() % kMany;
            for (unsigned i = 0; i < kMany; ++i) {
                gP.ids[i] = i < count ? int16_t(i % 3 == 2 ? -int(i) : int(100 + i)) : int16_t(0);
                const uint32_t family = uint16_t(Chance(rng, 80) ? kFamilies[0] : Pick(rng, kFamilies));
                const uint32_t type = uint16_t(Pick(rng, kTypes));
                gP.onLot[i] = Chance(rng, 50);
                gP.neighbors[i].Reset<kNeighbor>(40 + i);
                gP.persons[i].Reset<kPerson>(60 + i);
                for (Fake *const who : {&gP.neighbors[i], &gP.persons[i]}) who->value[0] = family, who->value[1] = type;
                gP.neighbors[i].On(16, [](Fake &self, const uint32_t *a) {
                    return a[0] == kFamilyData ? self.value[0] : a[0] == kNPCTypeData ? self.value[1] : 0xbad;
                });
                gP.persons[i].On(10, [](Fake &self, const uint32_t *a) {
                    return 0xabcd0000u | (a[0] == kFamilyData ? self.value[0] : a[0] == kNPCTypeData ? self.value[1] : 0xbad);
                });
                gP.neighbors[i].Returns(10, &gP.definitions[i]);
                gP.definitions[i].Reset<kDefinition>(100 + i);
                gP.definitions[i].Returns(18, Chance(rng, 90) ? &gP.behaviors[i] : nullptr);
                gP.behaviors[i].Reset<kBehavior>(140 + i);
            }
            gP.ids[kMany] = 0;
            gP.neighborManager.Reset<kNeighborManager>(23);
            gP.neighborManager.On(15, [](Fake &, const uint32_t *a) {
                if (int16_t(a[0]) == 0) return 0x7770000u | uint16_t(gP.ids[0]);
                for (unsigned i = 0; i < kMany; ++i)
                    if (gP.ids[i] == int16_t(a[0])) return 0x7770000u | uint16_t(gP.ids[i + 1]);
                return 0u;
            });
            // All but the last may be gone when asked for.
            gP.neighborManager.value[0] = count - 1;
            gP.neighborManager.value[1] = rng();
            gP.neighborManager.On(16, [](Fake &self, const uint32_t *a) {
                for (unsigned i = 0; i < kMany; ++i)
                    if (gP.ids[i] == int16_t(a[0]))
                        return i != self.value[0] && self.value[1] >> i % 4 * 2 % 8 == 0 ? 0u : drawfx::P(&gP.neighbors[i]);
                return 0u;
            });
            W().globals.Returns(10, Chance(rng, 95) ? &gP.neighborManager : nullptr);
            gP.treeConstants.Reset<kTreeConstants>(24);
            gP.simulation.Reset<kSimulation>(20);
            gP.simulation.value[0] = Chance(rng, 30);
            gP.simulation.On(71, [](Fake &self, const uint32_t *a) {
                if (!self.value[0] || a[3] != kTreeConstantsIid) return 0u;
                Note("a type's names", 0u);
                ++gP.treeConstants.refs;
                GiveOut(a[4], gP.treeConstants);
                return 1u;
            });
            cells.Set(kSimulationCell, &gP.simulation);
            W().unread = {{&kTreeConstants, 18}}; // the names: looked up, not used
            return std::string("dumpNPCCount");
        });
}

// ---- textDebugging ----

DIFF_TEST(ToolbarCheats_TextDebugging, 0x771865)
{
    Execute<cTextDebuggingCheat>(
        ctx, 0x771865, 300, {"SetShowSource", "ForgetResource", "SetTreeTable", "GetTreeTable", "SetTextDebuggingEnabled"},
        [](drawfx::Cells &cells, Rng &rng) {
            for (unsigned i = 0; i < kMany; ++i) {
                gP.strings[i].Reset<kStringSet>(160 + i);
                gP.hasStrings[i] = Chance(rng, 70);
                gP.behaviors[i].Reset<kBehavior>(140 + i);
                gP.behaviors[i].Returns(10, 0x7f000000u + rng() % 5);
                gP.behaviors[i].Returns(11, 0x7e000000u + i);
                gP.definitions[i].Reset<kDefinition>(100 + i);
                gP.definitions[i].Returns(18, &gP.behaviors[i]);
                gP.definitions[i].Returns(35, 0x12340000u | (Chance(rng, 50) ? 0x8001 : 0x81));
                gP.definitions[i].Returns(73, rng() % 9);
            }
            gP.folder.Reset<kFolder>(25);
            gP.folder.Returns(11, rng() % 5);
            gP.folder.On(13, [](Fake &, const uint32_t *a) { return drawfx::P(&gP.definitions[a[0] % kMany]); });
            // A definition's portal: another's, or none.
            gP.folder.On(19, [](Fake &, const uint32_t *a) { return a[0] < 5 ? drawfx::P(&gP.definitions[5 + a[0]]) : 0u; });
            W().globals.Returns(24, &gP.folder);
            gP.resources.Reset<kResources>(26);
            gP.resources.On(3, [](Fake &, const uint32_t *a) {
                const auto *const key = At<const uint32_t>(a[0]);
                const uint32_t i = (key[1] * 2 + key[2]) % kMany;
                if (a[1] != kStringSetIid || !gP.hasStrings[i]) return 0u;
                ++gP.strings[i].refs;
                GiveOut(a[2], gP.strings[i]);
                return 1u;
            });
            cells.Set(kResourcesCell, &gP.resources);
            W().unread = {{&kFolder, 11}}; // a getter
            W().globals.Returns(32, uint32_t(rng() % 2));
            W().globals.On(57, [](Fake &self, const uint32_t *a) {
                self.Returns(32, a[0] & 0xff);
                return 0u;
            });
            std::string lines = Line(rng, "textDebugging", kSwitchWords);
            for (unsigned more = rng() % 3; more > 0; --more) lines += "\n" + Line(rng, "textDebugging", kSwitchWords);
            return lines;
        });
}

// ---- the texts ----

namespace {

using Text = const char *(__thiscall *)(void *);
using Help = const char *(__thiscall *)(void *, uint32_t);

// The names, and the descriptions with the help that gives them. `sameText`: the description is not prose.
template <class Cheat>
void Texts(difftest::Context &ctx, uint32_t nameRva, uint32_t descriptionRva, bool sameText = false)
{
    Cheat cheat;
    nGZCommandParser::cICommand *const command = &cheat;
    ++ctx.cases;
    const char *const name = ctx.Original<Text>(nameRva)(&cheat);
    if (std::strcmp(name, command->GetName()) != 0) ctx.Fail("name: original %s, ours %s", name, command->GetName());
    const char *const original = ctx.Original<Text>(descriptionRva)(&cheat);
    const char *const ours = cheat.GetDescription();
    if (!original || !original[0] || !ours || !ours[0]) return ctx.Fail("%s: a side has no description", name);
    if (sameText && std::strcmp(original, ours) != 0) ctx.Fail("%s: original %s, ours %s", name, original, ours);
    if (!sameText && std::strcmp(original, ours) == 0) ctx.Fail("%s: the description is the game's prose", name);
    for (const uint32_t level : {0u, 1u, 7u})
        if (command->GetHelp(level) != ours) ctx.Fail("%s: the help is not the description", name);
}
// The two whose help is a text of its own, without a description.
template <class Cheat> void OwnHelp(difftest::Context &ctx, uint32_t nameRva, uint32_t helpRva)
{
    Cheat cheat;
    nGZCommandParser::cICommand *const command = &cheat;
    ++ctx.cases;
    const char *const name = ctx.Original<Text>(nameRva)(&cheat);
    if (std::strcmp(name, command->GetName()) != 0) ctx.Fail("name: original %s, ours %s", name, command->GetName());
    for (const uint32_t level : {0u, 1u, 7u}) {
        const char *const original = ctx.Original<Help>(helpRva)(&cheat, level), *const ours = command->GetHelp(level);
        if (!original || !original[0] || !ours || !ours[0]) ctx.Fail("%s: a side has no help", name);
    }
    if (cheat.GetDescription()) ctx.Fail("%s: a description", name);
}

} // namespace

DIFF_TEST(ToolbarCheats_Texts, 0x772018)
{
    Texts<cQuitCheat>(ctx, 0x772018, 0x76ed47);
    Texts<cCreateNeighborhoodCheat>(ctx, 0x771fd0, 0x76ed03);
    Texts<cDeleteNeighborhoodCheat>(ctx, 0x771fdc, 0x76ed0f);
    Texts<cInstallNeighborhoodCheat>(ctx, 0x771ffa, 0x76ed2d);
    Texts<cChangeNeighborhoodTypeCheat>(ctx, 0x771fc4, 0x76ecf7);
    Texts<cChangeLotZoningCheat>(ctx, 0x771fbe, 0x76ecf1);
    Texts<cDeleteAllCharactersCheat>(ctx, 0x771fd6, 0x76ed09);
    Texts<cLoadLotCheat>(ctx, 0x77200c, 0x76ed41);
    Texts<cSimDNACheat>(ctx, 0x772024, 0x76ed53);
    Texts<cAgingCheat>(ctx, 0x771fa6, 0x76ecd9);
    Texts<cDisablePuppyKittenAgingCheat>(ctx, 0x771fe2, 0x76ed15);
    Texts<cBloomCheat>(ctx, 0x771fac, 0x76ecdf);
    Texts<cVignetteCheat>(ctx, 0x772042, 0x76ed8d);
    Texts<cFilmGrainCheat>(ctx, 0x771fee, 0x76ed21);
    Texts<cLetterboxCheat>(ctx, 0x772006, 0x76ed3b);
    Texts<cShowHeadlinesCheat>(ctx, 0x77201e, 0x76ed4d);
    Texts<cUnlockCareerRewardsCheat>(ctx, 0x77203c, 0x76ed87);
    Texts<cBugJarTimeDecayCheat>(ctx, 0x771fb2, 0x76ece5);
    Texts<cInstallAllVacationNeighborhoodCheat>(ctx, 0x771ff4, 0x76ed27);
    Texts<cDumpNPCCountCheat>(ctx, 0x771fe8, 0x76ed1b);
    Texts<cChangeLotClassificationCheat>(ctx, 0x771fb8, 0x76eceb, true);
    Texts<cPrintLotClassCheat>(ctx, 0x772012, 0x76eceb, true);
    Texts<cClearLotClassValueCheat>(ctx, 0x771fca, 0x76ecfd);
    Texts<cToggleQuarterTile>(ctx, 0x772036, 0x76ed81);
    OwnHelp<cIntegrationVersionCheat>(ctx, 0x772000, 0x76ed33);
    OwnHelp<cTextDebuggingCheat>(ctx, 0x772030, 0x76ed79);
}

// ---- the two with members: made and destroyed ----

namespace {

uint8_t *gMade; // the command being constructed

// Notes the patterns, where their values go, the bits and the tables; of the prose, that it is there.
int __cdecl StandDefine(CheatOptionSpec *spec, const char *description, ...)
{
    constexpr uint32_t kSpecOffset = 0xc;
    Note("Define", {drawfx::P(spec) - drawfx::P(gMade), uint32_t(description && description[0])});
    va_list args;
    va_start(args, description);
    while (const char *const pattern = va_arg(args, const char *)) {
        NoteText("pattern", pattern);
        if (pattern[0] == ':') {
            for (const auto *entry = va_arg(args, const NameValueEntry *); entry->name; ++entry) {
                NoteText("name", entry->name);
                Note("value", entry->value);
            }
            continue;
        }
        if (std::strchr(pattern, '^')) Note("bit", va_arg(args, uint32_t));
        for (const char *at = std::strchr(pattern, '<'); at; at = std::strchr(at + 1, '<'))
            Note("destination", va_arg(args, uint32_t) - drawfx::P(gMade));
        const char *const help = va_arg(args, const char *);
        Note("help", uint32_t(help && help[0]));
    }
    va_end(args);
    return int(spec == reinterpret_cast<CheatOptionSpec *>(gMade + kSpecOffset)) - 1;
}

const std::string &TextAt(uint32_t offset) { return *reinterpret_cast<const std::string *>(gMade + offset); }

template <class Cheat> struct Members;
template <> struct Members<cSimOutfitCheat> {
    static constexpr uint32_t kConstructor = 0x76e8f2, kDestructor = 0x76eb66, kSet = 0x100;
    static void NoteFields()
    {
        for (const uint32_t offset : {0x98u, 0xb0u, 0xc8u}) NoteText("a text", TextAt(offset).c_str());
        for (const uint32_t offset : {0xe0u, 0xe4u, 0xe8u, 0xecu, 0xf4u, 0xf8u, 0xfcu}) Note("a word", vtpair::WordAt(gMade, offset));
        Note("whether the overlay goes on", uint32_t(gMade[0xf0]));
    }
    // The three references, the texts' blocks and the ids go with the command.
    static void Fill()
    {
        for (unsigned i = 0; i < 3; ++i) {
            gP.strings[i].Reset<kStringSet>(160 + i);
            ++gP.strings[i].refs;
            const Fake *const held = &gP.strings[i];
            std::memcpy(gMade + 0xf4 + 4 * i, &held, sizeof held);
            const_cast<std::string &>(TextAt(0x98 + 0x18 * i)).assign(20 + 17 * i, 'x');
        }
        reinterpret_cast<std::set<uint32_t> *>(gMade + kSet)->insert({7, 5, 9, 6});
    }
};
template <> struct Members<cTextDebuggingCheat> {
    static constexpr uint32_t kConstructor = 0x76ea77, kDestructor = 0x76eb88, kSet = 0xc;
    static void NoteFields() {}
    using Held = cRZAutoRefCount<cITSStringSet>;
    struct Less {
        bool operator()(const Held &a, const Held &b) const { return a.Get() < b.Get(); }
    };
    static void Fill()
    {
        auto &sets = *reinterpret_cast<std::set<Held, Less> *>(gMade + kSet);
        for (unsigned i = 0; i < 5; ++i) {
            gP.strings[i].Reset<kStringSet>(160 + i);
            sets.insert(Held(reinterpret_cast<cITSStringSet *>(&gP.strings[i])));
        }
    }
};

// Made with the constructor, looked at, filled and destroyed through slot 9 with each kind of flags.
template <class Cheat> void Lifetime(difftest::Context &ctx, std::initializer_list<const char *> wanted)
{
    using Parts = Members<Cheat>;
    const shape::StandIn define{0xaf90e0, &CheatOptionSpec::Define, &StandDefine};
    static uint32_t flags;
    static shape::DeleteRecorder *deletes;
    const auto run = [](auto construct, auto destroy) {
        gMade = static_cast<uint8_t *>(::operator new(sizeof(Cheat)));
        std::memset(gMade, 0xcd, sizeof(Cheat));
        construct();
        Note("the class, the parser, the count", {vtpair::WordAt(gMade), vtpair::WordAt(gMade, 4), vtpair::WordAt(gMade, 8)});
        Note("the ids", vtpair::WordAt(gMade, Parts::kSet + 4));
        Parts::NoteFields();
        Parts::Fill();
        deletes->Begin();
        const void *const returned = destroy();
        deletes->End();
        Note("the command returned", uint32_t(returned == gMade));
        Note("deletes", uint32_t(deletes->Count()));
        for (int i = 0; i < deletes->Count(); ++i)
            Note("a block", {deletes->At(i).size, uint32_t(deletes->At(i).block == gMade)});
        const bool freed = deletes->Deleted(gMade);
        deletes->Release();
        if (!freed) ::operator delete(gMade);
    };
    using Destroy = void *(__thiscall *)(void *, uint32_t);
    Compare(
        ctx, "a command's life", 6, wanted,
        [](drawfx::Cells &, Rng &rng) {
            static const uint32_t kFlags[] = {0, 1, 0xffffff00, 0xffffff01};
            flags = Pick(rng, kFlags);
        },
        [&] {
            shape::DeleteRecorder recorder;
            deletes = &recorder;
            run([&] { ctx.Original<void *(__thiscall *)(void *)>(Parts::kConstructor)(gMade); },
                [&] { return ctx.Original<Destroy>(Parts::kDestructor)(gMade, flags); });
        },
        [&] {
            shape::DeleteRecorder recorder;
            deletes = &recorder;
            run([&] { ::new (gMade) Cheat; },
                [&] { return reinterpret_cast<Destroy>(shape::VTableAt(gMade, 0)[9])(gMade, flags); });
        });
}

} // namespace

DIFF_TEST(ToolbarCheats_SimOutfitLife, 0x76e8f2)
{
    Lifetime<cSimOutfitCheat>(ctx, {"pattern", "destination", "bit", "a block", "Release"});
}
DIFF_TEST(ToolbarCheats_TextDebuggingLife, 0x76ea77) { Lifetime<cTextDebuggingCheat>(ctx, {"a block", "Release"}); }

// ---- the registration ----

namespace {

// Notes the class (a vtable pair), the parser and the count. Nobody keeps the command here.
void NoteCommand(const char *label, void *cheat)
{
    uint32_t words[3];
    std::memcpy(words, cheat, sizeof words);
    Note(label, {words[0], words[1], words[2]});
    auto *const command = static_cast<nGZCommandParser::cICommand *>(cheat);
    command->AddRef();
    command->Release();
}
void __cdecl StandTestingCheat(void *cheat) { NoteCommand("a testing cheat", cheat); }

// 0x1d0979: a reference the caller lets go.
ScopedRef *__cdecl OurCheatSystem(ScopedRef *out)
{
    Note("AcquireCheatSystem", 0u);
    out->mObject = nullptr;
    if (gP.hasCheatSystem) {
        ++gP.cheatSystem.refs;
        out->mObject = &gP.cheatSystem;
    }
    return out;
}
ScopedRef *__fastcall GameCheatSystem(ScopedRef *out, void *) { return OurCheatSystem(out); }

} // namespace

DIFF_TEST(ToolbarCheats_Register, 0x7731f6)
{
    const shape::StandIn testing{0xb39640, &nTSSG::RegisterCheatIfTestingEnabled, &StandTestingCheat};
    const shape::CodePatch gameSystem{0x1d0979u, shape::CodeOf(&GameCheatSystem)};
    const shape::CodePatch ourSystem{shape::CodeOf(&appdebugger::AcquireCheatSystem), shape::CodeOf(&OurCheatSystem)};
    Compare(
        ctx, "Register", 4, {"AddCommand", "a cheat", "a testing cheat"},
        [](drawfx::Cells &, Rng &) {
            static uint32_t cases = 0;
            gP.hasCheatSystem = cases++ / 2 % 2 == 0; // both sides of a seed alike
            gP.cheatSystem.Reset<kCheatSystem>(27);
            gP.cheatSystem.On(4, [](Fake &, const uint32_t *a) {
                NoteCommand("a cheat", At<void>(a[0]));
                return 0u;
            });
        },
        [&] { ctx.Original<void(__cdecl *)()>(0x7731f6)(); }, [] { toolbarcheats::RegisterCheats(); });
}
