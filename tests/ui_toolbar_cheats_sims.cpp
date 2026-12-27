// The user interface's cheats that tell about a Sim (src/ui/ToolbarCheatsSims.size.cpp, src/ui/ToolbarCheatsQueries.cpp):
// simDNA (0x7713c8) and what it writes (0x772048); simOutfit (0x771798, with all it calls: 0x76ec41, 0x771d34, 0x771ce8,
// 0x771d5a, 0x771eac, 0x772b81, 0x76ebb1, 0x772f41, 0x77303b, 0x772c2d), its name and help (0x77202a, 0x76ed60); the
// queries (0x549fe0, 0x54a670, 0x54d830).
//
// Method and what is compared: tests/ui_toolbar_cheats_fx.h. simOutfit's option spec is real on both sides: the constructor's
// patterns (ours on both; the game's are compared in tests/ui_toolbar_cheats.cpp) read a command line into the members. Stood
// in for on both sides, each with a test of its own: DescribeOutfitParts (0x74cb2f), CurrentLotGroup (0x54a380),
// FindPersonOnLot (0x54a160), LoadSimOutfit (0x54ac80) and the output file's constructor (0x1b4e80: the stream is a fake).
//
// Narrowings:
// 0x771779, 0x771772 (0x7713c8), 0x771e8d, 0x771e69 (0x771d5a) and 0x772c0e (0x772b81), the errors' texts: that there is one and
// always the same for one of the game's, not its words. Ours are other sentences (DEVIATION(prose)).
// 0x772f41 (no work outfits, 0x772f62) and 0x77303b (not this one, 0x7730d5) tell a sentence: its being there and the outfit's
// number are compared, not its words (DEVIATION(prose)).
// 0x7713c8: a neighbor has person data: 0x7715e4 reads it unchecked.
#include "ui_toolbar_cheats_fx.h"

#include "misc/HexParse.h"
#include "rz/RZFileStreams.h"
#include "simantics/GscObjectFlags.h"
#include "ts/PersonOnLot.h"
#include "ts/cTSPerson.h"
#include "ts/cTSSimDNA.h"
#include "ui/ClothingDialogShared.h"
#include "ui/cTSUICASComponent.h"

using namespace cheatfx;

