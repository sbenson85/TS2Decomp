// The user interface's cheats that make, change and leave neighbourhoods (src/ui/ToolbarCheatsNeighborhoods.size.cpp):
// 0x76fbe3, 0x770abb, 0x77080d, 0x770380, 0x76f6f8, 0x770006, 0x770e40, 0x7711a9.
//
// Method and what is compared: tests/ui_toolbar_cheats_fx.h. The neighbourhood, family and neighbor managers keep lists the
// calls change. Stood in for on both sides, each with a test of its own: cRZFileName::Init and Exists (0x1c8bb8, 0x1c8644),
// GetAppOptionText (0x1d0c00), cTSProductInfo::RunningProduct (0xb39350) and the object registry's getter (0x1ae18d).
//
// Narrowings:
// 0x76fd1a, 0x76fd58, 0x76fde5, 0x76ffe7, 0x770351, 0x770a9f, 0x770d11, 0x76f982, 0x770cf7, 0x770471, 0x77046a, 0x770444,
// 0x76f975, 0x76f866, 0x770ff6 and 0x7712d0 (the errors' texts): that there is one and always the same for one of the
// game's, not its words. Ours are other sentences (DEVIATION(prose)).
// 0x770006: a family's member who is no neighbor turns up later: the original never ends for one who does not (0x7700ff goes
// round while there are members).
#include "ui_toolbar_cheats_fx.h"

#include "app/AppInit.h"
#include "gz/cIGZCOM.h"
#include "rz/StaticGetters.h"
#include "rz/cRZFileName.h"
#include "ts/cTSProductInfo.h"
#include "ui/NeighborhoodDialogParts.h"
#include "ui/cGZWinMsgBox.h"

using namespace cheatfx;

