// The user interface's cheats (ToolbarCheats.h) that tell about a Sim: its genes and its outfits. Built for size, as the
// original is.
#include "cas/cTSCASSystem.h"
#include "cas/cTSHairToneEntry.h"
#include "cas/cTSSkinBase.h"
#include "cas/cTSSkinToneEntry.h"
#include "misc/HexParse.h"
#include "rz/RZFileStreams.h"
#include "rz/StringKeyParser.h" // ParseNumber
#include "simantics/GscObjectFlags.h"
#include "simantics/cEdithObjectModule.h"
#include "std/StdInstances.h" // NameValueEntry
#include "ts/PersonOnLot.h"
#include "ts/cTSGeneticsManager.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSNeighborManager.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectFolder.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ts/cTSSimDNA.h"
#include "ui/ClothingDialogShared.h" // the services
#include "ui/ToolbarCheats.h"
#include "ui/ToolbarCheatsInternal.h"
#include "ui/cTSUIBridge.h"
#include "ui/cTSUICASComponent.h" // CurrentLotGroup, DescribeOutfitParts

#include <cstring>
#include <vector>

using nGZCommandParser::cError;
using nGZCommandParser::cIArguments;
using namespace toolbarcheats;

// ---- simDNA ---------------------------------------------------------------------------------------------------------

namespace {

using nTSCASCore::SkinKey;
using nTSCASCore::SkinPtrVector;

// Whether the game itself brought this part of the catalog: those have a name that says something.
bool IsGamesOwn(nTSCASCore::cITSSkinEntryBase *entry) { return clothing::IsZeroKey(*entry->GetCreator()); }

// One allele of a gene: its text, with the name of what it stands for behind it when that is known.
class Allele {
public:
    explicit Allele(cIGZString *text) : mText(text->ToChar()) {}
    const char *Text() const { return mText.ToChar(); }
    void AddName(const char *name)
    {
        cRZString named;
        named.Sprintf("%s (%s)", mText.ToChar(), name);
        mText = named.ToChar();
    }
    // Adds the name when the allele is this key's text.
    void NameIfKey(const char *key, const char *name)
    {
        if (_stricmp(key, mText.ToChar()) == 0) AddName(name);
    }

private:
    cRZString mText;
};

void NameEyeColors(Allele *alleles, uint32_t count)
{
    constexpr uint8_t kAnyone = 0xff, kAnySpecies = 0xf;
    constexpr uint16_t kAnyCategory = 0xffff;
    SkinPtrVector found;
    for (uint32_t i = 0; i < count; ++i) {
        SkinKey family;
        hexparse::ParseGuidText(&family, alleles[i].Text());
        clothing::SkinCatalog()->FindOverlayProps(&found, kAnyone, kAnyone, kAnySpecies, nullptr, nullptr, &family,
                                                  kAnyCategory);
        if (found.empty()) continue;
        auto *const color = As<nTSCASCore::cITSSkinEntryBase>(found.front());
        if (IsGamesOwn(color)) alleles[i].AddName(color->GetName());
    }
}

// Hair and skin tones: the alleles are the keys of their families.
template <class Tone> void NameTones(const SkinPtrVector &tones, Allele *alleles, uint32_t count)
{
    for (void *const entry : tones) {
        auto *const tone = As<Tone>(entry);
        if (!IsGamesOwn(tone->GetSkinEntryBase())) continue;
        GZServiceString family;
        nTSCASCore::SkinKeyToText(tone->GetFamily(), &family);
        const cRZString name(tone->GetSkinEntryBase()->GetName());
        for (uint32_t i = 0; i < count; ++i) alleles[i].NameIfKey(family.c_str(), name.ToChar());
    }
}

void AppendAlleles(cRZString *text, const char *title, const Allele *pair)
{
    *text += title;
    *text += pair[0].Text();
    *text += "\n";
    *text += pair[1].Text();
    *text += "\n";
}

} // namespace