namespace {

FAKE_IFACE(kObjects, 46, {45, "GetPersons", ""});
FAKE_IFACE(kNeighbors, 17, {15, "NextNeighborId", "bb"}, {16, "GetNeighbor", "bb"});
FAKE_IFACE(kNeighbor, 11, {10, "GetPersonData", ""});
FAKE_IFACE(kPerson, 58, {8, "GetSimObject", ""}, {10, "GetPersonData", "uu"}, {57, "GetSimRow", ""});
FAKE_IFACE(kObject, 189, {61, "GetObjectInfo", ""}, {188, "IsAvailable", "", Ret::Byte});
FAKE_IFACE(kDefinition, 68, {7, "GetName", "W0", Ret::Byte}, {28, "GetGUID", ""}, {49, "CopyCatalogName", "W0", Ret::Byte},
           {67, "GetSourceFileRef", ""});
FAKE_IFACE(kFileRef, 12, {11, "GetGroup", ""});
FAKE_IFACE(kDefinitions, 15, {14, "FindObject", "u"});
FAKE_IFACE(kGenetics, 5, {4, "GetDNA", "bW0", Ret::Byte});
FAKE_IFACE(kDNA, 7, {6, "GetGene", "W0u"});
FAKE_IFACE(kCatalog, 21, {14, "FindType2", "W0bbbua"}, {17, "FindType3", "W0bbbua"}, {20, "FindOverlayProps", "W0bbbaaW4b"});
FAKE_IFACE(kEntry, 17, {13, "GetName", ""}, {16, "GetCreator", ""});
FAKE_IFACE(kTone, 5, {3, "GetSkinEntryBase", ""}, {4, "GetFamily", ""});
FAKE_IFACE(kBridge, 10, {9, "GetSelectedPerson", ""});
FAKE_IFACE(kPersist, 37, {5, "GetResource", "W4uW0uu", Ret::Byte}, {36, "ListKeys", "W0uu"});
FAKE_IFACE(kOutfit, 24, {22, "GetAges", ""}, {23, "GetGenders", ""});
FAKE_IFACE(kCAS, 11, {10, "ApplySpecialOutfit", "W4ub", Ret::Byte});
FAKE_IFACE(kStream, 15, {3, "Flush", ""}, {14, "SetRZCharStr", "a", Ret::Byte});

using Key = cGZPersistResourceKey;
constexpr uint32_t kOutfitType = 0xac598eac, kWorkOutfit = 0xb0858c5f;
constexpr uint32_t kSkinCatalogCell = 0x10faf74, kPersistCell = 0x10faf6c, kCASCell = 0x10cc8ec;
constexpr unsigned kMany = 6, kGenes = 8;

struct Parts {
    Fake objects, neighborManager, definitions, genetics, catalog, bridge, persist, cas, stream;
    Fake neighbors[kMany], persons[kMany], bodies[kMany], selectors[2 * kMany], fileRefs[2 * kMany], dnas[kMany];
    Fake entries[kMany], tones[2 * kMany], outfits[kMany];
    cRZString names[2 * kMany];
    cRZString alleles[kGenes][2];
    Key families[kMany], creators[kMany];
    std::string entryNames[kMany];
    const void *personFaces[kMany];
    struct {
        const void **begin, **end, **capacity;
    } personList;
    uint32_t toneCount, eyeCount, lotGroup, keyCount;
    bool hasOutfit;
};
Parts gP;

constexpr int16_t kNeighborIds[kMany] = {3, 4, 17, 300, -20, 0x7ffe};
const char *const kNames[] = {"Bella", "bella", "Mortimer", "Don", "Dina"};

template <size_t N> int32_t IndexOf(const Fake (&fakes)[N], const void *object)
{
    for (uint32_t i = 0; i < N; ++i)
        if (object == &fakes[i]) return int32_t(i);
    return -1;
}

uint32_t CopyName(Fake &self, const uint32_t *a)
{
    const uint32_t i = self.id - 160;
    *At<cIGZString>(a[0]) = *static_cast<const cIGZString *>(&gP.names[i]);
    return !gP.names[i].IsEmpty();
}

void BuildPeople(drawfx::Cells &, Rng &rng)
{
    const unsigned present = rng() % (kMany + 1);
    for (unsigned i = 0; i < 2 * kMany; ++i) {
        gP.names[i] = Chance(rng, 95) ? Pick(rng, kNames) : "";
        gP.fileRefs[i].Reset<kFileRef>(180 + i);
        gP.fileRefs[i].Returns(11, 0x7f000100u + i);
        gP.selectors[i].Reset<kDefinition>(160 + i);
        gP.selectors[i].On(7, &CopyName);
        gP.selectors[i].On(49, &CopyName);
        gP.selectors[i].Returns(28, 0x00d10000u + i);
        gP.selectors[i].Returns(67, &gP.fileRefs[i]);
    }
    for (unsigned i = 0; i < kMany; ++i) {
        gP.bodies[i].Reset<kObject>(120 + i);
        gP.bodies[i].Returns(61, &gP.selectors[i]);
        gP.bodies[i].Returns(188, uint32_t(Chance(rng, 80)));
        gP.persons[i].Reset<kPerson>(100 + i);
        gP.persons[i].Returns(8, &gP.bodies[i]);
        gP.persons[i].Returns(57, 0xabcd0000u | uint16_t(kNeighborIds[i]));
        // Dressed as: itself, another definition, one that is not there.
        gP.persons[i].value[0] = 0x00d10000u + (Chance(rng, 40) ? i : rng() % (2 * kMany + 1));
        gP.persons[i].value[1] = rng() % 0x10;
        gP.persons[i].On(10, [](Fake &self, const uint32_t *a) {
            return 0x55550000u | (a[0] == 0x77   ? uint16_t(self.value[0])
                                  : a[0] == 0x78 ? uint16_t(self.value[0] >> 16)
                                  : a[0] == 8    ? self.value[1]
                                                 : 0xbad);
        });
        gP.personFaces[i] = &gP.persons[i];
        gP.neighbors[i].Reset<kNeighbor>(140 + i);
        gP.neighbors[i].Returns(10, &gP.selectors[i]);
        gP.neighbors[i].value[0] = Chance(rng, 85);
    }
    gP.personList = {gP.personFaces, gP.personFaces + present, gP.personFaces + kMany};
    gP.objects.Reset<kObjects>(20);
    gP.objects.Returns(45, &gP.personList);
    gP.neighborManager.Reset<kNeighbors>(21);
    gP.neighborManager.On(15, [](Fake &, const uint32_t *a) {
        Note("the neighbor after", uint32_t(uint16_t(a[0]))); // an id is 16 bits, those above are anything
        unsigned next = 0;
        while (int16_t(a[0]) != 0 && kNeighborIds[next++] != int16_t(a[0])) {}
        return 0x9990000u | (next < kMany ? uint16_t(kNeighborIds[next]) : 0u);
    });
    gP.neighborManager.On(16, [](Fake &, const uint32_t *a) {
        Note("the neighbor", uint32_t(uint16_t(a[0])));
        for (unsigned i = 0; i < kMany; ++i)
            if (kNeighborIds[i] == int16_t(a[0]) && gP.neighbors[i].value[0]) return drawfx::P(&gP.neighbors[i]);
        return 0u;
    });
    W().globals.Returns(26, &gP.objects);
    W().globals.Returns(10, &gP.neighborManager);
    // Getters, and how often a person is counted: the balance is compared.
    W().unread = {{&kPerson, 1}, {&kPerson, 2}, {&kPerson, 8}, {&kPerson, 57}, {&kObject, 61}, {&kObjects, 45},
                  {&kNeighbor, 10}, {&kTone, 3}, {&kTone, 4}, {&kEntry, 13}, {&kEntry, 16}, {&kDefinition, 28}};
}

std::string FamilyText(const Key &family)
{
    GZServiceString text;
    nTSCASCore::SkinKeyToText(&family, &text);
    return text.c_str();
}

void BuildGenes(drawfx::Cells &cells, Rng &rng)
{
    static const char *const kToneNames[] = {"Blond", "Black", "Custom hair", "Light", "Dark"};
    for (unsigned i = 0; i < kMany; ++i) {
        gP.families[i] = {rng() % 3 ? 0u : 1u, 0u, rng() % 4, 0x100u + rng() % 3};
        gP.creators[i] = {0, 0, 0, Chance(rng, 70) ? 0u : 5u};
        gP.entryNames[i] = Pick(rng, kToneNames);
        gP.entries[i].Reset<kEntry>(40 + i);
        gP.entries[i].Returns(13, gP.entryNames[i].c_str());
        gP.entries[i].Returns(16, &gP.creators[i]);
        gP.dnas[i].Reset<kDNA>(50 + i);
        gP.dnas[i].On(6, [](Fake &, const uint32_t *a) {
            auto &pair = *At<nTSGenetics::DNAStringPair>(a[0]);
            pair = {&gP.alleles[a[1] % kGenes][0], &gP.alleles[a[1] % kGenes][1]};
            pair.first->AddRef();
            pair.second->AddRef();
            return a[0];
        });
    }
    for (unsigned i = 0; i < 2 * kMany; ++i) {
        gP.tones[i].Reset<kTone>(60 + i);
        gP.tones[i].Returns(3, &gP.entries[i % kMany]);
        gP.tones[i].Returns(4, &gP.families[rng() % kMany]);
    }
    for (auto &pair : gP.alleles) {
        for (cRZString &allele : pair) {
            std::string text = Chance(rng, 85) ? FamilyText(gP.families[rng() % kMany]) : "nose,jaw,";
            if (Chance(rng, 30))
                for (char &c : text) {
                    const auto letter = static_cast<unsigned char>(c);
                    c = char(Chance(rng, 50) ? std::toupper(letter) : std::tolower(letter));
                }
            allele = text.c_str();
        }
    }
    static const bool kept = [] { // by the test: nothing deletes them
        for (auto &pair : gP.alleles)
            for (cRZString &allele : pair) allele.AddRef();
        return true;
    }();
    static_cast<void>(kept);
    gP.toneCount = rng() % (2 * kMany + 1);
    gP.eyeCount = rng() % 4;
    gP.catalog.Reset<kCatalog>(22);
    const auto addTones = [](Fake &, const uint32_t *a) {
        auto &found = *At<nTSCASCore::SkinPtrVector>(a[0]);
        Note("found before", uint32_t(found.size()));
        for (unsigned i = 0; i < gP.toneCount; ++i) found.push_back(&gP.tones[i]);
        return 0u;
    };
    gP.catalog.On(14, addTones);
    gP.catalog.On(17, addTones);
    gP.catalog.On(20, [](Fake &, const uint32_t *a) { // the search adds to the list
        auto &found = *At<nTSCASCore::SkinPtrVector>(a[0]);
        Note("found before", uint32_t(found.size()));
        Note("the category", uint32_t(uint16_t(a[7])));
        const uint32_t instance = At<const uint32_t>(a[6])[2];
        for (unsigned i = 0; i < gP.eyeCount && instance != 2; ++i) found.push_back(&gP.entries[(instance + i) % kMany]);
        return 0u;
    });
    W().services[0x0bcf1b58] = &gP.catalog;
    cells.Set(kSkinCatalogCell, &gP.catalog);
}

} // namespace

