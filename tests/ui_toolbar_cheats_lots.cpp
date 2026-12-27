// The user interface's cheats for the class and the type of the lot being played (src/ui/ToolbarCheatsLots.size.cpp):
// 0x76f127, 0x771012, 0x76f99e, 0x76f3a3.
//
// Method and what is compared: tests/ui_toolbar_cheats_fx.h. The lot's information keeps the flags and the type the calls set.
// Stood in for on both sides, each with a test of its own: LookupObjectBconValue (0x54a290, the tuning; what it leaves in the
// place it is given when there is no value is the caller's), FindGlobalSimulationObject (0x54aaf0) and HasOptionBits
// (0xb39490, the installed packs).
//
// Narrowings:
// 0x76f127, 0x771012, 0x76f99e, 0x76f3a3: the errors' texts, chosen at 0x76f384, 0x76f178, 0x76f18f, 0x76f36d, 0x76f6d9,
// 0x76f3f8, 0x76f412, 0x76f6c2, 0x76fbca, 0x76f9d6, 0x76f9ef, 0x771180, 0x771046 and 0x77105c: that there is one and always
// the same for one of the game's, not its words. Ours are other sentences (DEVIATION(prose)).
#include "ui_toolbar_cheats_fx.h"

#include "app/AppInit.h"
#include "ts/cTSLotInfo.h"
#include "ui/UIQueries.h"

using namespace cheatfx;

namespace {

FAKE_IFACE(kLot, 5, {4, "GetBaseLotInfo", ""});
FAKE_IFACE(kBaseLot, 42, {7, "SetLotType", "u"}, {8, "GetLotType", ""}, {22, "MarkChanged", "u"}, {23, "ClearFlags", "u"},
           {24, "HasFlags", "u", Ret::Byte}, {25, "GetFlags", ""}, {39, "GetLotClass", ""}, {40, "SetLotClass", "ub"},
           {41, "ResetLotClass", ""});
FAKE_IFACE(kSimulator, 17, {16, "SetGlobal", "ub"});
FAKE_IFACE(kFolder, 15, {14, "FindObject", "u"});
FAKE_IFACE(kDefinition, 19, {18, "GetBehavior", ""});
FAKE_IFACE(kBehavior, 3);
FAKE_IFACE(kObjects, 43, {42, "FindObjectWithGuid", "u"});

// An object of the lot, which has more slots than drawfx's fakes. The unused ones end the test.
struct GameObject {
    static constexpr unsigned kSlots = 242;
    void *const *table;
    uint32_t id;
    int32_t arguments[2]; // what the tree leaves: words of 16 bits, with anything above
};

constexpr unsigned kIndexes = 0x1e;
struct Parts {
    Fake lot, baseLot, simulator, folder, definition, behavior, objects;
    uint32_t type, flags, worth;
    int16_t tuning[kIndexes];
    bool hasTuning[kIndexes];
    bool hasPack;
    GameObject simulation, sign;
};
Parts gP;

void __fastcall NoSlot(void *) { std::abort(); }
uint8_t __fastcall RunTree(GameObject *self, void *, void *owner, uint32_t subject, const char *tree, const uint16_t *arguments,
                           uint32_t result, uint32_t flag, uint32_t keepTemps)
{
    NoteText("RunTreeByName", tree);
    Note("its arguments", {self->id, Ptr(owner), subject, result, flag, keepTemps & 0xff});
    for (unsigned i = 0; i < 8; ++i) Note("an argument", arguments[i]);
    return 1;
}
int32_t __fastcall GetArgument(GameObject *self, void *, uint32_t index)
{
    Note("GetArgument", {self->id, index});
    return self->arguments[index % 2];
}
void __fastcall RunOwnTree(GameObject *self, void *, const char *tree, uint32_t flag)
{
    NoteText("ReportAnimError", tree);
    Note("its object", {self->id, flag & 0xff});
}
void *const *ObjectTable()
{
    static void *table[GameObject::kSlots];
    for (void *&slot : table) slot = reinterpret_cast<void *>(&NoSlot);
    table[19] = reinterpret_cast<void *>(&GetArgument);
    table[239] = reinterpret_cast<void *>(&RunOwnTree);
    table[241] = reinterpret_cast<void *>(&RunTree);
    return table;
}

bool __cdecl StandTuning(uint32_t object, uint32_t table, int32_t index, int16_t *out)
{
    Note("LookupObjectBconValue", {object, table, uint32_t(index), uint32_t(uint16_t(*out))});
    if (uint32_t(index) >= kIndexes || !gP.hasTuning[index]) return false;
    *out = gP.tuning[index];
    return true;
}
cITSObject *__cdecl StandSimulation()
{
    Note("FindGlobalSimulationObject", 0u);
    return reinterpret_cast<cITSObject *>(&gP.simulation);
}
uint32_t __cdecl StandOptionBits(uint32_t bits)
{
    Note("HasOptionBits", bits);
    return 0x5a5a5a00u | uint32_t(gP.hasPack);
}

struct LotStands {
    shape::StandIn tuning{0x54a290, &LookupObjectBconValue, &StandTuning};
    shape::StandIn simulation{0x54aaf0, &FindGlobalSimulationObject, &StandSimulation};
    shape::StandIn options{0xb39490, &appinit::HasOptionBits, &StandOptionBits};
};

void BuildLot(Rng &rng)
{
    static const uint32_t kModes[] = {kNeighborhoodMode, kChooserMode, 0};
    W().gameState.Returns(5, Chance(rng, 90) ? kLotMode : Pick(rng, kModes));
    W().gameState.Returns(19, uint32_t(Chance(rng, 5)));
    W().gameState.Returns(10, Chance(rng, 95) ? &gP.lot : nullptr);
    gP.lot.Reset<kLot>(20);
    gP.lot.Returns(4, &gP.baseLot);
    W().unread = {{&kLot, 4}, {&kBaseLot, 8}, {&kBaseLot, 25}}; // getters

    static const uint32_t kTypes[] = {0, 1, 8, 9};
    gP.type = Chance(rng, 80) ? Pick(rng, kTypes) : rng() % 11;
    gP.flags = rng() % 8 << 12;
    gP.worth = rng() % 100000;
    gP.baseLot.Reset<kBaseLot>(21);
    gP.baseLot.On(8, [](Fake &, const uint32_t *) { return gP.type; });
    gP.baseLot.On(7, [](Fake &, const uint32_t *a) { return gP.type = a[0]; });
    gP.baseLot.On(22, [](Fake &, const uint32_t *a) { return gP.flags |= a[0]; });
    gP.baseLot.On(23, [](Fake &, const uint32_t *a) { return gP.flags &= ~a[0]; });
    gP.baseLot.On(24, [](Fake &, const uint32_t *a) { return uint32_t((gP.flags & a[0]) != 0); });
    gP.baseLot.On(39, [](Fake &, const uint32_t *) { return gP.worth; });
    gP.baseLot.On(40, [](Fake &, const uint32_t *a) { return gP.worth = a[0]; });
    gP.baseLot.On(41, [](Fake &, const uint32_t *) { return gP.worth = 0x4d2; });

    // Factors around nothing: they decide the class of a lot without any worth.
    const bool tiny = Chance(rng, 50);
    for (unsigned i = 0; i < kIndexes; ++i) {
        gP.hasTuning[i] = Chance(rng, 85);
        gP.tuning[i] = tiny ? int16_t(int(rng() % 5) - 2) : int16_t(rng() % 1200);
    }

    gP.simulator.Reset<kSimulator>(22);
    gP.simulator.On(16, [](Fake &, const uint32_t *a) {
        Note("the value", uint32_t(uint16_t(a[1])));
        return 0u;
    });
    W().globals.Returns(3, &gP.simulator);

    gP.hasPack = Chance(rng, 80);
    gP.behavior.Reset<kBehavior>(23);
    gP.definition.Reset<kDefinition>(24);
    gP.definition.Returns(18, &gP.behavior);
    gP.folder.Reset<kFolder>(25);
    gP.folder.Returns(14, &gP.definition);
    W().globals.Returns(24, &gP.folder);
    gP.simulation = {ObjectTable(), 1, {int32_t(rng() % 3 | rng() << 16), 0x7777}};
    gP.sign = {ObjectTable(), 2, {}};
    gP.objects.Reset<kObjects>(26);
    gP.objects.Returns(42, Chance(rng, 80) ? static_cast<const void *>(&gP.sign) : nullptr);
    W().globals.Returns(26, &gP.objects);
}

// The command with none, one (mostly) or two of `words`.
template <size_t N> std::string Line(Rng &rng, const char *name, const char *const (&words)[N])
{
    std::string line = name;
    for (unsigned n = Chance(rng, 92) ? 1 : rng() % 3; n > 0; --n) line += std::string(" ") + Pick(rng, words);
    return line;
}

} // namespace