namespace {

FAKE_IFACE(kCom, 4, {3, "GetClassObject", "uuW0", Ret::Byte});
FAKE_IFACE(kSpecification, 12, {3, "SetName", "S"}, {4, "SetTerrainFile", "S"}, {5, "SetDescription", "S"},
           {6, "SetThumbnail", "a"}, {7, "SetTerrainType", "S"}, {8, "SetKind", "u"}, {9, "SetCategory", "u"},
           {10, "SetTemplate", "a"});
FAKE_IFACE(kNeighborhood, 32, {4, "GetName", ""}, {6, "GetDescription", ""}, {8, "GetFilePrefix", ""}, {17, "SetKind", "u"},
           {18, "GetKind", ""}, {31, "IsKind567", "", Ret::Byte});
FAKE_IFACE(kNeighborhoods, 20, {5, "Save", "", Ret::Byte}, {10, "GetByName", "s"}, {11, "FindAccepting", "s"},
           {12, "GetNamedList", "sW0", Ret::Byte}, {14, "Filter", "W0uu", Ret::Byte}, {19, "Remove", "a", Ret::Byte});
FAKE_IFACE(kNeighbors, 22, {15, "NextNeighborId", "ub"}, {16, "GetNeighbor", "ub"}, {17, "FindNeighborByKey", "u"},
           {21, "RemoveNeighbor", "a"});
FAKE_IFACE(kNeighbor, 36, {35, "IsPersonDataFlagged", "", Ret::Byte});
FAKE_IFACE(kFamilies, 20, {11, "GetFamily", "u"}, {14, "RemoveFamily", "a"}, {15, "RemoveEmptyFamilies", ""},
           {18, "RemoveNeighborFromFamily", "aa"}, {19, "GetFamilyIds", "W0"});
FAKE_IFACE(kFamily, 44, {24, "CountMembers", "u"}, {26, "GetMemberIdSlot", "u"}, {37, "GetName", ""}, {42, "GetHomeLot", ""},
           {43, "SetHomeLot", "u"});
FAKE_IFACE(kPlayedNeighborhood, 58, {57, "GetLot", "u"});
FAKE_IFACE(kLot, 35, {4, "GetBaseLotInfo", ""}, {34, "SetUnidentified4C", "u"});
FAKE_IFACE(kBaseLot, 24, {22, "MarkChanged", "u"}, {23, "ClearFlags", "u"});
FAKE_IFACE(kPicture, 3);
FAKE_IFACE(kThumbnails, 53, {52, "GetNeighborhoodThumbnail", "auW0", Ret::Byte});

constexpr unsigned kMany = 8;
struct Parts {
    Fake com, neighborhoods, thumbnails, neighbors, families, played;
    Fake specifications[kMany], hoods[kMany], pictures[kMany], people[kMany], familyOf[kMany], lots[kMany], baseLots[kMany];
    cRZString names[kMany], descriptions[kMany], prefixes[kMany], familyNames[kMany];
    unsigned made, listed;
    bool fileExists, isPlayed;
    uint32_t members[kMany][3]; // the families': a neighbor's key each
    uint32_t memberCount[kMany];
    std::string line;
};
Parts gP;

// ---- what is stood in for on both sides ----

cIGZCOM *__cdecl StandCom() { return reinterpret_cast<cIGZCOM *>(&gP.com); }
// (The real one completes a path without a drive with the current directory.)
bool __fastcall StandInit(cRZFileName *file, void *, const cRZString *path)
{
    NoteText("Init", path->ToChar());
    file->mFull = path->ToChar();
    return true;
}
bool __fastcall StandExists(cRZFileName *file)
{
    NoteText("Exists", file->mFull.ToChar());
    return gP.fileExists;
}
bool __cdecl StandOption(uint32_t id, cIGZString *out, uint32_t a, uint32_t b, int32_t mask)
{
    Note("GetAppOptionText", {id, a, b, uint32_t(mask), uint32_t(out->Strlen())});
    *static_cast<cRZString *>(out) = "C:\\terrains\\";
    return true;
}
uint32_t __cdecl StandProduct()
{
    return 0x12; // not what ours answers: equal functions are one function
}

struct NeighborhoodStands {
    shape::StandIn com{0x1ae18d, &GZCOM, &StandCom};
    shape::StandIn init{0x1c8bb8, &cRZFileName::Init, &StandInit};
    shape::StandIn exists{0x1c8644, &cRZFileName::Exists, &StandExists};
    shape::StandIn option{0x1d0c00, &appinit::GetAppOptionText, &StandOption};
    shape::StandIn product{0xb39350, &cTSProductInfo::RunningProduct, &StandProduct};
};

// ---- the world ----

const char *const kNames[] = {"Pleasantview", "pleasantview", "Bluewater", "Three Lakes", "Twikkii", "Downtown"};

void Append(uint32_t list, Fake &hood)
{
    using Reference = cRZAutoRefCount<cITSNeighborhoodInfo>;
    At<nhood_ui::NeighborhoodList>(list)->push_back(Reference(reinterpret_cast<cITSNeighborhoodInfo *>(&hood)));
}

void BuildNeighborhoods(Rng &rng)
{
    gP.made = 0;
    for (unsigned i = 0; i < kMany; ++i) {
        gP.specifications[i].Reset<kSpecification>(40 + i);
        gP.names[i] = Pick(rng, kNames);
        gP.descriptions[i] = (std::string("about ") + char('a' + i)).c_str();
        gP.prefixes[i] = (std::string("N00") + char('1' + i)).c_str();
        gP.hoods[i].Reset<kNeighborhood>(60 + i);
        gP.hoods[i].Returns(4, &gP.names[i]);
        gP.hoods[i].Returns(6, &gP.descriptions[i]);
        gP.hoods[i].Returns(8, &gP.prefixes[i]);
        const uint32_t kind = 1 + rng() % 8;
        gP.hoods[i].Returns(18, kind);
        gP.hoods[i].Returns(31, uint32_t(kind >= 5 && kind <= 7));
        gP.pictures[i].Reset<kPicture>(80 + i);
    }
    // The lists hold their neighbourhoods; how often the loops do so besides is not compared (the balance is).
    W().unread = {{&kNeighborhood, 1}, {&kNeighborhood, 2}, {&kNeighbors, 15}};
    gP.com.Reset<kCom>(20);
    gP.com.On(3, [](Fake &, const uint32_t *a) {
        Fake &made = gP.specifications[gP.made++ % kMany];
        ++made.refs;
        GiveOut(a[2], made);
        return 1u;
    });
    gP.listed = Chance(rng, 10) ? 0 : 1 + rng() % kMany;
    gP.neighborhoods.Reset<kNeighborhoods>(21);
    gP.neighborhoods.On(14, [](Fake &, const uint32_t *a) {
        for (unsigned i = 0; i < gP.listed; ++i) Append(a[0], gP.hoods[i]);
        return uint32_t(gP.listed != 0);
    });
    gP.neighborhoods.On(12, [](Fake &self, const uint32_t *a) {
        if (self.value[0]) Append(a[1], gP.hoods[1]), Append(a[1], gP.hoods[2]);
        return self.value[0];
    });
    gP.neighborhoods.value[0] = Chance(rng, 25);
    gP.neighborhoods.On(11, [](Fake &, const uint32_t *a) {
        for (unsigned i = 0; i < kMany; ++i)
            if (gP.names[i].IsEqual(At<const char>(a[0]), false)) return drawfx::P(&gP.hoods[i]);
        return 0u;
    });
    gP.neighborhoods.Returns(10, &gP.hoods[Chance(rng, 50) ? 0 : 1 + rng() % 7]);
    gP.neighborhoods.Returns(19, uint32_t(Chance(rng, 70)));
    gP.neighborhoods.Returns(5, uint32_t(rng() % 2));
    W().globals.Returns(8, &gP.neighborhoods);

    static const uint32_t kModes[] = {kChooserMode, kLotMode, 0};
    W().gameState.Returns(5, Chance(rng, 80) ? kNeighborhoodMode : Pick(rng, kModes));
    W().gameState.Returns(6, &gP.hoods[0]);
    W().gameState.Returns(24, uint32_t(Chance(rng, 80)));
    W().gameState.On(31, [](Fake &, const uint32_t *a) { // the reference is the slot's
        if (a[0]) --At<Fake>(a[0])->refs;
        return 0u;
    });
    gP.thumbnails.Reset<kThumbnails>(22);
    gP.thumbnails.value[0] = rng();
    gP.thumbnails.On(52, [](Fake &self, const uint32_t *a) {
        for (unsigned i = 0; i < kMany; ++i) {
            if (At<Fake>(a[0]) != &gP.hoods[i] || self.value[0] >> i % 8 * 3 % 8 == 0) continue;
            ++gP.pictures[i].refs;
            GiveOut(a[2], gP.pictures[i]);
            return 1u;
        }
        return 0u;
    });
}

} // namespace

