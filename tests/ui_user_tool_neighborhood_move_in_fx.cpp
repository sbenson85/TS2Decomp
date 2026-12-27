// The world of cTSUserToolNeighborhoodMoveIn's tests: its fakes' answers and the stand-ins for other classes' functions
// (tests/ui_user_tool_neighborhood_move_in_fx.h).
#include "ui_user_tool_neighborhood_move_in_fx.h"

#include "gz/cGZAny.h"
#include "gz/cIGZPropertySet.h"
#include "rz/cIGZVariant.h"

namespace move_in_test {

ToolScene &TheScene() { return static_cast<ToolScene &>(*gScene); }

const Entry &ToolScene::DeletingEntry()
{
    static const Entry kDeleting{0x6869cc, 0, 16, Code(&ToolAdapters::DeletingDestructor)};
    return kDeleting;
}

// ---- The neighbourhood ----------------------------------------------------------------------------------------------

namespace {
// Slots that answer with a float.
float __fastcall TerrainHeight(void *, void *, int32_t x, int32_t y) { return 7.25f + 0.5f * float(x) - 0.25f * float(y); }
float __fastcall CellSize(void *, void *) { return 10.0f; }

// The camera: any map that tells the three coordinates apart.
float *__fastcall WorldToScreen(void *, void *, float *out, const float *point, uint32_t index)
{
    difftest::NotCounted notCounted;
    if (index != 0) Log("viewer.WorldToScreen's index " + N(int32_t(index)));
    out[0] = point[0] * 3.0f + point[2] * 100.0f + 0.75f;
    out[1] = point[1] * 5.0f - point[2] * 7.0f + 0.75f;
    out[2] = 0.5f;
    return out;
}
} // namespace

void ToolScene::SetNeighborhood()
{
    globals.Answer(SlotOf(&cITSGlobals::GetNeighborhood), [this] { return U(lots.get()); });
    globals.Answer(SlotOf(&cITSGlobals::GetFamilyManager), [this] { return U(families.get()); });
    globals.Answer(SlotOf(&cITSGlobals::GetNeighborManager), [this] { return U(neighbors.get()); });
    globals.Answer(SlotOf(&cITSGlobals::GetNeighborhoodTerrain), [this] { return U(terrain.get()); });
    globals.Answer(SlotOf(&cITSGlobals::GetGameStateController), [this] { return U(gameState.get()); });
    gameState.Answer(SlotOf(&cITSGameStateController::GetNeighborhoodInfo), [this] { return hasHoodInfo ? U(info.get()) : 0u; });
    gameState.Answer(SlotOf(&cITSGameStateController::GetModeId), [this] { return mode; });
    gameState.Answer(SlotOf(&cITSGameStateController::GetActiveFamily), [this] { return hasPlayed ? U(played.get()) : 0u; });
    info.Answer(SlotOf(&cITSNeighborhoodInfo::GetKind), [this] { return hoodKind; });
    info.Answer(SlotOf(&cITSNeighborhoodInfo::IsKind567), [this] { return Al(isVacationSpot); });

    lots.Answer(SlotOf(&cITSNeighborhood::GetOwner), [this] { return U(info.get()); });
    lots.Do(SlotOf(&cITSNeighborhood::GetLot), 1, [this](const uint32_t *a) {
        const auto it = lotsById.find(int32_t(a[0]));
        return it == lotsById.end() ? 0u : U(it->second->get());
    });
    lots.Do(SlotOf(&cITSNeighborhood::GetLotValue), 5, [this](const uint32_t *a) {
        // A getter. The game asks for an apartment building's too, and does not use it (0x688bd1).
        if (int32_t(a[0]) != t->mLotId || (a[4] & 0xff) != 1) Log("lots.GetLotValue(" + N(int32_t(a[0])) + "," + Hex(a[4] & 0xff) + ")");
        if (hasValue) *reinterpret_cast<int32_t *>(a[1]) = price;
        *reinterpret_cast<uint8_t *>(a[2]) = !valueCounts;
        *reinterpret_cast<uint8_t *>(a[3]) = valueCounts;
        return Al(hasValue);
    });
    lots.Answer(SlotOf(&cITSNeighborhood::GetWidth), [] { return 128; });
    lots.Answer(SlotOf(&cITSNeighborhood::GetHeight), [] { return 64; });
    lots.obj.table[SlotOf(&cITSNeighborhood::GetTerrainCellSize)] = reinterpret_cast<void *>(&CellSize);

    families.Do(SlotOf(&cITSFamilyManager::FindFamilyByLot), 1, [this](const uint32_t *a) {
        const auto it = residents.find(int32_t(a[0]));
        return it == residents.end() ? 0u : U(it->second->get());
    });
    families.Do(SlotOf(&cITSFamilyManager::GetFamily), 1, [this](const uint32_t *a) {
        const auto it = familiesById.find(int32_t(a[0]));
        return it == familiesById.end() ? 0u : U(it->second->get());
    });
    families.Do(SlotOf(&cITSFamilyManager::CanMoveFamilyIntoLot), 2, [this](const uint32_t *a) {
        Log("families.CanMoveFamilyIntoLot(" + N(int32_t(a[0])) + "," + N(int32_t(a[1])) + ")");
        return uint32_t(refusal);
    });
    families.Do(SlotOf(&cITSFamilyManager::CheckLotMembers), 2, [this](const uint32_t *a) {
        Log("families.CheckLotMembers(" + N(int32_t(a[0])) + "," + N(int32_t(a[1])) + ")");
        return uint32_t(membersAnswer);
    });
    families.Do(SlotOf(&cITSFamilyManager::RemoveNeighborFromFamily), 2, [this](const uint32_t *a) {
        Log("families.RemoveNeighborFromFamily(" + Tag(a[0]) + "," + Tag(a[1]) + ")");
        family.members.erase(family.members.begin());
        return 0u;
    });
    families.Say(SlotOf(&cITSFamilyManager::AddNeighborToFamily), "AddNeighborToFamily", "ppp");
    families.Say(SlotOf(&cITSFamilyManager::RemoveEmptyFamilies), "RemoveEmptyFamilies");
    neighbors.Do(SlotOf(&cITSNeighborManager::FindNeighborByKey), 1, [this](const uint32_t *a) {
        Log("neighbors.FindNeighborByKey(" + Hex(a[0]) + ")");
        return a[0] != 0xbad ? U(neighbor.get()) : 0u;
    });

    terrain.obj.table[SlotOf(&cITSNHoodTerrain::GetHeightAt)] = reinterpret_cast<void *>(&TerrainHeight);
    sgSystem.Answer(SlotOf(&nTSSG::cITSSGSystem::GetNHoodTerrain), [this] { return U(sgTerrain.get()); });
    sgSystem.Answer(SlotOf(&nTSSG::cITSSGSystem::GetSceneManager), [this] { return U(sceneManager.get()); });
    sceneManager.Answer(SlotOf(&nTSSG::cISceneManager::GetViewer), [this] { return U(viewer.get()); });
    viewer.PutPastTheEnd(size_t(SlotOf(&nGZSceneGraph::cIViewerRefNode::WorldToScreen)), reinterpret_cast<void *>(&WorldToScreen));
}

// ---- The view and the tool's windows --------------------------------------------------------------------------------

void ToolScene::SetView()
{
    view.Answer(SlotOf(&cITSWinSceneGraph::AsIGZWin), [this] { return U(viewWindow.get()); });
    view.Do(SlotOf(&cITSWinSceneGraph::SetCursorAtPriority), 2, [this](const uint32_t *a) {
        if (a[1] != 0) Log("view.SetCursorAtPriority's priority " + N(int32_t(a[1])));
        cursor = a[0];
        return 0u;
    });
    viewWindow.parent = &viewParent;
    using Win = ifaces::cIGZWin;
    viewParent.Say(SlotOf(&Win::InsertChild), "InsertChild", "p");
    viewParent.Say(SlotOf(&Win::RemoveChild), "RemoveChild", "p");
    viewParent.Say(SlotOf(&Win::DestroyWindow), "DestroyWindow", "p");

    using Callout = cITSWinMultiIconCalloutBox;
    callout.Answer(SlotOf(&Callout::AsIGZWin), [this] { return U(calloutWindow.get()); });
    callout.Say(SlotOf(&Callout::SetBackgroundImage), "SetBackgroundImage", "pdd");
    callout.Say(SlotOf(&Callout::SetTitleFontId), "SetTitleFontId", "x");
    callout.Say(SlotOf(&Callout::SetTextFontId), "SetTextFontId", "x");
    callout.Say(SlotOf(&Callout::SetIconImage), "SetIconImage", "p");
    callout.Say(SlotOf(&Callout::SetMaxTextWidth), "SetMaxTextWidth", "d");
    callout.Say(SlotOf(&Callout::SetLayoutMode), "SetLayoutMode", "x");
    callout.Say(SlotOf(&Callout::SetIconSpacing), "SetIconSpacing", "d");
    callout.Answer(SlotOf(&Callout::GetTextFontId), [] { return 0xf047; });
    callout.Answer(SlotOf(&Callout::GetText), [this] { return U(&calloutText); });
    callout.Do(SlotOf(&Callout::SetTitle), 1, [this](const uint32_t *a) { return calloutTitle.FromChar(Text(a[0])), 0u; });
    callout.Do(SlotOf(&Callout::SetText), 1, [this](const uint32_t *a) { return calloutText.FromChar(Text(a[0])), 0u; });
    callout.Do(SlotOf(&Callout::SetAnchorPoint), 1, [](const uint32_t *a) {
        const auto *point = reinterpret_cast<const int32_t *>(a[0]);
        Log("callout.SetAnchorPoint(" + N(point[0]) + "," + N(point[1]) + ")");
        return 0u;
    });

    familyPicture.Answer(SlotOf(&cIGZWinBitmap::GetWindow), [this] { return U(pictureWindow.get()); });
    familyPicture.Say(SlotOf(&cIGZWinBitmap::SetImage), "SetImage", "p");
    // The size is compared as it is in the end.
    pictureWindow.area = {0, 0, 0, 0};
    pictureWindow.Do(SlotOf(&Win::SetSize), 2, [this](const uint32_t *a) {
        pictureWindow.Size(int32_t(a[0]), int32_t(a[1]));
        return 1u;
    });
    pictureWindow.Do(SlotOf(&Win::SetAreaRect), 1, [this](const uint32_t *a) {
        std::memcpy(&pictureWindow.area, reinterpret_cast<void *>(a[0]), sizeof pictureWindow.area);
        return 1u;
    });

    winMgr.Do(SlotOf(&ifaces::cIGZWinMgr::ScaleDown), 2, [](const uint32_t *a) {
        *reinterpret_cast<int32_t *>(a[0]) /= 2;
        *reinterpret_cast<int32_t *>(a[1]) /= 3;
        return 0u;
    });
    cursors.Answer(SlotOf(&cIGZCursorManager::IsCursorVisible), [this] { return Al(cursorVisible); });
    cursors.Do(SlotOf(&cIGZCursorManager::GetCursor), 1, [this](const uint32_t *a) {
        Log("cursors.GetCursor(" + Hex(a[0]) + ")");
        return U(waitCursor.get());
    });
    waitCursor.Say(SlotOf(&cIGZCursor::SetCursor), "SetCursor", "b");
}

// ---- The UI ---------------------------------------------------------------------------------------------------------

void ToolScene::SetUI()
{
    uiServices.Answer(SlotOf(&cITSUIServiceManager::GetService2), [this] { return hasDialogs ? U(dialogs.get()) : 0u; });
    uiServices.Answer(SlotOf(&cITSUIServiceManager::GetService3), [this] { return hasThumbnails ? U(thumbnails.get()) : 0u; });
    dialogs.Answer(SlotOf(&cITSUIDialogManager::GetLotInfoDialog), [this] { return hasLotInfo ? U(lotInfo.get()) : 0u; });
    for (Thing *some : {&lotInfo, &oldLotInfo}) {
        some->Do(SlotOf(&cITSWinProcLotInfoDialog::Show), 3, [this, some](const uint32_t *a) {
            Log(some->obj.label + ".Show(" + N(int32_t(a[0])) + "," + N(int32_t(a[1])) + "," + N(int32_t(a[2])) + ")");
            if (movesMeanwhile) t->mLotId = kOtherLot;
            return lotInfoAnswer;
        });
        some->Say(SlotOf(&cITSWinProcLotInfoDialog::Close), "Close");
    }
    choice.Do(SlotOf(&Choice::ShowModal), 0, [this](const uint32_t *) {
        Log("choice.ShowModal()");
        return choiceAnswer;
    });
    choice.Say(SlotOf(&Choice::Cancel), "Cancel");
    choice.Answer(SlotOf(&Choice::GetWindow), [this] { return U(choiceWindow.get()); });
    progress.Do(SlotOf(&cITSWinProcModalProgressDialog::UnidentifiedProgressDialog3), 0,
                [this](const uint32_t *) { return Al(progressAnswer); });
    progress.Say(SlotOf(&cITSWinProcModalProgressDialog::ShowModal), "ShowModal");

    using Thumbnails = cITSUIThumbnailService;
    thumbnails.Do(SlotOf(&Thumbnails::GetFittedFamilyThumbnail), 5, [this](const uint32_t *a) {
        Log("thumbnails.GetFittedFamilyThumbnail(" + N(int32_t(a[0])) + "," + Hex(a[1]) + "," + Hex(a[2]) + "," + Hex(a[3]) + ")");
        if (thumbnailLoads) picture.HandOut(a[4]);
        return Al(thumbnailLoads);
    });
    thumbnails.Do(SlotOf(&Thumbnails::GetFamilyThumbnail), 3, [this](const uint32_t *a) {
        Log("thumbnails.GetFamilyThumbnail(" + N(int32_t(a[0])) + "," + Hex(a[1]) + ")");
        if (thumbnailLoads) picture.HandOut(a[2]);
        return Al(thumbnailLoads);
    });
    thumbnails.Say(SlotOf(&Thumbnails::RemoveFamilyThumbnail), "RemoveFamilyThumbnail", "d");
    picture.Answer(SlotOf(&cIGZBuffer::GetBoundsPtr), [this] { return U(pictureBounds); });
    picture.Answer(SlotOf(&cIGZBuffer::GetWidth), [this] { return uint32_t(pictureBounds[2]); });
    picture.Answer(SlotOf(&cIGZBuffer::GetHeight), [this] { return uint32_t(pictureBounds[3]); });

    com.Do(3, 3, [this](const uint32_t *a) { // GetClassObject
        Log("com.GetClassObject(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
        Thing *made = nullptr;
        if (a[0] == cTSWinMultiIconCalloutBox::kClassId && makesCallout) made = &callout;
        if (a[0] == cIGZWinBitmap::kClassID && makesPicture) made = &familyPicture;
        if (made != nullptr) made->HandOut(a[2]);
        return Al(made != nullptr);
    });
    toolbar.Answer(SlotOf(&cITSMainToolbar::GetNeighborhoodPanel), [this] { return hasPanel ? U(panel.get()) : 0u; });
    toolbar.Do(SlotOf(&cITSMainToolbar::ShowDialog), 5, [this](const uint32_t *a) {
        Log(std::string("toolbar.ShowDialog('") + Text(a[0]) + "','" + Text(a[1]) + "'," + Hex(a[2]) + "," + Hex(a[3]) + "," +
            Tag(a[4]) + ")");
        if (movesMeanwhile) t->mLotId = kOtherLot;
        return dialogAnswer;
    });
    panel.Answer(SlotOf(&cITSWinProcNeighborhoodUCP::GetMode), [this] { return panelMode; });
    for (const int slot : {3, 4}) {
        messages.Do(slot, slot == 3 ? 1 : 2, [slot](const uint32_t *a) {
            Log((slot == 3 ? "send " : (a[1] & 0xff) != 0 ? "post at once " : "post ") + MessageText(a[0]));
            return Al(true);
        });
    }
    // The tool must be alive while it is taken off the lists.
    for (const int slot : {5, 6}) {
        messages.Do(slot, 2, [this, slot](const uint32_t *a) {
            Log((slot == 5 ? "AddNotification(" : "RemoveNotification(") + Tag(a[0]) + "," + Hex(a[1]) + ") refs " +
                N(int32_t(t->mRefCount)));
            return Al(true);
        });
    }
    settings.Do(SlotOf(&cIGZPropertySetString::GetPropertyValue), 2, [this](const uint32_t *a) {
        Log(std::string("settings.GetPropertyValue(") + reinterpret_cast<const GZServiceString *>(a[0])->c_str() + ")");
        if (showsPath != 0) reinterpret_cast<gz::AnyBoolean *>(a[1])->mValue = uint8_t(showsPath);
        return Al(showsPath != 0);
    });
    variant.Answer(SlotOf(&cIGZVariant::AsSint32Ref), [this] { return U(&familyArgument); });
}

// ---- The parts of the base that pick and outline lots ---------------------------------------------------------------

namespace {

std::string PointText(const int32_t *pos) { return N(pos[0]) + "," + N(pos[1]); }

uint32_t __fastcall FakePickLot(void *, void *, const int32_t *pos, int32_t *lotId)
{
    difftest::NotCounted notCounted;
    Log("PickLot(" + PointText(pos) + ")");
    if (TheScene().lotUnderMouse != 0) *lotId = TheScene().lotUnderMouse;
    return Al(TheScene().lotUnderMouse != 0);
}
uint32_t __fastcall FakePickLotWithName(void *, void *, const int32_t *pos, int32_t *lotId, cIGZString *name)
{
    difftest::NotCounted notCounted;
    Log("PickLotWithName(" + PointText(pos) + ")");
    if (TheScene().lotUnderMouse == 0) return Al(false);
    *lotId = TheScene().lotUnderMouse;
    name->FromChar("picked"); // short: no allocation
    return Al(true);
}
void __fastcall FakeAddLotHighlight(void *, void *, int32_t lotId, const cRZString *style)
{
    difftest::NotCounted notCounted;
    Log("AddLotHighlight(" + N(lotId) + "," + style->ToChar() + ")");
}
void __fastcall FakeRemoveLotHighlight(void *, void *, int32_t lotId)
{
    difftest::NotCounted notCounted;
    Log("RemoveLotHighlight(" + N(lotId) + ")");
}
void __fastcall FakeClearSelectionHighlight(void *, void *)
{
    difftest::NotCounted notCounted;
    Log("ClearSelectionHighlight()");
}
void __fastcall FakeClearAllLotHighlights(void *, void *)
{
    difftest::NotCounted notCounted;
    Log("ClearAllLotHighlights()");
}

} // namespace

void ToolScene::TakeTable()
{
    void **&current = *static_cast<void ***>(object);
    constexpr int kSlots = 38;
    table.assign(current - 1, current + kSlots);
    void **const slots = table.data() + 1;
    slots[SlotOf(&Tool::PickLot)] = reinterpret_cast<void *>(&FakePickLot);
    slots[SlotOf(&Tool::PickLotWithName)] = reinterpret_cast<void *>(&FakePickLotWithName);
    slots[SlotOf(&Tool::AddLotHighlight)] = reinterpret_cast<void *>(&FakeAddLotHighlight);
    slots[SlotOf(&Tool::RemoveLotHighlight)] = reinterpret_cast<void *>(&FakeRemoveLotHighlight);
    slots[SlotOf(&Tool::ClearSelectionHighlight)] = reinterpret_cast<void *>(&FakeClearSelectionHighlight);
    slots[SlotOf(&Tool::ClearAllLotHighlights)] = reinterpret_cast<void *>(&FakeClearAllLotHighlights);
    current = slots;
}

// ---- Stand-ins ------------------------------------------------------------------------------------------------------

namespace {

// A dialog's constructor: the block goes back, the fake's +8 face takes its place.
void *StandDialog(void *block, const std::string &what, Thing &fake)
{
    {
        difftest::NotCounted notCounted;
        Log(what + ", " + N(int32_t(_msize(block))) + " bytes");
    }
    ::operator delete(block);
    return static_cast<uint8_t *>(fake.get()) - 8;
}
void *__fastcall StandChoiceDialog(void *block, void *, uint32_t loadsNow)
{
    return StandDialog(block, "cTSWinProcMergeMoveInChoiceDialog(" + Hex(loadsNow & 0xff) + ")", TheScene().choice);
}
void *__fastcall StandProgressDialog(void *block, void *, uint32_t script)
{
    return StandDialog(block, "cTSWinProcModalProgressDialog(" + Hex(script) + ")", TheScene().progress);
}
bool __cdecl StandLoadImage(uint32_t instance, uint32_t iid, void **out, uint32_t group)
{
    difftest::NotCounted notCounted;
    Log("LoadUIImageResource(" + Hex(instance) + "," + Hex(iid) + "," + Hex(group) + ")");
    if (TheScene().hasPicture) TheScene().picture.HandOut(U(out));
    return TheScene().hasPicture;
}
cRZString *__cdecl StandMoney(int32_t amount)
{
    difftest::NotCounted notCounted;
    static cRZString text;
    text.FromChar(("$" + N(amount)).c_str());
    return &text;
}
uint32_t __cdecl StandIsOptionSet(uint32_t index)
{
    difftest::NotCounted notCounted;
    if (index != 7) Log("IsOptionSet(" + N(int32_t(index)) + ")");
    return Al(TheScene().hasSeasonsOption);
}
bool __cdecl StandOptionText(uint32_t id, cIGZString *out, uint32_t a, uint32_t b, int32_t mask)
{
    difftest::NotCounted notCounted;
    Log("GetAppOptionText(" + Hex(id) + "," + N(int32_t(a)) + "," + N(int32_t(b)) + "," + N(mask) + ")");
    out->FromChar("C:/lots/"); // short: no allocation
    return true;
}
uint32_t __cdecl StandWordWidth(const cIGZString *text, uint32_t fontId)
{
    difftest::NotCounted notCounted;
    Log(std::string("LongestWordWidth('") + text->ToChar() + "'," + Hex(fontId) + ")");
    return 155;
}
cITSFamily *__cdecl StandFamilyOfNeighbor(uint32_t neighborId)
{
    difftest::NotCounted notCounted;
    FamilyThing *const owner = TheScene().owner;
    return neighborId != 0 && owner != nullptr ? owner->As<cITSFamily>() : nullptr;
}
bool __cdecl StandSlotValue(uint32_t index, int32_t *out)
{
    difftest::NotCounted notCounted;
    if (index != 0) Log("GetNeighborhoodInfoSlotValue(" + N(int32_t(index)) + ")");
    if (TheScene().hoodSeason < 0) return false;
    *out = TheScene().hoodSeason;
    return true;
}
ScopedRef *__fastcall StandSettings(ScopedRef *ref)
{
    difftest::NotCounted notCounted;
    ref->mObject = nullptr;
    if (TheScene().hasSettings) TheScene().settings.HandOut(U(&ref->mObject));
    return ref;
}
void __fastcall StandWatchRestart(cRZStopwatch *)
{
    difftest::NotCounted notCounted;
    Log("the watch starts");
    TheScene().watchRuns = true;
}
void __fastcall StandWatchStop(cRZStopwatch *) { TheScene().watchRuns = false; }
bool __fastcall StandWatchRuns(const cRZStopwatch *) { return TheScene().watchRuns; }
uint32_t __fastcall StandWatchElapsed(const cRZStopwatch *) { return TheScene().watchTime; }

void __fastcall StandHandleLotDragFlag(cTSNHoodUserToolBase *, void *, uint32_t dragging)
{
    difftest::NotCounted notCounted;
    Log("HandleLotDragFlag(" + Hex(dragging & 0xff) + ")");
}

void __fastcall StandBaseHideTooltip(cTSNHoodUserToolBase *)
{
    difftest::NotCounted notCounted;
    Log("cTSNHoodUserToolBase::HideTooltip()");
}
bool __fastcall StandBaseSetActive(cTSNHoodUserToolBase *, void *, uint32_t active)
{
    difftest::NotCounted notCounted;
    Log("cTSNHoodUserToolBase::SetActive(" + Hex(active & 0xff) + ")");
    return true;
}
void *const *BaseTable()
{
    static const cTSNHoodUserToolBase kProbe;
    return static_cast<void *const *>(VTableOf(&kProbe));
}

} // namespace

// The names of the highlights are strings the game makes when it starts.
class StyleNames {
public:
    explicit StyleNames(difftest::Context &ctx) : mNames(ctx.image.At<cRZString>(0x10dcb0c))
    {
        std::memcpy(mSaved, mNames, sizeof mSaved);
        int i = 0;
        for (const char *const name : {"ResidentialLotHighlight", "CommunityLotHighlight", "DormLotHighlight", "NotOKLotHighlight"})
            new (&mNames[i++]) cRZString(name);
    }
    ~StyleNames()
    {
        for (int i = 0; i < 4; ++i) mNames[i].~cRZString();
        std::memcpy(mNames, mSaved, sizeof mSaved);
    }

private:
    cRZString *mNames;
    uint8_t mSaved[4 * sizeof(cRZString)];
};

struct ToolStands::Patches {
    StyleNames styleNames;
    explicit Patches(difftest::Context &ctx) : styleNames(ctx) {}
    shape::CodePatch choice{0x79b239u, Code(&StandChoiceDialog)};
    shape::CodePatch ourChoice{const_cast<uint8_t *>(&cTSWinProcMergeMoveInChoiceDialog_Constructor), Code(&StandChoiceDialog)};
    shape::CodePatch progress{0x79ae17u, Code(&StandProgressDialog)};
    shape::CodePatch ourProgress{const_cast<uint8_t *>(&cTSWinProcModalProgressDialog_Constructor), Code(&StandProgressDialog)};
    shape::StandIn loadImage{0x743877, &ui_image::LoadUIImageResource, &StandLoadImage};
    shape::StandIn money{0x743c47, &UIMakeMoneyString, &StandMoney};
    shape::StandIn option{0xb394b0, &appinit::IsOptionSet, &StandIsOptionSet};
    shape::StandIn optionText{0x1d0c00, &appinit::GetAppOptionText, &StandOptionText};
    shape::StandIn wordWidth{0x7432c8, &ui_text::LongestWordWidth, &StandWordWidth};
    shape::StandIn familyOfNeighbor{0x54a5e0, &FamilyOfNeighbor, &StandFamilyOfNeighbor};
    shape::StandIn slotValue{0x55d500, &GetNeighborhoodInfoSlotValue, &StandSlotValue};
    shape::StandIn settings{0x1cbaf3, &AcquireSettingsService, &StandSettings};
    shape::StandIn watchRestart{0x1c95ec, &cRZStopwatch::Restart, &StandWatchRestart};
    shape::StandIn watchStop{0x1c9842, &cRZStopwatch::Stop, &StandWatchStop};
    shape::StandIn watchRuns{0x1c95cf, &cRZStopwatch::IsRunning, &StandWatchRuns};
    shape::StandIn watchElapsed{0x1c9256, &cRZStopwatch::Elapsed, &StandWatchElapsed};
    shape::StandIn lotDrag{0x79ab67, &cTSNHoodUserToolBase::HandleLotDragFlag, &StandHandleLotDragFlag};
    shape::StandIn hideTooltip{0x79a006, shape::VirtualMemberCode(&cTSNHoodUserToolBase::HideTooltip, BaseTable()),
                               &StandBaseHideTooltip};
    shape::StandIn setActive{0x799ab3, shape::VirtualMemberCode(&cTSNHoodUserToolBase::SetActive, BaseTable()),
                             &StandBaseSetActive};
};

ToolStands::ToolStands(difftest::Context &ctx) : patches(std::make_unique<Patches>(ctx)) {}
ToolStands::~ToolStands() = default;

} // namespace move_in_test
