// The user interface's cheats (ToolbarCheats.h) that make, change and leave neighbourhoods. Built for size, as the original
// is.
#include "app/AppInit.h" // GetAppOptionText
#include "gz/cIGZCOM.h"
#include "rz/StaticGetters.h" // GZCOM
#include "rz/cRZFileName.h"
#include "ts/cTSFamily.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSNeighborManager.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSNeighborhoodManager.h"
#include "ts/cTSProductInfo.h"
#include "ui/NeighborhoodDialogParts.h"
#include "ui/ToolbarCheats.h"
#include "ui/ToolbarCheatsInternal.h"
#include "ui/cGZWinMsgBox.h"

#include <vector>

using nGZCommandParser::cError;
using nGZCommandParser::cIArguments;
using namespace toolbarcheats;

namespace {

using NewNeighborhood = cRZAutoRefCount<cITSNewNeighborhoodSpecification>;
using FamilyIdList = std::vector<int16_t, GZServiceAllocator<int16_t>>;

constexpr uint32_t kMakeNeighborhood = 0x6c968570; // a cITSNewNeighborhoodSpecification
constexpr uint32_t kGoToNeighborhood = 0xcbea26d7;
constexpr uint32_t kGoToLot = 0x2bea2063;
constexpr uint32_t kQuit = 0x4beb45bb;
constexpr uint32_t kDontSave = 2; // of the two GoTo messages

// The neighbourhood kinds as the cheats' words.
constexpr uint32_t kSuburb = 4;
constexpr uint32_t kAsia = 5, kMountains = 6, kTropics = 7;
struct KindWord {
    const char *word;
    uint32_t kind;
};

// The kind `text` names, or 0.
template <size_t kCount> uint32_t KindOf(const cRZString &text, const KindWord (&words)[kCount], bool caseSensitive)
{
    for (const KindWord &entry : words) {
        if (text.IsEqual(entry.word, caseSensitive)) return entry.kind;
    }
    return 0;
}

NewNeighborhood MakeSpecification()
{
    NewNeighborhood specification;
    GZCOM()->GetClassObject(cITSNewNeighborhoodSpecification::kClassId, cITSNewNeighborhoodSpecification::kIID,
                            specification.AsPPVoid());
    return specification;
}

void PostNewNeighborhood(const NewNeighborhood &specification)
{
    const Message message = toolbar::NewMessage(kMakeNeighborhood);
    message->SetIGZUnknown(specification.Get());
    Post(message);
}

// Has the neighbourhood view start again.
void ReloadNeighborhood(cITSNeighborhoodInfo *neighborhood)
{
    const Message message = toolbar::NewMessage(kGoToNeighborhood);
    message->SetData1(kDontSave);
    message->SetIGZUnknown(neighborhood);
    Post(message);
}

} // namespace

// ---- createNeighborhood, installNeighborhood, installAllVacationNeighborhoods ---------------------------------------

void cCreateNeighborhoodCheat::Execute(cIArguments *args)
{
    constexpr uint32_t kTerrainFolder = 0x6d9b87bc; // the option of the folder with SimCity 4's terrains
    if (args->PositionalCount() < 2) return;
    // ORIGINAL-BUG: the help calls the type optional, but this throws without it.
    const char *const *const words = args->PositionalExactly(3);
    const cRZString name(words[0]);
    cRZString terrain(words[1]);
    const cRZString type(words[2]);
    const cRZString noDescription;

    constexpr KindWord kTypes[] = {{"primary", nhood_ui::kMainNeighborhood}, {"university", nhood_ui::kUniversity},
                                   {"downtown", nhood_ui::kDowntown},        {"vacation_asia", kAsia},
                                   {"vacation_mountains", kMountains},       {"vacation_tropics", kTropics}};
    uint32_t kind = KindOf(type, kTypes, true);
    if (kind == 0) kind = kSuburb;
    if (kind != nhood_ui::kMainNeighborhood && GameState()->GetModeId() != kNeighborhoodMode) {
        // DEVIATION(prose): 0x76fd1a, 0x76fd58, 0x76fde5, 0x76ffe7 the game has a sentence of its own for each type.
        throw cError("this type of neighborhood is made from the main neighborhood's own view\n");
    }

    cRZFileName file;
    file.Init(&terrain);
    if (!file.Exists()) {
        cRZString path;
        appinit::GetAppOptionText(kTerrainFolder, &path, 1, 0, -1);
        terrain = path.Append(terrain)->ToChar();
    }

    const NewNeighborhood specification = MakeSpecification();
    specification->SetName(&name);
    specification->SetDescription(&noDescription);
    specification->SetTerrainFile(&terrain);
    const cRZString terrainType("Temperate");
    specification->SetTerrainType(&terrainType);
    specification->SetKind(kind);
    specification->SetCategory(cTSProductInfo::RunningProduct());
    PostNewNeighborhood(specification);
}