// ---- making them ----

DIFF_TEST(ToolbarCheats_CreateNeighborhood, 0x76fbe3)
{
    const NeighborhoodStands stands;
    Execute<cCreateNeighborhoodCheat>(
        ctx, 0x76fbe3, 600, {"sent", "GetAppOptionText", "SetTerrainFile", "SetCategory", "thrown"},
        [](drawfx::Cells &, Rng &rng) {
            static const char *const kTypes[] = {"primary",       "university",         "downtown",        "suburb",
                                                 "vacation_asia", "vacation_mountains", "vacation_tropics", "Primary",
                                                 "UNIVERSITY",    "asia",               "Downtown",         "vacation"};
            static const char *const kTerrains[] = {"hills.sc4", "\"C:\\my terrains\\Flat.SC4\"", "sub\\sea.sc4"};
            BuildNeighborhoods(rng);
            gP.fileExists = Chance(rng, 50);
            std::string line = std::string("createNeighborhood ") + (Chance(rng, 50) ? "Hilltown" : "\"New Hill Town\"");
            const unsigned words = Chance(rng, 90) ? 3 : 1 + rng() % 4;
            if (words >= 2) line += std::string(" ") + Pick(rng, kTerrains);
            if (words >= 3) line += std::string(" ") + Pick(rng, kTypes);
            if (words >= 4) line += " more";
            return line;
        });
}

DIFF_TEST(ToolbarCheats_InstallNeighborhood, 0x770abb)
{
    const NeighborhoodStands stands;
    Execute<cInstallNeighborhoodCheat>(ctx, 0x770abb, 300, {"sent", "SetTemplate", "thrown"}, [](drawfx::Cells &, Rng &rng) {
        BuildNeighborhoods(rng);
        std::string line = std::string("installNeighborhood \"") + (Chance(rng, 90) ? Pick(rng, kNames) : "Nowhere") + "\"";
        for (unsigned words = Chance(rng, 90) ? 1 : rng() % 3; words > 0; --words) line += " \"My Town\"";
        return line;
    });
}

DIFF_TEST(ToolbarCheats_InstallAllVacationNeighborhoods, 0x77080d)
{
    const NeighborhoodStands stands;
    Execute<cInstallAllVacationNeighborhoodCheat>(
        ctx, 0x77080d, 300, {"sent", "AddUnidentifiedItem", "SetThumbnail", "GetNeighborhoodThumbnail", "thrown"},
        [](drawfx::Cells &cells, Rng &rng) {
            BuildNeighborhoods(rng);
            W().uiServices.Returns(4, Chance(rng, 80) ? &gP.thumbnails : nullptr);
            if (Chance(rng, 10)) W().services[0xebd09b07] = nullptr, cells.Set(kUIServicesCell, 0u);
            return std::string("installAllVacationNeighborhoods");
        });
}

