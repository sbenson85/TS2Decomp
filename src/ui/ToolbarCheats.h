#pragma once
// The cheat commands of the user interface: neighbourhoods, lots, Sims, the picture's effects and some switches.
// cTSMainToolbar::Start has the cheat console take them on; some only when the testing cheats are enabled. All keep
// cCheatCommand's fields and, but for the two with members, only slots 4 (Execute), 5 (GetName) and 10 (GetDescription)
// are theirs. A cheat that cannot do its work throws nGZCommandParser::cError. The classes are in the order they are
// registered in. RVAs are 1.18.0.187; docs/subsystems/ui-game/main-toolbar-and-tools.md.
#include "gz/cIGZOStream.h"
#include "gz/cRZAutoRefCount.h"
#include "ts/CheatOptionSpec.h"
#include "ts/cCheatCommand.h"
#include "ts/cTSStringSet.h"

#include <cstdint>
#include <set>
#include <string>

class cIGZString;
class cITSPerson;
class cITSProduct;
class cRZString;
struct cGZPersistResourceKey;
namespace nTSCASCore {
class cITSSimOutfitData;
} // namespace nTSCASCore
namespace nTSGenetics {
class cITSSimDNA;
} // namespace nTSGenetics

// `quit [<save>] [<interactive>]`: leaves the game. (0xc bytes, vtable 0xdfa598)
class cQuitCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x7711a9
    const char *GetName() override;                             // slot 5: 0x772018
    const char *GetDescription() override;                      // slot 10: 0x76ed47
};
static_assert(sizeof(cQuitCheat) == 0xc);

// `createNeighborhood <name> <terrain file> <type>`: a new neighbourhood on a terrain of SimCity 4. (0xc bytes, vtable
// 0xdf9b2c)
class cCreateNeighborhoodCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x76fbe3
    const char *GetName() override;                             // slot 5: 0x771fd0
    const char *GetDescription() override;                      // slot 10: 0x76ed03
};
static_assert(sizeof(cCreateNeighborhoodCheat) == 0xc);

// `deleteNeighborhood <name>`: not the one being played nor its main one. (0xc bytes, vtable 0xdf9dac)
class cDeleteNeighborhoodCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x770380
    const char *GetName() override;                             // slot 5: 0x771fdc
    const char *GetDescription() override;                      // slot 10: 0x76ed0f
};
static_assert(sizeof(cDeleteNeighborhoodCheat) == 0xc);

// `installNeighborhood <template> <name>`: a new neighbourhood made from another. (0xc bytes, vtable 0xdf9ed0)
class cInstallNeighborhoodCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x770abb
    const char *GetName() override;                             // slot 5: 0x771ffa
    const char *GetDescription() override;                      // slot 10: 0x76ed2d
};
static_assert(sizeof(cInstallNeighborhoodCheat) == 0xc);

// `changeNeighborhoodType <type>`: the kind of the neighbourhood being played. (0xc bytes, vtable 0xdf9ff4)
class cChangeNeighborhoodTypeCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x76f6f8
    const char *GetName() override;                             // slot 5: 0x771fc4
    const char *GetDescription() override;                      // slot 10: 0x76ecf7
};
static_assert(sizeof(cChangeNeighborhoodTypeCheat) == 0xc);

// `changeLotZoning <type>`: what kind of lot the one being played is. (0xc bytes, vtable 0xdfa308)
class cChangeLotZoningCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x76f3a3
    const char *GetName() override;                             // slot 5: 0x771fbe
    const char *GetDescription() override;                      // slot 10: 0x76ecf1
};
static_assert(sizeof(cChangeLotZoningCheat) == 0xc);

// `deleteAllCharacters`: all families and Sims of the neighbourhood, after a question. (0xc bytes, vtable 0xdfa838)
class cDeleteAllCharactersCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x770006
    const char *GetName() override;                             // slot 5: 0x771fd6
    const char *GetDescription() override;                      // slot 10: 0x76ed09
};
static_assert(sizeof(cDeleteAllCharactersCheat) == 0xc);