void __cdecl toolbarcheats::DescribeDNA(cRZString *text, nTSGenetics::cITSSimDNA *dna)
{
    using namespace nTSGenetics;
    constexpr uint8_t kAnyone = 0xff;
    constexpr uint32_t kAnyFlags = 0xffffffff;
    if (!dna) return;
    const GenePair eyeColor(dna, kEyeColorGene);
    const GenePair hairTone(dna, kHairToneGene);
    const GenePair skinTone(dna, kSkinToneGene);
    const GenePair skinToneRange(dna, kSkinToneRangeGene);
    const GenePair face(dna, kFacialFeaturesGene);

    Allele eyes[] = {Allele(eyeColor.First()), Allele(eyeColor.Second())};
    NameEyeColors(eyes, 2);

    Allele hair[] = {Allele(hairTone.First()), Allele(hairTone.Second())};
    SkinPtrVector hairTones;
    clothing::SkinCatalog()->FindType3(&hairTones, kAnyone, kAnyone, kAnyone, kAnyFlags, nullptr);
    NameTones<nTSCASCore::cITSHairToneEntry>(hairTones, hair, 2);

    // The skin tone's pair, then its range's.
    Allele skin[] = {Allele(skinTone.First()), Allele(skinTone.Second()), Allele(skinToneRange.First()),
                     Allele(skinToneRange.Second())};
    SkinPtrVector skinTones;
    clothing::SkinCatalog()->FindType2(&skinTones, kAnyone, kAnyone, kAnyone, kAnyFlags, nullptr);
    NameTones<nTSCASCore::cITSSkinToneEntry>(skinTones, skin, 4);

    AppendAlleles(text, "== EyeColor: ==\n", eyes);
    AppendAlleles(text, "== HairColor: ==\n", hair);
    AppendAlleles(text, "== Expressed SkinTone: ==\n", skin);
    AppendAlleles(text, "== SkinTone Range: ==\n", skin + 2);
    *text += "== Dominant Facial Regions: ==\n";
    *text += face.First()->ToChar();
    *text += "\n";
}

namespace {

// The neighbour ids of the lot's Sims of this name that are not leaving it.
void ListSimsOnLot(const cRZString &name, std::vector<int16_t> &ids)
{
    const auto *const persons = As<cIEdithObjectModule>(TSGlobals()->GetObjectTable())->GetPersons();
    for (auto *const *entry = persons->mBegin; entry != persons->mEnd; ++entry) {
        auto *const person = As<cITSPerson>(*entry);
        cRZString personName;
        person->GetSimObject()->GetObjectInfo()->CopyCatalogName(&personName);
        if (person->GetSimObject()->IsAvailable() && personName.IsEqual(name, false))
            ids.push_back(static_cast<int16_t>(person->GetSimRow()));
    }
}

void ListNeighbors(const cRZString &name, std::vector<int16_t> &ids)
{
    auto *const neighbors = As<cITSNeighborManager>(TSGlobals()->GetNeighborManager());
    for (int16_t id = neighbors->NextNeighborId(0, 1); id != 0; id = neighbors->NextNeighborId(id, 1)) {
        auto *const neighbor = static_cast<cITSNeighbor *>(neighbors->GetNeighbor(id, 1));
        if (!neighbor) continue;
        cRZString neighborName;
        static_cast<cITSObjectSelector *>(neighbor->GetPersonData())->CopyCatalogName(&neighborName);
        if (neighborName.IsEqual(name, false)) ids.push_back(id);
    }
}

} // namespace

void cSimDNACheat::Execute(cIArguments *args)
{
    if (args->Count() <= 1) return;
    const UIServices services;
    cITSUINotificationService *const notifications = services.Notifications();
    // DEVIATION(prose): 0x771779 the game's own sentence is another one.
    if (!notifications) throw cError("there is nothing to show the text with\n");
    cITSGlobals *const globals = TSGlobals();
    if (!globals || !globals->GetUIBridge() || !globals->GetGeneticsManager() || !globals->GetObjectTable() ||
        !globals->GetNeighborManager()) {
        // DEVIATION(prose): 0x771772 the game's own sentence is another one.
        throw cError("the game has not started yet\n");
    }
    const cRZString name(args->Argument(1));
    const bool onLot = args->Count() <= 2 || _stricmp(args->Argument(2), "false") != 0;
    std::vector<int16_t> ids;
    if (onLot)
        ListSimsOnLot(name, ids);
    else
        ListNeighbors(name, ids);

    auto *const genetics = static_cast<nTSGenetics::cITSGeneticsManager *>(globals->GetGeneticsManager());
    auto *const neighbors = As<cITSNeighborManager>(globals->GetNeighborManager());
    for (const int16_t id : ids) {
        auto *const neighbor = static_cast<cITSNeighbor *>(neighbors->GetNeighbor(id, 1));
        void *const personData = neighbor ? neighbor->GetPersonData() : nullptr;
        cRZAutoRefCount<nTSGenetics::cITSSimDNA> dna;
        genetics->GetDNA(id, dna.AsOut());
        cRZString text("==== ");
        text += name.ToChar();
        text += " DNA ====\n";
        DescribeDNA(&text, dna.Get());
        notifications->CreateTextNotification(1, &text, personData, 0);
    }
}

