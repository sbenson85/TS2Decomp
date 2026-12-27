// The neighbourhood view's control panel (src/ui/cTSWinProcNeighborhoodUCP.h) when a neighbourhood has come up: which ones
// the player visited, and the offers of neighbourhoods for packs that have none in it. Built /O1 as the game's.
#include "ui/cTSWinProcNeighborhoodUCP.h"

#include "app/AppInit.h" // HasOptionBits
#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZAny.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZWin.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cIGZWin.h"
#include "gz/cRZCursor.h"
#include "rz/cRZFileName.h"
#include "ts/cITSGameStateController.h"
#include "ts/cTSGameStateControllerParts.h"
#include "ts/cTSNeighborhoodManager.h"
#include "ts/cTSProductInfo.h"
#include "ui/NeighborhoodDialogParts.h"
#include "ui/NeighborhoodPanelParts.h"
#include "ui/cTSGenericDialogWinProc.h"
#include "ui/cTSToolTipManager.h" // FitTextAndShiftSiblings
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSWinProcLotInfoDialog.h" // cITSUIDialogManager
#include "ui/cTSWinProcMain.h"
#include "ui/cTSWinProcNeighborhoodCreateNeighborhood.h"

using Window = ifaces::cIGZWin;

namespace {

// ---- settings ----
// The packages of the main neighbourhoods and their parts that were visited.
constexpr const char *kVisited = "visitedNeighborhoods";
// Main neighbourhoods whose player was already offered a neighbourhood of a pack and has none of it. The first two are of
// older versions, for the packs 1 and 2; they are read once and forgotten.
constexpr const char *kVisitedNoCollege = "visitedNeighborhoodsNoCollege";
constexpr const char *kVisitedNoDowntown = "visitedNeighborhoodsNoDowntown";
constexpr const char *kVisitedNoPack = "visitedNeighborhoodsNoNeighborhoodForEP%d";
constexpr const char *kPackJustInstalled = "neighborhoodEPJustInstalled"; // the pack; 0 once it was dealt with

// ---- packs ----
constexpr uint32_t kUniversityPack = 1, kNightlifePack = 2, kBusinessPack = 3, kApartmentPack = 10;
constexpr uint32_t kPackLimit = 32;

// ---- dialogs ----
constexpr uint32_t kLayoutWindow = 0x50885654; // of the layout script: which dialog and which kind belong to each pack
constexpr const char *kQuestionProperty = "Script_%d";
constexpr const char *kKindProperty = "Type_%d";
constexpr const char *kInstalledProperty = "InstalledScript_%d";
constexpr uint32_t kUnusedPacksScript = 0x49000001;
constexpr uint32_t kQuestionText = 0xcecc0c38; // has places for the neighbourhood's name
constexpr uint32_t kYesButton = 10;

constexpr uint32_t kMsgShowWelcome = 0xad0cfda4; // to the album

constexpr int32_t kAnyKind = 0, kAnyCategory = -1;

class Settings {
public:
    Settings() { AcquireSettingsService(&mService); }
    ~Settings() { mService.ReleaseObject(); }
    Settings(const Settings &) = delete;
    Settings &operator=(const Settings &) = delete;

    uint32_t GetNumber(const char *name) const
    {
        gz::AnyUint32 value(0);
        const GZServiceString key(name);
        Properties()->GetPropertyValue(&key, &value);
        return value.mValue;
    }
    void SetNumber(const char *name, uint32_t number) const
    {
        const GZServiceString key(name);
        gz::AnyUint32 value(number);
        Properties()->SetProperty(&key, &value);
    }
    // The set of strings itself, to change in place; null without it.
    GZStringSet *GetSet(const char *name) const
    {
        const GZServiceString key(name);
        auto *const value = static_cast<gz::AnyStringSet *>(Properties()->GetProperty(&key));
        return value ? &value->mSet : nullptr;
    }

private:
    cIGZPropertySetString *Properties() const { return static_cast<cIGZPropertySetString *>(mService.mObject); }