const char *cCreateNeighborhoodCheat::GetName() { return "createNeighborhood"; }

// DEVIATION(prose): 0x76ed03 the game's own text is another one.
const char *cCreateNeighborhoodCheat::GetDescription()
{
    return "<neighborhoodName> <path to sc4 terrain file> [university | downtown | suburb | vacation_asia| "
           "vacation_mountains| vacation_tropics|primary] makes a neighborhood on this terrain; every type but primary "
           "needs a main neighborhood to be open";
}

void cInstallNeighborhoodCheat::Execute(cIArguments *args)
{
    uint32_t count = 0;
    const char *const *const words = args->Positional(&count, 2, 2);
    RequireNeighborhoodMode();
    const cRZString templateName(words[0]);
    const cRZString name(words[1]);

    nhood_ui::NeighborhoodList all;
    cRZAutoRefCount<cITSNeighborhoodInfo> source;
    if (nhood_ui::NeighborhoodManager()->Filter(nhood_ui::AsServiceList(all), 0, -1)) {
        for (const auto &neighborhood : all) {
            if (!neighborhood->GetName()->IsEqual(templateName.ToChar(), false)) continue;
            source = neighborhood;
            break;
        }
    }
    // DEVIATION(prose): 0x770cf7 the game's own sentence is another one.
    if (!source) throw cError("there is no template neighborhood of this name\n");

    const uint32_t kind = source->GetKind();
    const cRZString description(*source->GetDescription());
    const NewNeighborhood specification = MakeSpecification();
    specification->SetName(&name);
    specification->SetDescription(&description);
    specification->SetTemplate(source.Get());
    specification->SetKind(kind);
    PostNewNeighborhood(specification);
}

const char *cInstallNeighborhoodCheat::GetName() { return "installNeighborhood"; }

// DEVIATION(prose): 0x76ed2d the game's own text is another one.
const char *cInstallNeighborhoodCheat::GetDescription()
{
    return "<templateName> <newName> adds a neighborhood made from the template to the current one";
}

void cInstallAllVacationNeighborhoodCheat::Execute(cIArguments *)
{
    constexpr uint32_t kThumbnailIid = 0x20732180;
    RequireNeighborhoodMode();
    nhood_ui::NeighborhoodList all, vacations;
    if (nhood_ui::NeighborhoodManager()->Filter(nhood_ui::AsServiceList(all), 0, -1)) {
        for (const auto &neighborhood : all) {
            if (neighborhood->IsKind567()) vacations.push_back(neighborhood);
        }
    }

    // The first is made at once, the others when that is done.
    cITSUIServiceManager *const ui = GetUIServiceManager();
    bool first = true;
    for (const auto &neighborhood : vacations) {
        if (!neighborhood) continue;
        cRZAutoRefCount<cIGZUnknown> thumbnail;
        auto *const thumbnails = ui ? As<cITSNeighborhoodThumbnailSource>(ui->GetService3()) : nullptr;
        if (thumbnails) thumbnails->GetNeighborhoodThumbnail(neighborhood.Get(), kThumbnailIid, thumbnail.AsPPVoid());
        const uint32_t kind = neighborhood->GetKind();

        const NewNeighborhood specification = MakeSpecification();
        specification->SetName(neighborhood->GetName());
        specification->SetDescription(neighborhood->GetDescription());
        specification->SetTemplate(neighborhood.Get());
        specification->SetKind(kind);
        if (thumbnail) specification->SetThumbnail(thumbnail.Get());
        if (first)
            PostNewNeighborhood(specification);
        else
            GameState()->AddUnidentifiedItem(cRZAutoRefCount<cIGZUnknown>(specification.Get()));
        first = false;
    }
}

const char *cInstallAllVacationNeighborhoodCheat::GetName() { return "installAllVacationNeighborhoods"; }

// DEVIATION(prose): 0x76ed27 the game's own text is another one.
const char *cInstallAllVacationNeighborhoodCheat::GetDescription()
{
    return "adds a neighborhood for each vacation template to the current one";
}

// ---- deleteNeighborhood, changeNeighborhoodType ---------------------------------------------------------------------