// ---- deleting and changing them ----

DIFF_TEST(ToolbarCheats_DeleteNeighborhood, 0x770380)
{
    Execute<cDeleteNeighborhoodCheat>(ctx, 0x770380, 400, {"Remove", "GetByName", "thrown"}, [](drawfx::Cells &, Rng &rng) {
        BuildNeighborhoods(rng);
        std::string line = "deleteNeighborhood";
        for (unsigned words = Chance(rng, 90) ? 1 : rng() % 3; words > 0; --words)
            line += std::string(" \"") + (Chance(rng, 90) ? Pick(rng, kNames) : "Nowhere") + "\"";
        return line;
    });
}

DIFF_TEST(ToolbarCheats_ChangeNeighborhoodType, 0x76f6f8)
{
    Execute<cChangeNeighborhoodTypeCheat>(
        ctx, 0x76f6f8, 400, {"SetKind", "Save", "sent", "GetNamedList", "thrown"}, [](drawfx::Cells &, Rng &rng) {
            static const char *const kTypes[] = {"university", "primary", "downtown", "suburb",   "asia",
                                                 "mountains",  "tropics", "Primary",  "nonsense", "DOWNTOWN"};
            BuildNeighborhoods(rng);
            std::string line = "changeNeighborhoodType";
            for (unsigned words = Chance(rng, 90) ? 1 : rng() % 3; words > 0; --words)
                line += std::string(" ") + Pick(rng, kTypes);
            return line;
        });
}

// ---- deleteAllCharacters ----

namespace {

constexpr int16_t kFamilyIds[kMany] = {0, 1, 2, 5, 0x7fff, -3, 9, 12};
constexpr int16_t kNeighborIds[kMany] = {1, 2, 7, 300, -20, 0x7ffe, 12, 13};

void BuildPeople(Rng &rng)
{
    static const char *const kFamilyNames[] = {"Goth", "goth", "Pleasant", "Broke", ""};
    for (unsigned i = 0; i < kMany; ++i) {
        gP.people[i].Reset<kNeighbor>(100 + i);
        gP.people[i].Returns(35, uint32_t(Chance(rng, 60)));
        gP.people[i].value[0] = Chance(rng, 80); // whether the manager has this one
        gP.people[i].value[1] = Chance(rng, 20); // how often it is not found by its key
        gP.baseLots[i].Reset<kBaseLot>(160 + i);
        gP.lots[i].Reset<kLot>(140 + i);
        gP.lots[i].Returns(4, &gP.baseLots[i]);
        gP.familyNames[i] = Pick(rng, kFamilyNames);
        gP.familyOf[i].Reset<kFamily>(120 + i);
        gP.familyOf[i].Returns(37, &gP.familyNames[i]);
        gP.familyOf[i].Returns(42, Chance(rng, 70) ? 1 + rng() % (kMany + 3) : 0);
        gP.memberCount[i] = rng() % 4;
        for (uint32_t &member : gP.members[i]) member = 0x5000 + rng() % kMany;
        gP.familyOf[i].On(24, [](Fake &self, const uint32_t *) { return gP.memberCount[self.id - 120]; });
        gP.familyOf[i].On(26, [](Fake &self, const uint32_t *a) {
            const uint32_t family = self.id - 120;
            return drawfx::P(&gP.members[family][(gP.memberCount[family] - 1 - a[0]) % 3]);
        });
    }
    gP.families.Reset<kFamilies>(23);
    gP.families.value[0] = rng() % (kMany + 1);
    gP.families.value[1] = Chance(rng, 80) ? kMany : rng() % kMany; // the family that is not there
    gP.families.On(19, [](Fake &self, const uint32_t *a) {
        auto &ids = *At<std::vector<int16_t, GZServiceAllocator<int16_t>>>(a[0]);
        Note("ids before", uint32_t(ids.size()));
        ids.assign(kFamilyIds, kFamilyIds + self.value[0]);
        return 0u;
    });
    gP.families.On(11, [](Fake &self, const uint32_t *a) {
        for (unsigned i = 0; i < kMany; ++i)
            if (kFamilyIds[i] == int32_t(a[0]) && i != self.value[1]) return drawfx::P(&gP.familyOf[i]);
        return 0u;
    });
    gP.families.On(18, [](Fake &, const uint32_t *a) {
        --gP.memberCount[At<Fake>(a[1])->id - 120];
        return 0u;
    });
    gP.neighbors.Reset<kNeighbors>(24);
    gP.neighbors.On(17, [](Fake &, const uint32_t *a) {
        Fake &person = gP.people[a[0] % kMany];
        if (person.value[1]) return --person.value[1], 0u;
        return drawfx::P(&person);
    });
    gP.neighbors.On(15, [](Fake &, const uint32_t *a) {
        Note("the neighbor after", {uint32_t(uint16_t(a[0])), a[1] & 0xff}); // an id is 16 bits, those above are anything
        unsigned next = 0;
        while (int16_t(a[0]) != 0 && kNeighborIds[next++] != int16_t(a[0])) {}
        return 0x9990000u | (next < kMany ? uint16_t(kNeighborIds[next]) : 0u);
    });
    gP.neighbors.On(16, [](Fake &, const uint32_t *a) {
        for (unsigned i = 0; i < kMany; ++i)
            if (kNeighborIds[i] == int16_t(a[0]) && gP.people[i].value[0]) return drawfx::P(&gP.people[i]);
        return 0u;
    });
    gP.played.Reset<kPlayedNeighborhood>(25);
    gP.played.On(57, [](Fake &, const uint32_t *a) { return a[0] <= kMany ? drawfx::P(&gP.lots[a[0] - 1]) : 0u; });
    W().globals.Returns(6, &gP.played);
    W().globals.Returns(9, &gP.families);
    W().globals.Returns(10, &gP.neighbors);
}

} // namespace