const char *cSimDNACheat::GetName() { return "simDNA"; }

// DEVIATION(prose): 0x76ed53 the game's own text is another one.
const char *cSimDNACheat::GetDescription()
{
    return "<sim first name> [on|off onlyInCurrentLot] shows the genes of the sims of this name; the last word, true "
           "when it is left out, picks those on the lot or everyone in the neighborhood";
}

// ---- simOutfit ------------------------------------------------------------------------------------------------------

namespace {

constexpr uint32_t kAllCategoryBits = 0x1fff;
constexpr uint32_t kWorkOutfitResource = 0xb0858c5f; // the last part of a work outfit's key

const NameValueEntry kCategoryNames[] = {
    {"Casual", 0},        {"Casual1", 0},    {"Casual2", 1},
    {"Casual3", 2},       {"Swim", 3},       {"Sleep", 4},
    {"Formal", 5},        {"Underwear", 6},  {"Naked", 7},
    {"Maternity", 8},     {"Gym", 9},        {"TryOn", 10},
    {"NakedOverlay", 11}, {"Outerwear", 12}, {"Current", static_cast<uint32_t>(-1)},
    {"All", static_cast<uint32_t>(-2)},      {nullptr, 0}};

const NameValueEntry kPartNames[] = {{"Hair", nTSCASCore::kPartHair},
                                     {"Face", nTSCASCore::kPartFace},
                                     {"Top", nTSCASCore::kPartTop},
                                     {"Body", nTSCASCore::kPartBody},
                                     {"Bottom", nTSCASCore::kPartBottom},
                                     {"Accessory", nTSCASCore::kPartAccessory},
                                     {"TailLong", nTSCASCore::kPartTailLong},
                                     {"EarsUp", nTSCASCore::kPartEarsUp},
                                     {"TailShort", nTSCASCore::kPartTailShort},
                                     {"EarsDown", nTSCASCore::kPartEarsDown},
                                     {"BrushTailLong", nTSCASCore::kPartBrushTailLong},
                                     {"BrushTailShort", nTSCASCore::kPartBrushTailShort},
                                     {"SpitzTail", nTSCASCore::kPartSpitzTail},
                                     {"BrushSpitzTail", nTSCASCore::kPartBrushSpitzTail},
                                     {nullptr, 0}};

// What the outfit wears of these parts in these categories.
cRZString DescriptionOf(nTSCASCore::cITSSimOutfitData *outfit, uint32_t parts, uint32_t categories)
{
    cRZString text;
    nTSUICAS::DescribeOutfitParts(outfit, parts, categories, &text);
    return text;
}

// Two masks of ages or genders; an outfit's 0 is anyone.
bool Suits(uint32_t outfitMask, uint32_t personMask) { return outfitMask == 0 || (outfitMask & personMask) != 0; }

cITSObjectSelector *DefinitionOf(cITSPerson *person) { return person->GetSimObject()->GetObjectInfo(); }

} // namespace

cSimOutfitCheat::cSimOutfitCheat() : mSpec(true)
{
    // DEVIATION(prose): 0x76e8f2 the game's own description and help texts are other ones.
    mSpec.Define(
        "tells what the outfits of a Sim are made of",
        ":category", kCategoryNames,
        ":part", kPartNames,
        "-name <string>", &mName, "the Sim's name; without it and without -nid, the selected Sim is taken",
        "-nid <int>", &mNeighborId, "the Sim's neighbor ID; -name is then of no use",
        "-work^ [<id:int>]", kWork, &mWorkId, "one of the lot's work outfits by its ID; without an ID, lists them",
        "-category <category>", &mCategory, "only the clothes of this category",
        "-part <part>", &mParts, "only this part of the clothes",
        "-overlay^ <binID:string> <on:bool>", kOverlay, &mOverlay, &mOverlayOn,
        "puts the special outfit with this instance ID on the Sim, or takes it off",
        "-output <filePath:string>", &mOutput, "writes the text to this file; without it, notifications show it",
        nullptr);
}