// `loadLot <lot> [<family>]`: goes to the lot; the family moves in. (0xc bytes, vtable 0xdfa4d0)
class cLoadLotCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x770e40
    const char *GetName() override;                             // slot 5: 0x77200c
    const char *GetDescription() override;                      // slot 10: 0x76ed41
};
static_assert(sizeof(cLoadLotCheat) == 0xc);

// `simDNA <name> [<on the lot only>]`: tells the genes of the Sims of that name. (0xc bytes, vtable 0xdfa8f4)
class cSimDNACheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x7713c8
    const char *GetName() override;                             // slot 5: 0x772024
    const char *GetDescription() override;                      // slot 10: 0x76ed53
};
static_assert(sizeof(cSimDNACheat) == 0xc);

// `simOutfit [options]` (0x108 bytes, vtable 0xdfa9dc): tells what a Sim's outfits are made of, lists the work outfits kept
// with the lot, puts a special outfit on or takes it off. The text goes to a file or into a notification.
class cSimOutfitCheat : public cCheatCommand {
public:
    cSimOutfitCheat();                                          // 0x76e8f2
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x771798
    const char *GetName() override;                             // slot 5: 0x77202a
    const char *GetHelp(uint32_t mode) override;                // slot 6: 0x76ed60 (folded with cOverlayCheat's)
    ~cSimOutfitCheat() noexcept override;                       // slot 9: 0x76eb66 (0x76eabf)

private:
    enum Option : int { kWork = 0, kOverlay = 1 }; // the bits of the options seen
    static constexpr int32_t kCurrentCategory = -1;
    static constexpr int32_t kAllCategories = -2;
    static constexpr uint32_t kAllParts = 0x3fff;

    void Reset();                // 0x76ec41: as after the constructor
    uint32_t OutfitId() const;   // 0x771d34: the outfit named by -overlay or -work, 0 for none
    uint32_t Categories() const; // 0x771ce8: -category as nTSCASCore's bits
    void ResolvePerson();        // 0x771d5a: the Sim named by the options, or the selected one, and its outfit; throws
    void LoadWorkOutfits();      // 0x771eac: the lot's outfit OutfitId() into mOutfit, or the ids of all of them
    void Print(const cRZString &text); // 0x772b81
    void ApplyOverlay();         // 0x76ebb1
    void ListWorkOutfits();      // 0x772f41
    void PrintWorkOutfit();      // 0x77303b
    void PrintOutfits();         // 0x772c2d

    CheatOptionSpec mSpec;                                  // +0xc
    std::string mName;                                      // +0x98 -name, or the name of the Sim found
    std::string mOutput;                                    // +0xb0 -output: a file
    std::string mOverlay;                                   // +0xc8 -overlay: the outfit's id as text
    int32_t mNeighborId = 0;                                // +0xe0 -nid
    int32_t mWorkId = 0;                                    // +0xe4 -work
    int32_t mCategory = kAllCategories;                     // +0xe8 -category
    uint32_t mParts = kAllParts;                            // +0xec -part
    bool mOverlayOn = true;                                 // +0xf0 -overlay
    cRZAutoRefCount<nTSCASCore::cITSSimOutfitData> mOutfit; // +0xf4
    cRZAutoRefCount<cITSPerson> mPerson;                    // +0xf8
    cRZAutoRefCount<cIGZOStream> mStream;                   // +0xfc the file
    std::set<uint32_t> mWorkIds;                            // +0x100
};
static_assert(sizeof(cSimOutfitCheat) == 0x108);

// `aging <on|off>`. (0xc bytes, vtable 0xdfa74c)
class cAgingCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x76ed93
    const char *GetName() override;                             // slot 5: 0x771fa6
    const char *GetDescription() override;                      // slot 10: 0x76ecd9
};
static_assert(sizeof(cAgingCheat) == 0xc);