// ---- simDNA ----

DIFF_TEST(ToolbarCheats_DescribeDNA, 0x772048)
{
    static bool hasDNA;
    const auto original = ctx.Original<void(__cdecl *)(cRZString *, nTSGenetics::cITSSimDNA *)>(0x772048);
    const auto run = [](void(__cdecl *describe)(cRZString *, nTSGenetics::cITSSimDNA *)) {
        cRZString text("so far\n");
        describe(&text, hasDNA ? reinterpret_cast<nTSGenetics::cITSSimDNA *>(&gP.dnas[0]) : nullptr);
        NoteText("described", text.ToChar());
        for (auto &pair : gP.alleles)
            for (cRZString &allele : pair) Note("an allele's references", {allele.AddRef(), allele.Release()});
    };
    Compare(
        ctx, "DescribeDNA", 500, {"GetGene", "FindType2", "FindType3", "FindOverlayProps"},
        [](drawfx::Cells &cells, Rng &rng) {
            BuildPeople(cells, rng);
            BuildGenes(cells, rng);
            hasDNA = Chance(rng, 95);
        },
        [&] { run(original); }, [&] { run(&toolbarcheats::DescribeDNA); });
}

DIFF_TEST(ToolbarCheats_SimDNA, 0x7713c8)
{
    Execute<cSimDNACheat>(
        ctx, 0x7713c8, 600, {"CreateTextNotification", "GetDNA", "GetGene", "IsAvailable", "the neighbor after", "thrown"},
        [](drawfx::Cells &cells, Rng &rng) {
            BuildPeople(cells, rng);
            BuildGenes(cells, rng);
            gP.bridge.Reset<kBridge>(23);
            gP.genetics.Reset<kGenetics>(24);
            gP.genetics.On(4, [](Fake &, const uint32_t *a) {
                Note("whose", uint32_t(uint16_t(a[0])));
                const uint32_t i = uint16_t(a[0]) % (kMany + 1);
                if (i == kMany) return 0u;
                ++gP.dnas[i].refs;
                GiveOut(a[1], gP.dnas[i]);
                return 1u;
            });
            W().globals.Returns(15, Chance(rng, 97) ? &gP.bridge : nullptr);
            W().globals.Returns(27, Chance(rng, 97) ? &gP.genetics : nullptr);
            if (Chance(rng, 3)) W().globals.Returns(26, 0u);
            if (Chance(rng, 3)) W().globals.Returns(10, 0u);
            if (Chance(rng, 3)) W().uiServices.Returns(3, 0u);
            if (Chance(rng, 3)) W().services[0x7a3e566d] = nullptr, cells.Set(kGlobalsCell, 0u);
            std::string line = "simDNA";
            const unsigned words = Chance(rng, 95) ? 1 + rng() % 2 : rng() % 4;
            if (words >= 1) line += std::string(" ") + Pick(rng, kNames);
            for (unsigned i = 1; i < words; ++i) {
                static const char *const kWhere[] = {"true", "false", "False", "off", "FALSE"};
                line += std::string(" ") + Pick(rng, kWhere);
            }
            return line;
        });
}