DIFF_TEST(ToolbarCheats_DeleteAllCharacters, 0x770006)
{
    Execute<cDeleteAllCharactersCheat>(
        ctx, 0x770006, 500,
        {"RemoveNeighborFromFamily", "RemoveFamily", "RemoveNeighbor", "SetUnidentified4C", "ClearFlags", "ShowDialog", "sent",
         "RemoveEmptyFamilies", "thrown"},
        [](drawfx::Cells &cells, Rng &rng) {
            BuildNeighborhoods(rng);
            BuildPeople(rng);
            W().toolbar.Returns(82, Chance(rng, 80) ? uint32_t(cGZWinMsgBox::kButtonYes) : rng() % 5);
            if (Chance(rng, 5)) W().globals.Returns(9, 0u);
            if (Chance(rng, 5)) W().globals.Returns(10, 0u);
            if (Chance(rng, 5)) W().globals.Returns(23, 0u), W().globals.AllowDefault(23, "no game: nothing to delete");
            if (Chance(rng, 5)) W().services[0x7a3e566d] = nullptr, cells.Set(kGlobalsCell, 0u);
            return std::string("deleteAllCharacters");
        });
}

// ---- loadLot, quit ----

DIFF_TEST(ToolbarCheats_LoadLot, 0x770e40)
{
    Execute<cLoadLotCheat>(ctx, 0x770e40, 400, {"sent", "GetFamilyIds", "thrown"}, [](drawfx::Cells &, Rng &rng) {
        static const char *const kFamilies[] = {"Goth", "goth", "Pleasant", "Broke", "Nobody", "\"\""};
        BuildNeighborhoods(rng);
        BuildPeople(rng);
        if (Chance(rng, 5)) W().globals.Returns(9, 0u);
        std::string line = "loadLot";
        const unsigned words = Chance(rng, 90) ? 1 + rng() % 2 : rng() % 4;
        if (words >= 1) line += " \"165 Sim Lane\"";
        for (unsigned i = 1; i < words; ++i) line += std::string(" ") + Pick(rng, kFamilies);
        return line;
    });
}

DIFF_TEST(ToolbarCheats_Quit, 0x7711a9)
{
    Execute<cQuitCheat>(ctx, 0x7711a9, 200, {"sent", "EvalBool", "thrown"}, [](drawfx::Cells &, Rng &rng) {
        BuildNeighborhoods(rng);
        std::string line = "quit";
        for (unsigned words = rng() % 4; words > 0; --words) line += Chance(rng, 50) ? " true" : " false";
        return line;
    });
}