// `disablePuppyKittenAging <on|off>`. (0xc bytes, vtable 0xdfa7ac)
class cDisablePuppyKittenAgingCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x770490
    const char *GetName() override;                             // slot 5: 0x771fe2
    const char *GetDescription() override;                      // slot 10: 0x76ed15
};
static_assert(sizeof(cDisablePuppyKittenAgingCheat) == 0xc);

// `bloom <red> <green> <blue> <amount>`, each from 0 to 1. (0xc bytes, vtable 0xdfadd4)
class cBloomCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x76eec3
    const char *GetName() override;                             // slot 5: 0x771fac
    const char *GetDescription() override;                      // slot 10: 0x76ecdf
};
static_assert(sizeof(cBloomCheat) == 0xc);

// `vignette <x> <y> <amount>`: blurs the picture around the point, each from 0 to 1. (0xc bytes, vtable 0xdfaea8)
class cVignetteCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x771be8
    const char *GetName() override;                             // slot 5: 0x772042
    const char *GetDescription() override;                      // slot 10: 0x76ed8d
};
static_assert(sizeof(cVignetteCheat) == 0xc);

// `filmGrain <amount>`, from 0 to 1. (0xc bytes, vtable 0xdfafa8)
class cFilmGrainCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x770779
    const char *GetName() override;                             // slot 5: 0x771fee
    const char *GetDescription() override;                      // slot 10: 0x76ed21
};
static_assert(sizeof(cFilmGrainCheat) == 0xc);

// `letterBox <amount>`: black bars above and below, from 0 to 0.4. (0xc bytes, vtable 0xdfb048)
class cLetterboxCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x770dac
    const char *GetName() override;                             // slot 5: 0x772006
    const char *GetDescription() override;                      // slot 10: 0x76ed3b
};
static_assert(sizeof(cLetterboxCheat) == 0xc);

// `showHeadlines <on|off>`: the pictures above the Sims' heads, and the notifications. (0xc bytes, vtable 0xdfa648)
class cShowHeadlinesCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x7712ec
    const char *GetName() override;                             // slot 5: 0x77201e
    const char *GetDescription() override;                      // slot 10: 0x76ed4d
};
static_assert(sizeof(cShowHeadlinesCheat) == 0xc);

// `unlockCareerRewards`: every one, for the selected Sim. (0xc bytes, vtable 0xdfa6cc)
class cUnlockCareerRewardsCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x771b4b
    const char *GetName() override;                             // slot 5: 0x77203c
    const char *GetDescription() override;                      // slot 10: 0x76ed87
};
static_assert(sizeof(cUnlockCareerRewardsCheat) == 0xc);

// `integrationVersion` (0xc bytes, vtable 0xdfb124): the marker of the language integration, to the log. It has a help text
// and no description.
class cIntegrationVersionCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x770d2d
    const char *GetName() override;                             // slot 5: 0x772000
    const char *GetHelp(uint32_t mode) override;                // slot 6: 0x76ed33
};
static_assert(sizeof(cIntegrationVersionCheat) == 0xc);

// `textDebugging <true|false>` (0x14 bytes, vtable 0xdfb204): the texts of the objects' trees show where they come from. A
// help text and no description.
class cTextDebuggingCheat : public cCheatCommand {
public:
    cTextDebuggingCheat();                                      // 0x76ea77
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x771865
    const char *GetName() override;                             // slot 5: 0x772030
    const char *GetHelp(uint32_t mode) override;                // slot 6: 0x76ed79
    ~cTextDebuggingCheat() override;                            // slot 9: 0x76eb88

private:
    using StringSetRef = cRZAutoRefCount<cITSStringSet>;
    struct ByAddress {
        bool operator()(const StringSetRef &a, const StringSetRef &b) const { return a.Get() < b.Get(); }
    };

    void SwitchStringSets(uint32_t group, bool on); // 0x77310a

    std::set<StringSetRef, ByAddress> mStringSets; // +0xc the ones switched, held so that they stay loaded
};
static_assert(sizeof(cTextDebuggingCheat) == 0x14);