// ---- simOutfit ----

namespace {

// What the command tells. A sentence is one of the errors in the command's own words: its being there and its number count.
void NoteTold(const char *label, const char *text)
{
    const std::string told = text;
    if (told.empty() || told.back() != '.') return NoteText(label, text);
    std::string digits;
    for (const char c : told)
        if (c == '-' || (c >= '0' && c <= '9')) digits += c;
    NoteText(label, ("a sentence " + digits).c_str());
}

void __cdecl StandDescribe(nTSCASCore::cITSSimOutfitData *outfit, uint32_t parts, uint32_t categories, cIGZString *out)
{
    Note("DescribeOutfitParts", {Ptr(outfit), parts, categories});
    char text[80];
    std::snprintf(text, sizeof text, "outfit %u wears %x in %x", reinterpret_cast<Fake *>(outfit)->id, parts, categories);
    *static_cast<cRZString *>(out) = text;
}
uint32_t __cdecl StandLotGroup()
{
    Note("CurrentLotGroup", 0u);
    return gP.lotGroup;
}
ifaces::cITSPerson *__cdecl StandPersonOnLot(int32_t neighborId)
{
    Note("FindPersonOnLot", uint32_t(neighborId));
    for (unsigned i = 0; i < kMany; ++i)
        if (kNeighborIds[i] == neighborId) return reinterpret_cast<ifaces::cITSPerson *>(&gP.persons[i]);
    return nullptr;
}
bool __cdecl StandLoadOutfit(gscflags::cIPersonOverlayView *person, void **out)
{
    Note("LoadSimOutfit", Ptr(person));
    if (!gP.hasOutfit) return false;
    ++gP.outfits[0].refs;
    *out = &gP.outfits[0];
    return true;
}
// The file: a fake whose last reference deletes the block.
void *__fastcall StandStream(void *self, void *, const char *path, uint32_t binary, uint32_t order, uint32_t autoFlush,
                             uint32_t append)
{
    NoteText("a file", path);
    Note("its arguments", {binary & 0xff, order, autoFlush & 0xff, append & 0xff});
    gP.stream.Embed(self);
    return self;
}

struct OutfitStands {
    shape::StandIn describe{0x74cb2f, &nTSUICAS::DescribeOutfitParts, &StandDescribe};
    shape::StandIn lotGroup{0x54a380, &nTSUICAS::CurrentLotGroup, &StandLotGroup};
    shape::StandIn person{0x54a160, &FindPersonOnLot, &StandPersonOnLot};
    shape::StandIn load{0x54ac80, &gscflags::LoadSimOutfit, &StandLoadOutfit};
    shape::CodePatch gameStream{0x1b4e80u, shape::CodeOf(&StandStream)};
    shape::CodePatch ourStream{const_cast<uint8_t *>(&cRZOFStream_ConstructorFromChars), shape::CodeOf(&StandStream)};
};

void BuildOutfits(drawfx::Cells &cells, Rng &rng)
{
    static const uint32_t kMasks[] = {0, 1, 2, 3, 8};
    for (unsigned i = 0; i < kMany; ++i) {
        gP.outfits[i].Reset<kOutfit>(80 + i);
        gP.outfits[i].Returns(22, Pick(rng, kMasks));
        gP.outfits[i].Returns(23, Pick(rng, kMasks));
    }
    gP.hasOutfit = Chance(rng, 95);
    gP.lotGroup = 0x7e000000u + rng() % 3;
    gP.keyCount = Chance(rng, 20) ? 0 : rng() % 7;
    gP.persist.Reset<kPersist>(25);
    gP.persist.On(36, [](Fake &self, const uint32_t *a) {
        auto &keys = *At<clothing::KeyVector>(a[0]);
        Note("keys before", uint32_t(keys.size()));
        const uint32_t later = 5 * self.value[0]++; // other outfits each time: nothing of a list may stay
        for (unsigned i = 0; i < gP.keyCount; ++i)
            keys.push_back({i % 5 == 4 ? 0x1234u : a[2], a[1], (i * 7 + 2) % 5 + 1 + later, i % 3 == 2 ? 0u : kWorkOutfit});
        return 0u;
    });
    gP.persist.On(5, [](Fake &, const uint32_t *a) {
        const uint32_t instance = At<const uint32_t>(a[0])[2];
        if (instance == 0 || instance > 4) return 0u;
        ++gP.outfits[instance].refs;
        GiveOut(a[2], gP.outfits[instance]);
        return 1u;
    });
    gP.cas.Reset<kCAS>(26);
    gP.bridge.Reset<kBridge>(23);
    gP.bridge.Returns(9, Chance(rng, 80) ? &gP.persons[rng() % kMany] : nullptr);
    gP.definitions.Reset<kDefinitions>(27);
    gP.definitions.On(14, [](Fake &, const uint32_t *a) {
        const uint32_t i = a[0] - 0x00d10000u;
        return i < 2 * kMany ? drawfx::P(&gP.selectors[i]) : 0u;
    });
    gP.stream.Reset<kStream>(28);
    gP.stream.refs = 0;
    gP.stream.On(2, [](Fake &self, const uint32_t *) {
        if (--self.refs == 0) ::operator delete(self.owner);
        return uint32_t(self.refs);
    });
    gP.stream.On(14, [](Fake &, const uint32_t *a) {
        NoteTold("written", At<const char>(a[0]));
        return 1u;
    });
    W().notifications.On(3, [](Fake &, const uint32_t *a) {
        Note("a notification", {a[0], a[2], a[3]});
        NoteTold("told", At<const cIGZString>(a[1])->ToChar());
        return 1u;
    });
    W().globals.Returns(24, &gP.definitions);
    W().globals.Returns(15, Chance(rng, 95) ? &gP.bridge : nullptr);
    // Getters, and what the notes of a text stand for.
    W().unread.insert(W().unread.end(), {{&kFileRef, 11}, {&kDefinition, 67}, {&kOutfit, 22}, {&kOutfit, 23}, {&kBridge, 9},
                                         {&kStream, 14}, {&kNotifications, 3}});
    if (Chance(rng, 3)) W().uiServices.Returns(3, 0u);
    cells.Set(kPersistCell, &gP.persist);
    cells.Set(kCASCell, &gP.cas);
}

// Options of the command in any order, most of them right.
std::string OutfitLine(Rng &rng)
{
    static const char *const kWho[] = {" -name Bella", " -name bella", " -name Don", " -name Nobody", " -nid 3", " -nid 300",
                                       " -nid -20", " -nid 0", " -nid 99", " -name Don -nid 4", ""};
    static const char *const kWhat[] = {" -work", " -work 1", " -work 3", " -work 9", " -work 0", " -overlay 5 true",
                                        " -overlay 0x1f false", " -overlay 0 on", "", "", "", "", ""};
    static const char *const kCategories[] = {" -category Casual", " -category Casual2", " -category Swim", " -category Outerwear",
                                              " -category All", " -category Current", " -category Current",
                                              " -category NakedOverlay", " -category Nothing", "", "", ""};
    static const char *const kPartOptions[] = {" -part Hair", " -part Body", " -part BrushSpitzTail", " -part Nose", "", "", ""};
    std::string options[] = {Pick(rng, kWho), Pick(rng, kWhat), Pick(rng, kCategories), Pick(rng, kPartOptions),
                             Chance(rng, 25) ? " -output C:\\outfits.txt" : ""};
    std::shuffle(std::begin(options), std::end(options), rng);
    std::string line = "simOutfit";
    for (const std::string &option : options) line += option;
    if (Chance(rng, 2)) line += " more";
    return line;
}

} // namespace