    ScopedRef mService;
};

bool IsInstalled(uint32_t pack) { return (appinit::HasOptionBits(1u << pack) & 0xff) != 0; }

// The name, without the path and the extension, of the package that holds the neighbourhood; empty when it has none.
cRZString PackageName(cITSNeighborhoodInfo *neighborhood)
{
    cRZString name;
    const cGZPersistResourceKey key = neighborhood->AsPersistResource()->GetKey();
    cRZAutoRefCount<cIGZPersistDBSegment> segment;
    nhood_ui::ResourceManager()->FindSegmentWithKey(key, segment.AsOut());
    if (segment) {
        cRZString path;
        segment->GetPath(path);
        cRZFileName file(path);
        name.Copy(*file.GetName());
    }
    return name;
}

// How many neighbourhoods of the pack belong to the main one with this file prefix.
int32_t CountOfPack(const char *prefix, uint32_t pack)
{
    cITSNeighborhoodManager *const manager = nhood_ui::NeighborhoodManager();
    switch (pack) {
    case kUniversityPack: return manager->CountNamed(prefix, nhood_ui::kUniversity, kAnyCategory);
    case kNightlifePack: return manager->CountNamed(prefix, nhood_ui::kDowntown, kAnyCategory);
    case kApartmentPack: return manager->CountNamed(prefix, nhood_ui::kMainNeighborhood, kAnyCategory);
    default: return manager->CountNamed(prefix, nhood_ui::kTemplate, static_cast<int32_t>(pack));
    }
}

// What the layout script says about the packs.
class PackLayout {
public:
    PackLayout() { nhood_ui::LoadLayoutProperties(kLayoutWindow, mProperties); }

    uint32_t Get(const char *property, uint32_t pack) const
    {
        cRZString name;
        name.Sprintf(property, pack);
        return mProperties.GetNumber(name.ToChar(), true);
    }

private:
    cTSUIPropertyTable mProperties;
};

// Puts the neighbourhood's name into the question, whose text has two places for it.
void NameNeighborhood(Window *dialog)
{
    auto *const text = static_cast<Window *>(dialog->GetChildWindowFromID(kQuestionText));
    if (text == nullptr) return;
    const cRZString name(*nhood_ui::GameStateController()->GetNeighborhoodInfo()->GetName());
    const cRZString format(*static_cast<const cIGZString *>(text->GetCaption()));
    cRZString question;
    question.Sprintf(format.ToChar(), name.ToChar(), name.ToChar());
    text->SetCaption(&question);
    FitTextAndShiftSiblings(As<::cIGZWin>(dialog), As<::cIGZWin>(text));
}

} // namespace

// ---- the settings' sets ----------------------------------------------------------------------------------------------

namespace visited_neighborhoods {

bool __cdecl Change(const char *setting, const char *name, bool add)
{
    const Settings settings;
    GZStringSet *const names = settings.GetSet(setting);
    if (names == nullptr) return false;
    const GZString text(name);
    return add ? names->insert(text).second : names->erase(text) != 0;
}

bool __cdecl Has(const char *setting, const char *name)
{
    const Settings settings;
    const GZStringSet *const names = settings.GetSet(setting);
    return names && names->find(GZString(name)) != names->end();
}

} // namespace visited_neighborhoods

// ---- dialogs ---------------------------------------------------------------------------------------------------------

uint32_t cTSWinProcNeighborhoodUCP::RunDialog(uint32_t script, cRZAutoRefCount<cIGZScriptableControlSet> &controls,
                          void (*prepare)(Window *dialog))
{
    auto *const parent = static_cast<Window *>(mWindow->GetParent());
    const cRZAutoRefCount<cIGZWinProc> procedure(nTSUI::cTSGenericDialogWinProc::Create());
    if (!LoadUIScript(script, As<cIGZUnknown>(parent), procedure.Get(), controls.AsOut(), true)) return 0;
    auto *const dialog = As<Window>(controls->GetWindowAt(0));
    if (prepare) prepare(dialog);
    dialog->MoveTo((parent->GetWidth() - dialog->GetWidth()) / 2, (parent->GetHeight() - dialog->GetHeight()) / 2);
    uint32_t button = 0;
    if (cITSMainToolbar *const toolbar = nhood_panel::Toolbar()) button = toolbar->RunPaused(dialog, true, 0);
    dialog->Hide();
    return button;
}