// `bugJarTimeDecay <on|off>`. (0xc bytes, vtable 0xdfb274)
class cBugJarTimeDecayCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x76eff4
    const char *GetName() override;                             // slot 5: 0x771fb2
    const char *GetDescription() override;                      // slot 10: 0x76ece5
};
static_assert(sizeof(cBugJarTimeDecayCheat) == 0xc);

// `installAllVacationNeighborhoods`: one of each vacation template. (0xc bytes, vtable 0xdfb2f4)
class cInstallAllVacationNeighborhoodCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x77080d
    const char *GetName() override;                             // slot 5: 0x771ff4
    const char *GetDescription() override;                      // slot 10: 0x76ed27
};
static_assert(sizeof(cInstallAllVacationNeighborhoodCheat) == 0xc);

// `dumpNPCCount`: how many there are of each type, to the log. (0xc bytes, vtable 0xdfb3b4)
class cDumpNPCCountCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x7705c0
    const char *GetName() override;                             // slot 5: 0x771fe8
    const char *GetDescription() override;                      // slot 10: 0x76ed1b
};
static_assert(sizeof(cDumpNPCCountCheat) == 0xc);

// `changeLotClassification <low|middle|high>`: the class of the lot being played, whatever it is worth. (0xc bytes,
// vtable 0xdfa14c)
class cChangeLotClassificationCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x76f127
    const char *GetName() override;                             // slot 5: 0x771fb8
    const char *GetDescription() override;                      // slot 10: 0x76eceb
};
static_assert(sizeof(cChangeLotClassificationCheat) == 0xc);

// `printLotClass`: shows the lot's class and its number. (0xc bytes, vtable 0xdfa1f8)
class cPrintLotClassCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x771012
    const char *GetName() override;                             // slot 5: 0x772012
    const char *GetDescription() override;                      // slot 10: 0x76eceb (folded, the same text)
};
static_assert(sizeof(cPrintLotClassCheat) == 0xc);

// `clearLotClassValue`: the lot's class is reckoned from its worth again. (0xc bytes, vtable 0xdfa294)
class cClearLotClassValueCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x76f99e
    const char *GetName() override;                             // slot 5: 0x771fca
    const char *GetDescription() override;                      // slot 10: 0x76ecfd
};
static_assert(sizeof(cClearLotClassValueCheat) == 0xc);

// `setQuarterTilePlacement <on|off>`. (0xc bytes, vtable 0xdf9aa8)
class cToggleQuarterTile : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x771a53
    const char *GetName() override;                             // slot 5: 0x772036
    const char *GetDescription() override;                      // slot 10: 0x76ed81
};
static_assert(sizeof(cToggleQuarterTile) == 0xc);

namespace toolbarcheats {

void __cdecl RegisterCheats(); // 0x7731f6

// 0x772048: adds what the eye colour, hair, skin and face genes hold to `text`, with the names of the game's own parts;
// nothing for null.
void __cdecl DescribeDNA(cRZString *text, nTSGenetics::cITSSimDNA *dna);

// 0x76ec20: `*value` brought between `low` and `high`.
void __cdecl Clamp(float *value, float low, float high);

// 0x778437: the selected Sim's token of the career reward this product sells is given (or used up). False when it sells
// none, or as MoveCareerRewardToken (ui/RewardProducts.h).
bool __cdecl MoveCareerRewardToken(cITSProduct *product, bool giveBack);

// 0x549fe0: the first Sim on the lot whose name (as in the catalog, whatever the case) this is, or null.
cITSPerson *__cdecl FindPersonByName(const char *name);
// 0x54a670: the Sim's name as in the catalog. False for null and for a Sim without one.
bool __cdecl GetPersonName(cITSPerson *person, cIGZString *name);
// 0x54d830: whether the key is that of a work outfit, which is kept with a lot.
bool __cdecl IsWorkOutfitKey(const cGZPersistResourceKey *key);

} // namespace toolbarcheats