DIFF_TEST(ToolbarCheats_SimOutfit, 0x771798)
{
    const OutfitStands stands;
    Execute<cSimOutfitCheat>(
        ctx, 0x771798, 2500,
        {"told", "DescribeOutfitParts", "ApplySpecialOutfit", "ListKeys", "GetResource", "a file", "Flush",
         "written", "FindPersonOnLot", "LoadSimOutfit", "thrown"},
        [](drawfx::Cells &cells, Rng &rng) {
            BuildPeople(cells, rng);
            BuildOutfits(cells, rng);
            std::string lines = OutfitLine(rng);
            for (unsigned more = rng() % 3; more > 0; --more) lines += "\n" + OutfitLine(rng);
            return lines;
        });
}

// Both read our option spec: the help is made from the same patterns and texts.
DIFF_TEST(ToolbarCheats_SimOutfitTexts, 0x76ed60)
{
    const auto getName = ctx.Original<const char *(__thiscall *)(void *)>(0x77202a);
    const auto getHelp = ctx.Original<const char *(__thiscall *)(void *, uint32_t)>(0x76ed60);
    Compare(
        ctx, "SimOutfitTexts", 1, {"the name", "the help"}, [](drawfx::Cells &, Rng &) {},
        [&] {
            cSimOutfitCheat cheat;
            NoteText("the name", getName(&cheat));
            for (uint32_t level = 0; level < 4; ++level) NoteText("the help", getHelp(&cheat, level));
        },
        [&] {
            cSimOutfitCheat cheat;
            nGZCommandParser::cICommand *const command = &cheat;
            NoteText("the name", command->GetName());
            for (uint32_t level = 0; level < 4; ++level) NoteText("the help", command->GetHelp(level));
        });
}