bool cTSWinProcNeighborhoodUCP::AskToAdd(uint32_t script)
{
    cRZAutoRefCount<cIGZScriptableControlSet> controls;
    return nhood_panel::Toolbar() && RunDialog(script, controls, NameNeighborhood) == kYesButton;
}

void cTSWinProcNeighborhoodUCP::RemindOfUnusedPacks()
{
    const char *const prefix = nhood_ui::GameStateController()->GetNeighborhoodInfo()->GetFilePrefix()->ToChar();
    for (const uint32_t pack : {kUniversityPack, kNightlifePack, kBusinessPack, kApartmentPack}) {
        if (!IsInstalled(pack)) continue;
        if (nhood_ui::NeighborhoodManager()->CountNamed(prefix, kAnyKind, static_cast<int32_t>(pack)) != 0) continue;
        cRZAutoRefCount<cIGZScriptableControlSet> controls;
        RunDialog(kUnusedPacksScript, controls, nullptr);
        return;
    }
}

void cTSWinProcNeighborhoodUCP::AnnounceInstalledPack(uint32_t pack)
{
    cITSGlobals *const globals = TSGlobals();
    if (pack == kUniversityPack && globals && globals->GetGameStateController()) {
        cITSNeighborhoodInfo *const neighborhood = nhood_ui::GameStateController()->GetNeighborhoodInfo();
        if (neighborhood && neighborhood->GetKind() != nhood_ui::kUniversity) {
            const Settings settings; // left for when a university comes up
            settings.SetNumber(kPackJustInstalled, kUniversityPack);
            return;
        }
    }
    cRZAutoRefCount<cIGZScriptableControlSet> controls;
    if (const uint32_t script = PackLayout().Get(kInstalledProperty, pack)) RunDialog(script, controls, nullptr);
    RemindOfUnusedPacks();
}

bool cTSWinProcNeighborhoodUCP::OfferNeighborhood(uint32_t pack)
{
    const PackLayout layout;
    const uint32_t question = layout.Get(kQuestionProperty, pack);
    const uint32_t kind = layout.Get(kKindProperty, pack);
    if (question != 0 && AskToAdd(question)) {
        auto *const dialogs = static_cast<cITSUIDialogManager *>(GetUIServiceManager()->GetService2());
        if (cITSWinProcNeighborhoodCreateNeighborhood *const dialog = dialogs->GetCreateNeighborhoodDialog()) {
            nhood_ui::SpecificationList specifications;
            uint32_t count = 0;
            dialog->Run(kind, pack, &specifications, &count);
            if (count != 0) {
                // The first is made now; the controller keeps the others until it is.
                if (specifications[0]) {
                    const auto message = nhood_ui::NewMessage(gsc::kMsgNewNeighborhood);
                    message->SetIGZUnknown(specifications[0].Get());
                    nhood_ui::PostMessage(message);
                }
                cITSGameStateController *const states = nhood_ui::GameStateController();
                for (uint32_t i = 1; i < count; ++i)
                    states->AddUnidentifiedItem(cRZAutoRefCount<cIGZUnknown>(specifications[i].Get()));
                return true;
            }
        }
    }
    RemindOfUnusedPacks();
    return false;
}

// ---- the neighbourhood is up -----------------------------------------------------------------------------------------