cSimOutfitCheat::~cSimOutfitCheat() noexcept = default;

const char *cSimOutfitCheat::GetName() { return "simOutfit"; }
const char *cSimOutfitCheat::GetHelp(uint32_t mode) { return mSpec.Help(GetName(), mode); }

void cSimOutfitCheat::Execute(cIArguments *args)
{
    Reset();
    mSpec.Parse(args, static_cast<nGZCommandParser::cIBaseParser *>(mParser));
    if (!mOutput.empty()) mStream = new cRZOFStream(mOutput.c_str(), 0, 0, 0, 0);
    if (mSpec.Has(kWork)) {
        if (OutfitId() == 0)
            ListWorkOutfits();
        else
            PrintWorkOutfit();
    } else if (mSpec.Has(kOverlay)) {
        ApplyOverlay();
    } else {
        PrintOutfits();
    }
    if (mStream) mStream->Flush();
    Reset();
}

void cSimOutfitCheat::Reset()
{
    mName.clear();
    mOutput.clear();
    mWorkIds.clear();
    mOverlay.clear();
    mNeighborId = 0;
    mWorkId = 0;
    mCategory = kAllCategories;
    mParts = kAllParts;
    mOverlayOn = true;
    mOutfit = nullptr;
    mPerson = nullptr;
    mStream = nullptr;
}

uint32_t cSimOutfitCheat::OutfitId() const
{
    return mSpec.Has(kOverlay) ? StringKeyParser::ParseNumber(mOverlay.c_str()) : static_cast<uint32_t>(mWorkId);
}

uint32_t cSimOutfitCheat::Categories() const
{
    constexpr uint32_t kOutfitCategoryData = 8; // person data
    if (mCategory == kAllCategories) return kAllCategoryBits;
    if (mCategory != kCurrentCategory) return 1u << mCategory;
    // What is worn now: a work outfit has all its clothes in one category.
    if (mSpec.Has(kWork)) return nTSCASCore::kCategoryTryOn;
    if (!mPerson) return kAllCategoryBits;
    return OutfitCategoryOfIndex(static_cast<uint32_t>(static_cast<int16_t>(mPerson->GetPersonData(kOutfitCategoryData, 1))));
}

void cSimOutfitCheat::ResolvePerson()
{
    if (mNeighborId != 0)
        mPerson = As<cITSPerson>(FindPersonOnLot(mNeighborId));
    else if (!mName.empty())
        mPerson = FindPersonByName(mName.c_str());
    else if (auto *const bridge = static_cast<cITSUIBridge *>(TSGlobals()->GetUIBridge()))
        mPerson = bridge->GetSelectedPerson();
    // DEVIATION(prose): 0x771e8d the game's own sentence is another one.
    if (!mPerson) throw cError("there is no such Sim on the lot\n");
    if (mName.empty()) {
        cRZString name;
        GetPersonName(mPerson.Get(), &name);
        mName = name.ToChar();
    }
    mNeighborId = static_cast<int16_t>(mPerson->GetSimRow());
    if (!gscflags::LoadSimOutfit(As<gscflags::cIPersonOverlayView>(mPerson.Get()), mOutfit.AsPPVoid())) {
        // DEVIATION(prose): 0x771e69 the game's own sentence is another one.
        throw cError("this Sim has no outfit data\n");
    }
}

void cSimOutfitCheat::LoadWorkOutfits()
{
    cITSPersistSystem *const persist = clothing::PersistSystem();
    const uint32_t group = nTSUICAS::CurrentLotGroup();
    if (OutfitId() != 0) {
        const cGZPersistResourceKey key{clothing::kOutfitTypeId, group, OutfitId(), kWorkOutfitResource};
        persist->GetResource(&key.type, clothing::kOutfitIid, mOutfit.AsPPVoid(), 0, 0);
        return;
    }
    clothing::KeyVector keys;
    persist->ListKeys(&keys, group, clothing::kOutfitTypeId);
    for (const cGZPersistResourceKey &key : keys) {
        if (IsWorkOutfitKey(&key)) mWorkIds.insert(key.instance);
    }
}