// ---- the queries ----

DIFF_TEST(ToolbarCheats_FindPersonByName, 0x549fe0)
{
    static const char *name;
    const auto original = ctx.Original<cITSPerson *(__cdecl *)(const char *)>(0x549fe0);
    const auto run = [](cITSPerson *(__cdecl *find)(const char *)) { Note("found", Ptr(find(name))); };
    Compare(
        ctx, "FindPersonByName", 300, {"CopyCatalogName"},
        [](drawfx::Cells &cells, Rng &rng) {
            BuildPeople(cells, rng);
            name = Pick(rng, kNames);
            for (const void *&face : gP.personFaces)
                if (Chance(rng, 10)) face = nullptr;
            if (Chance(rng, 5)) W().globals.Returns(26, 0u);
            if (Chance(rng, 5)) W().services[0x7a3e566d] = nullptr, cells.Set(kGlobalsCell, 0u);
        },
        [&] { run(original); }, [&] { run(&toolbarcheats::FindPersonByName); });
}

DIFF_TEST(ToolbarCheats_GetPersonName, 0x54a670)
{
    static uint32_t which;
    const auto original = ctx.Original<bool(__cdecl *)(cITSPerson *, cIGZString *)>(0x54a670);
    const auto run = [](bool(__cdecl *get)(cITSPerson *, cIGZString *)) {
        cRZString name("before");
        auto *const person = which == kMany ? nullptr : reinterpret_cast<cITSPerson *>(&gP.persons[which]);
        Note("got", uint32_t(get(person, &name)));
        NoteText("the name", name.ToChar());
    };
    Compare(
        ctx, "GetPersonName", 100, {"CopyCatalogName"},
        [](drawfx::Cells &cells, Rng &rng) {
            BuildPeople(cells, rng);
            which = rng() % (kMany + 1);
            if (Chance(rng, 10)) gP.bodies[which % kMany].Returns(61, 0u);
        },
        [&] { run(original); }, [&] { run(&toolbarcheats::GetPersonName); });
}

DIFF_TEST(ToolbarCheats_IsWorkOutfitKey, 0x54d830)
{
    const auto original = ctx.Original<bool(__cdecl *)(const Key *)>(0x54d830);
    uint32_t work = 0;
    for (const uint32_t type : {kOutfitType, kOutfitType + 1, 0u}) {
        for (const uint32_t resource : {kWorkOutfit, kWorkOutfit - 1, 0u}) {
            const Key key{type, 0x7f000001, 5, resource};
            const bool theirs = original(&key), ours = toolbarcheats::IsWorkOutfitKey(&key);
            ++ctx.cases;
            work += theirs;
            if (theirs != ours) ctx.Fail("%08x %08x: original %d, ours %d", type, resource, theirs, ours);
        }
    }
    fuzz::RequireOccurred(ctx, "a work outfit", work);
}