bool cTSWinProcNeighborhoodUCP::OnNeighborhoodEntered()
{
    namespace visited = visited_neighborhoods;
    cITSGameStateController *const states = nhood_ui::GameStateController();
    cITSNeighborhoodInfo *const current = states->GetNeighborhoodInfo();
    const char *const prefix = current->GetFilePrefix()->ToChar();

    uint32_t kind = nhood_ui::kMainNeighborhood;
    cRZString mainPrefix, package, mainPackage;
    if (auto *const main = static_cast<cITSNeighborhoodInfo *>(nhood_ui::NeighborhoodManager()->GetByName(prefix))) {
        mainPrefix.Copy(*current->GetFilePrefix());
        kind = current->GetKind();
        package.Copy(PackageName(current));
        mainPackage.Copy(PackageName(main));
    }

    if (mWindow) {
        nhood_panel::ShowChild(mWindow.Get(), kFamiliesButton, kind != nhood_ui::kUniversity);
        nhood_panel::ShowChild(mWindow.Get(), kStudentsButton, kind == nhood_ui::kUniversity);
        if (auto *const parent = static_cast<Window *>(mWindow->GetParent())) {
            parent->SetFlag(cGZWin::kFlagIgnoresMouse, 0);
            auto *const windows = static_cast<cIGZWinMgr *>(mWindow->GetWinMgr());
            static_cast<cIGZCursorManager *>(windows->GetCursorManager())->ShowCursor();
        }
    }

    // The packs to offer a neighbourhood of: installed, and none here.
    const bool isLocked = states->IsLotFlagsLocked();
    bool isWanted[kPackLimit] = {};
    for (uint32_t pack = 1; pack < kPackLimit; ++pack)
        isWanted[pack] = !isLocked && IsInstalled(pack) && CountOfPack(prefix, pack) == 0;

    uint32_t justInstalled;
    {
        const Settings settings;
        justInstalled = settings.GetNumber(kPackJustInstalled);
        settings.SetNumber(kPackJustInstalled, 0);
    }

    bool isNew = !isLocked;
    if (!mainPrefix.IsEmpty() && !package.IsEmpty()) {
        // An older version kept the prefixes.
        // ORIGINAL-BUG: the first visit since then takes the prefix out and does not put the package in, so the next one
        // counts as the first.
        const bool hadPrefix = visited::Change(kVisited, mainPrefix.ToChar(), false);
        if (hadPrefix || visited::Has(kVisited, package.ToChar())) isNew = false;
    }

    if (!mainPackage.IsEmpty()) {
        const struct {
            const char *mSetting;
            uint32_t mPack;
        } kOldSettings[] = {{kVisitedNoCollege, kUniversityPack}, {kVisitedNoDowntown, kNightlifePack}};
        for (const auto &[setting, pack] : kOldSettings) {
            if (visited::Change(setting, mainPackage.ToChar(), false)) isWanted[pack] = false;
        }
        const uint32_t last = appinit::HighestOptionBit();
        for (uint32_t pack = 1; pack <= last; ++pack) { // each is offered once
            cRZString setting;
            setting.Sprintf(kVisitedNoPack, pack);
            if (visited::Has(setting.ToChar(), mainPackage.ToChar())) isWanted[pack] = false;
            visited::Change(setting.ToChar(), mainPackage.ToChar(), true);
        }
    }

    if (justInstalled == 0 || justInstalled == kApartmentPack) {
        for (uint32_t pack = cTSProductInfo::RunningProduct(); pack > 0; --pack) {
            if (!isWanted[pack]) continue;
            if (OfferNeighborhood(pack)) return true; // which leaves for the new one
            break;
        }
    } else {
        AnnounceInstalledPack(justInstalled);
    }

    if (isNew) {
        nhood_ui::PostMessage(nhood_ui::NewMessage(kMsgShowWelcome));
        visited::Change(kVisited, package.ToChar(), true);
        return true;
    }
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())
        ->MessageSend(nhood_ui::NewMessage(cTSWinProcMain::kMsgTransitionOver).Get());
    if (mWindow) {
        nhood_panel::EnableChild(mWindow.Get(), kCustomContentButton, false);
        if (!isLocked) {
            mWindow->SetVisible(1);
            ShowNameBar(true);
        }
        SetMode(mMode);
    }
    return true;
}