void cDeleteNeighborhoodCheat::Execute(cIArguments *args)
{
    if (args->PositionalCount() != 1) return;
    const cRZString name(args->PositionalExactly(1)[0]);
    cITSNeighborhoodManager *const manager = nhood_ui::NeighborhoodManager();
    void *const doomed = manager->FindAccepting(name.ToChar());

    cITSGameStateController *const state = GameState();
    if (state->GetModeId() != kNeighborhoodMode && state->GetModeId() != kNeighborhoodChooserMode) {
        // DEVIATION(prose): 0x770471 the game's own sentence is another one.
        throw cError("neighborhoods are deleted in the neighborhood view or its chooser only\n");
    }
    cITSNeighborhoodInfo *const current = state->GetNeighborhoodInfo();
    const void *const mainOne = manager->GetByName(current->GetFilePrefix()->ToChar());
    // DEVIATION(prose): 0x77046a the game's own sentence is another one.
    if (current == doomed || mainOne == doomed) throw cError("this neighborhood is being played\n");
    // DEVIATION(prose): 0x770444 the game's own sentence is another one.
    if (!manager->Remove(doomed)) throw cError("this neighborhood was not deleted\n");
}

const char *cDeleteNeighborhoodCheat::GetName() { return "deleteNeighborhood"; }

// DEVIATION(prose): 0x76ed0f the game's own text is another one.
const char *cDeleteNeighborhoodCheat::GetDescription() { return "<neighborhoodName> deletes this neighborhood"; }

void cChangeNeighborhoodTypeCheat::Execute(cIArguments *args)
{
    if (args->PositionalCount() != 1) return;
    RequireNeighborhoodMode();
    const cRZString type(args->Argument(1));
    constexpr KindWord kTypes[] = {{"primary", nhood_ui::kMainNeighborhood}, {"university", nhood_ui::kUniversity},
                                   {"downtown", nhood_ui::kDowntown},        {"suburb", kSuburb},
                                   {"asia", kAsia},                          {"mountains", kMountains},
                                   {"tropics", kTropics}};
    const uint32_t kind = KindOf(type, kTypes, false);
    // DEVIATION(prose): 0x76f975 the game's own sentence is another one.
    if (kind == 0) throw cError("there is no such type of neighborhood\n");

    cITSNeighborhoodInfo *const current = GameState()->GetNeighborhoodInfo();
    cITSNeighborhoodManager *const manager = nhood_ui::NeighborhoodManager();
    nhood_ui::NeighborhoodList dependent;
    if (manager->GetNamedList(current->GetFilePrefix()->ToChar(), nhood_ui::AsServiceList(dependent))) {
        // DEVIATION(prose): 0x76f866 the game's own sentence is another one.
        throw cError("this neighborhood keeps its type while others belong to it\n");
    }
    current->SetKind(kind);
    manager->Save();
    ReloadNeighborhood(current);
}

const char *cChangeNeighborhoodTypeCheat::GetName() { return "changeNeighborhoodType"; }

// DEVIATION(prose): 0x76ecf7 the game's own text is another one.
const char *cChangeNeighborhoodTypeCheat::GetDescription()
{
    return "[university | primary | downtown | suburb | asia | mountains | tropics] gives the current neighborhood this type";
}

// ---- deleteAllCharacters --------------------------------------------------------------------------------------------

namespace {

// Everybody leaves the family, its lot is free and the family is gone.
void DissolveFamily(cITSFamilyManager *families, cITSNeighborManager *neighbors, int16_t id)
{
    constexpr uint32_t kSimsAndPets = 3;
    constexpr uint32_t kLotEmptied = 8, kLotOccupied = 0x40;
    cITSFamily *const family = families->GetFamily(id);
    if (!family) return;
    // ORIGINAL-BUG: a member who is no neighbor any more is never taken out, and this does not end.
    while (static_cast<int32_t>(family->CountMembers(kSimsAndPets)) > 0) {
        if (void *const member = neighbors->FindNeighborByKey(*family->GetMemberIdSlot(0)))
            families->RemoveNeighborFromFamily(member, family);
    }
    if (id == 0) return;
    if (family->GetHomeLot() != 0) {
        auto *const lot = static_cast<cITSLotInfo *>(
            TSGlobals()->GetNeighborhood()->GetLot(static_cast<int32_t>(family->GetHomeLot())));
        if (lot) {
            static_cast<cITSBaseLotInfo *>(lot->GetBaseLotInfo())->MarkChanged(kLotEmptied);
            static_cast<cITSBaseLotInfo *>(lot->GetBaseLotInfo())->ClearFlags(kLotOccupied);
            lot->SetUnidentified4C(0);
        }
    }
    family->SetHomeLot(0);
    families->RemoveFamily(family);
}

} // namespace