void cSimOutfitCheat::Print(const cRZString &text)
{
    if (mStream) {
        mStream->SetRZCharStr(text.ToChar());
        return;
    }
    const UIServices services;
    cITSUINotificationService *const notifications = services.Notifications();
    // DEVIATION(prose): 0x772c0e the game's own sentence is another one.
    if (!notifications) throw cError("there is nothing to show the text with\n");
    notifications->CreateTextNotification(1, &text, mPerson ? DefinitionOf(mPerson.Get()) : nullptr, 0);
}

void cSimOutfitCheat::ApplyOverlay()
{
    constexpr uint32_t kOverlayType = 0x6c4f359d, kOverlayGroup = 0x4f184aa9; // a collection of outfit parts
    ResolvePerson();
    const SkinKey key{kOverlayType, kOverlayGroup, OutfitId(), 0};
    const auto person = static_cast<uint32_t>(DefinitionOf(mPerson.Get())->GetGUID());
    clothing::CASSystem()->ApplySpecialOutfit(&key, person, mOverlayOn);
}

void cSimOutfitCheat::ListWorkOutfits()
{
    LoadWorkOutfits();
    cRZString text;
    if (mWorkIds.empty()) {
        // DEVIATION(prose): 0x772f41 the game's own sentence is another one.
        text = "This lot keeps no work outfits.";
    } else {
        text.Sprintf("Work outfit IDs (%u):", static_cast<uint32_t>(mWorkIds.size()));
        for (const uint32_t id : mWorkIds) {
            cRZString line;
            line.Sprintf("\n%u", id);
            text += line.ToChar();
        }
    }
    Print(text);
}

void cSimOutfitCheat::PrintWorkOutfit()
{
    LoadWorkOutfits();
    cRZString text;
    if (mOutfit) {
        text.Sprintf("--- Work outfit %u ---\n%s", OutfitId(), DescriptionOf(mOutfit.Get(), mParts, Categories()).ToChar());
    } else {
        // DEVIATION(prose): 0x7730cc the game's own sentence is another one.
        text.Sprintf("This lot keeps no work outfit %d.", OutfitId());
    }
    Print(text);
}

void cSimOutfitCheat::PrintOutfits()
{
    constexpr uint32_t kDefinitionLowData = 0x77, kDefinitionHighData = 0x78; // person data
    ResolvePerson();
    cITSPersistSystem *const persist = clothing::PersistSystem();
    const auto dressedAsLow = static_cast<uint16_t>(mPerson->GetPersonData(kDefinitionLowData, 1));
    const uint32_t dressedAs = dressedAsLow | mPerson->GetPersonData(kDefinitionHighData, 1) << 16;
    const uint32_t categories = Categories();

    // A Sim dressed as another definition wears one of that one's outfits. Which one is not known, so every outfit that
    // suits the Sim is told.
    cITSObjectSelector *other = nullptr;
    if (dressedAs != static_cast<uint32_t>(DefinitionOf(mPerson.Get())->GetGUID())) {
        auto *const definitions = As<cITSObjectFolder>(TSGlobals()->GetObjectDefTable());
        other = static_cast<cITSObjectSelector *>(definitions->FindObject(dressedAs));
    }
    if (other) {
        cRZString otherName;
        other->GetName(&otherName);
        clothing::KeyVector keys;
        persist->ListKeys(&keys, other->GetSourceFileRef()->GetGroup(), clothing::kOutfitTypeId);
        for (const cGZPersistResourceKey &key : keys) {
            cRZAutoRefCount<nTSCASCore::cITSSimOutfitData> outfit;
            if (!static_cast<uint8_t>(persist->GetResource(&key.type, clothing::kOutfitIid, outfit.AsPPVoid(), 0, 0))) continue;
            if (!Suits(outfit->GetAges(), mOutfit->GetAges()) || !Suits(outfit->GetGenders(), mOutfit->GetGenders())) continue;
            cRZString text;
            text.Sprintf("\n\n--- %s - POSSIBLE EXTERNAL OUTFIT (%s) ---\n%s", mName.c_str(), otherName.ToChar(),
                         DescriptionOf(outfit.Get(), mParts, categories).ToChar());
            Print(text);
        }
    }

    cRZString text;
    text.Sprintf("\n\n--- %s - outfit ---\n%s", mName.c_str(), DescriptionOf(mOutfit.Get(), mParts, categories).ToChar());
    Print(text);
}