DIFF_TEST(ToolbarCheats_ChangeLotClassification, 0x76f127)
{
    const LotStands stands;
    Execute<cChangeLotClassificationCheat>(
        ctx, 0x76f127, 600, {"SetLotClass", "MarkChanged", "SetGlobal", "thrown"}, [](drawfx::Cells &, Rng &rng) {
            static const char *const kWords[] = {"low", "middle", "high", "low", "middle", "high", "High", "lowest"};
            BuildLot(rng);
            return Line(rng, "changeLotClassification", kWords);
        });
}

DIFF_TEST(ToolbarCheats_PrintLotClass, 0x771012)
{
    Execute<cPrintLotClassCheat>(ctx, 0x771012, 150, {"CreateTextNotification", "thrown"}, [](drawfx::Cells &, Rng &rng) {
        BuildLot(rng);
        return std::string("printLotClass");
    });
}

DIFF_TEST(ToolbarCheats_ClearLotClassValue, 0x76f99e)
{
    const LotStands stands;
    Execute<cClearLotClassValueCheat>(
        ctx, 0x76f99e, 600, {"ResetLotClass", "MarkChanged", "SetGlobal", "CreateTextNotification", "thrown"},
        [](drawfx::Cells &, Rng &rng) {
            BuildLot(rng);
            return std::string("clearLotClassValue");
        });
}

DIFF_TEST(ToolbarCheats_ChangeLotZoning, 0x76f3a3)
{
    const LotStands stands;
    Execute<cChangeLotZoningCheat>(
        ctx, 0x76f3a3, 800,
        {"SetLotType", "SetGlobal", "RunTreeByName", "ReportAnimError", "ShowDialog", "HasOptionBits", "thrown"},
        [](drawfx::Cells &, Rng &rng) {
            static const char *const kWords[] = {"residential",    "community",     "greek",          "dorm",
                                                 "secretsociety",  "hotel",         "secrethobbylot", "secretvacationlot",
                                                 "secretwitchlot", "apartmentbase", "apartmentbase",  "apartmentbase",
                                                 "apartmentbase",  "Community",     "apartmentsublot"};
            BuildLot(rng);
            return Line(rng, "changeLotZoning", kWords);
        });
}