void cDeleteAllCharactersCheat::Execute(cIArguments *)
{
    constexpr uint32_t kYesNoButtons = 3;
    cITSGlobals *const globals = TSGlobals();
    if (!globals || !globals->GetNeighborManager() || !globals->GetFamilyManager() || !globals->GetGameStateController()) return;
    auto *const neighbors = As<cITSNeighborManager>(globals->GetNeighborManager());
    auto *const families = As<cITSFamilyManager>(globals->GetFamilyManager());
    RequireNeighborhoodMode();

    const toolbar::TableText question(0x82, 0xd, nhood_ui::kStringGroup);
    if (Toolbar()->ShowDialog(&question.mString, Toolbar()->GetGameTitle(), kYesNoButtons, 0, nullptr) !=
        cGZWinMsgBox::kButtonYes)
        return;

    FamilyIdList ids;
    families->GetFamilyIds(&ids);
    for (const int16_t id : ids) DissolveFamily(families, neighbors, id);
    families->RemoveEmptyFamilies();

    std::vector<cITSNeighbor *> doomed;
    for (int16_t id = neighbors->NextNeighborId(0, 1); id != 0; id = neighbors->NextNeighborId(id, 1)) {
        auto *const neighbor = static_cast<cITSNeighbor *>(neighbors->GetNeighbor(id, 1));
        if (neighbor && neighbor->IsPersonDataFlagged()) doomed.push_back(neighbor);
    }
    for (cITSNeighbor *const neighbor : doomed) neighbors->RemoveNeighbor(neighbor);
    ReloadNeighborhood(GameState()->GetNeighborhoodInfo());
}

const char *cDeleteAllCharactersCheat::GetName() { return "deleteAllCharacters"; }

// DEVIATION(prose): 0x76ed09 the game's own text is another one.
const char *cDeleteAllCharactersCheat::GetDescription()
{
    return "empties the neighborhood: every sim and every family of it is deleted";
}

// ---- loadLot, quit --------------------------------------------------------------------------------------------------

namespace {

// The first family of this name, or -1.
int32_t FindFamily(const cRZString &name)
{
    auto *const families = As<cITSFamilyManager>(TSGlobals()->GetFamilyManager());
    if (!families) return -1;
    FamilyIdList ids;
    families->GetFamilyIds(&ids);
    for (const int16_t id : ids) {
        cITSFamily *const family = families->GetFamily(id);
        if (family && name.IsEqual(*family->GetName(), true)) return id;
    }
    return -1;
}

} // namespace

void cLoadLotCheat::Execute(cIArguments *args)
{
    // DEVIATION(prose): 0x770ff6 the game's own sentence is another one.
    if (!GameState()->HasPendingSaveTransition()) throw cError("the game cannot go to another lot now\n");
    uint32_t count = 0;
    const char *const *const words = args->Positional(&count, 1, 2);
    const Message message = toolbar::NewMessage(kGoToLot);
    message->SetData1(kDontSave);
    message->SetData2(static_cast<uint32_t>(-1));
    if (count == 2) {
        const cRZString familyName(words[1]);
        const int32_t family = familyName.IsEmpty() ? -1 : FindFamily(familyName);
        if (family != -1) message->SetData2(static_cast<uint32_t>(family));
    }
    message->SetString(new cRZString(words[0]));
    Post(message);
}

const char *cLoadLotCheat::GetName() { return "loadLot"; }

// DEVIATION(prose): 0x76ed41 the game's own text is another one.
const char *cLoadLotCheat::GetDescription()
{
    return "<lotName> [optional: family name] goes to this lot; the family, when there is one, moves in";
}

void cQuitCheat::Execute(cIArguments *args)
{
    constexpr uint32_t kSaveFirst = 0x3800, kInteractive = 1;
    // DEVIATION(prose): 0x7712d0 the game's own sentence is another one.
    if (!GameState()->HasPendingSaveTransition()) throw cError("the game cannot be left now\n");
    uint32_t flags = 0;
    if (args->Count() >= 2 && EvalBool(*this, args->Argument(1))) flags |= kSaveFirst;
    if (args->Count() >= 3 && EvalBool(*this, args->Argument(2))) flags |= kInteractive;
    const Message message = toolbar::NewMessage(kQuit);
    message->SetData1(flags);
    Post(message);
}

const char *cQuitCheat::GetName() { return "quit"; }

// DEVIATION(prose): 0x76ed47 the game's own text is another one.
const char *cQuitCheat::GetDescription()
{
    return "[optional: save game][optional: interactive] ends the game";
}
