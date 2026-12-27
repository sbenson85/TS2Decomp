// cTSUICASComponentBabyMaker (src/ui/cTSUICASComponentBabyMaker.h).
#include "ui/cTSUICASComponentBabyMaker.h"

#include "cas/BodyPartIds.h"
#include "cas/OutfitHelpers.h" // BodyPartSystem
#include "cas/cTSSimOutfitData.h"
#include "gz/cGZTimerService.h"
#include "gz/cIGZCOM.h"
#include "ifaces/GscObjectTable.h"
#include "misc/Quaternion.h"
#include "misc/UtilitiesC.h" // GetCachedSingletonB
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZRandom.h"
#include "rz/cRZUnknownList.h"
#include "sg/SGUtilities.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "simantics/ServiceRefVector.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSGeneticsManager.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ts/cTSString.h"
#include "ui/UINameText.h"
#include "ui/cIGZWinGrid.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIBridge.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUISimEditor.h"
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSWinPersonHead.h"
#include "ui/cTSWinSceneDBShape.h"

#include <list>

#pragma comment(linker, "/alternatename:_ts2_BabyMaker_vftable=??_7cTSUICASComponentBabyMaker@nTSUICAS@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_BabyMaker_handler_vftable=??_7cTSUICASComponentBabyMaker@nTSUICAS@@6BcITSUIWinHandler@@@")
#pragma comment(linker, "/alternatename:_ts2_BabyMaker_component_vftable=??_7cTSUICASComponentBabyMaker@nTSUICAS@@6BcITSUICASComponent@1@@")
#pragma comment(linker, "/alternatename:_ts2_BabyMaker_filter_vftable=??_7cTSUICASComponentBabyMaker@nTSUICAS@@6BcIGZWinMessageFilter@@@")
#pragma comment(linker, "/alternatename:_ts2_BabyMaker_maker_vftable=??_7cTSUICASComponentBabyMaker@nTSUICAS@@6B@")

extern "C" const OwnedVTable ts2_BabyMaker_vftable;
extern "C" const OwnedVTable ts2_BabyMaker_handler_vftable;
extern "C" const OwnedVTable ts2_BabyMaker_component_vftable;
extern "C" const OwnedVTable ts2_BabyMaker_filter_vftable;
extern "C" const OwnedVTable ts2_BabyMaker_maker_vftable;

namespace nTSUICAS {

using namespace nTSCASCore;

namespace {

constexpr float kViewZoom = 10.0f; // cITSWinPersonHead's slot 10
constexpr uint32_t kShownOutfit = 0x2f; // every part (PartType) but the bottom
constexpr float kUpAxis[3] = {0.0f, 0.0f, 1.0f};
constexpr uint32_t kSkippedNodes = 0xf; // the flag of nodes a search leaves out

constexpr uint32_t kYesNoDialog = 0x30003;
constexpr uint32_t kAnsweredNo = 0x53018149;

// The question whether to give the child up.
struct CancelText : cTSString {
    enum Entry : uint16_t { kTitle = 2, kQuestion = 0xe };
    static constexpr uint16_t kTable = 0x83;
    static constexpr uint32_t kGroup = 0x7f549c7f;

    explicit CancelText(Entry entry) { Construct(kTable, entry, kGroup, kStringTableType); }
};

// The person data of a Sim's age and gender (0 for a man), and the ages of those that can be parents.
constexpr uint32_t kAgeData = 0x3a;
constexpr uint32_t kGenderData = 0x41;
constexpr uint16_t kFirstAdultAge = 19;
constexpr uint16_t kLastAdultAge = 50;

cITSPerson *FindSim(ifaces::GscObjectTable *objects, uint32_t simId)
{
    return static_cast<cITSPerson *>(objects->FindObjectByHandle(simId));
}

cITSObjectSelector *DefinitionOf(cITSPerson *sim) { return As<cITSObjectSelector>(sim->GetSimObject()->GetObjectInfo()); }

// The group of what the Sim's character file holds.
uint32_t CharacterGroup(cITSPerson *sim) { return DefinitionOf(sim)->GetSourceFileRef()->GetGroup(); }

const char *SkeletonOfAge(uint32_t age)
{
    if (age == kEditorToddler) return "puskel";
    return age == kEditorChild ? "cuskel" : "auskel";
}

// The CAS ids of the family's men or women who are adults, but for the child.
std::list<uint32_t> FindParents(cIGZUnknownList *family, bool men, uint32_t child)
{
    std::list<uint32_t> parents;
    const uint32_t count = family->Size();
    for (uint32_t i = 0; i < count; ++i) {
        cRZAutoRefCount<cITSPerson> sim;
        if (!family->GetItem(i, cITSPerson::kIid, sim.AsPPVoid())) continue;
        const auto age = static_cast<uint16_t>(sim->GetPersonData(kAgeData, 1));
        const auto gender = static_cast<uint16_t>(sim->GetPersonData(kGenderData, 1));
        if (age < kFirstAdultAge || age > kLastAdultAge || !sim->IsHuman()) continue;
        const uint32_t id = DefinitionOf(sim.Get())->GetGUID();
        if (id != child && gender == (men ? 0 : 1)) parents.push_back(id);
    }
    return parents;
}

void ReadFullName(cITSPerson *sim, cRZString *out)
{
    cRZString first, last;
    if (!DefinitionOf(sim)->CopyCatalogName(&first)) return;
    DefinitionOf(sim)->CopyCatalogDescription(&last);
    out->Copy(*ui_text::JoinFullName(&first, &last));
}

} // namespace

const void *cTSUICASComponentBabyMaker::OwnVTable() { return &ts2_BabyMaker_vftable; }
const void *cTSUICASComponentBabyMaker::OwnHandlerVTable() { return &ts2_BabyMaker_handler_vftable; }
const void *cTSUICASComponentBabyMaker::OwnComponentVTable() { return &ts2_BabyMaker_component_vftable; }
const void *cTSUICASComponentBabyMaker::OwnFilterVTable() { return &ts2_BabyMaker_filter_vftable; }
const void *cTSUICASComponentBabyMaker::OwnMakerVTable() { return &ts2_BabyMaker_maker_vftable; }

cITSUICASComponent *__cdecl cTSUICASComponentBabyMaker::Create() { return new cTSUICASComponentBabyMaker; }

cTSUICASComponentBabyMaker::cTSUICASComponentBabyMaker() {}

cTSUICASComponentBabyMaker::~cTSUICASComponentBabyMaker() noexcept {}

bool cTSUICASComponentBabyMaker::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != cITSUICASBabyMaker::kIid) return cTSUICASComponent::QueryInterface(riid, ppv);
    if (!ppv) return false;
    *ppv = static_cast<cITSUICASBabyMaker *>(this);
    cTSUICASComponentBabyMaker::AddRef();
    return true;
}

// ---- the panel ----

bool cTSUICASComponentBabyMaker::Init(cITSUISimEditor *editor)
{
    using Panel = cTSUICASComponentBabyMaker;
    constexpr auto kOnGenderTab = static_cast<cTSUIButtonHandler>(&Panel::OnGenderTab);
    constexpr auto kOnAgeTab = static_cast<cTSUIButtonHandler>(&Panel::OnAgeTab);

    cTSUICASComponent::Init(editor);

    AddTabGroup(&mGenderTabs);
    mGenderTabs.Init(Self(), this, kMaleTab, 2, kMaleTab);
    mGenderTabs.SetHandlers(kMaleTab, kOnGenderTab, kOnGenderTab);
    mGenderTabs.SetHandlers(kFemaleTab, kOnGenderTab, kOnGenderTab);

    AddTabGroup(&mAgeTabs);
    mAgeTabs.Init(Self(), this, kFirstAgeTab, kAgeTabCount, kFirstAgeTab + kEditorAdult);
    for (uint32_t age = 0; age < kAgeTabCount; ++age) mAgeTabs.SetHandlers(kFirstAgeTab + age, kOnAgeTab, kOnAgeTab);

    mButtonHandlers[kMakeButton] = static_cast<cTSUIButtonHandler>(&Panel::MakeChild);
    mButtonHandlers[kCancelButton] = static_cast<cTSUIButtonHandler>(&Panel::OnCancel);
    mButtonHandlers[kAcceptButton] = static_cast<cTSUIButtonHandler>(&Panel::OnAccept);

    SetUpView(kChildView);
    SetUpView(kFirstParentView);
    SetUpView(kSecondParentView);

    if (GetChildInterfaceRecursive(kFirstParentGrid, cIGZWinGrid::kIID, mFirstParentGrid.AsPPVoid()))
        SetUpGrid(mFirstParentGrid.Get());
    if (GetChildInterfaceRecursive(kSecondParentGrid, cIGZWinGrid::kIID, mSecondParentGrid.AsPPVoid()))
        SetUpGrid(mSecondParentGrid.Get());
    return true;
}

bool cTSUICASComponentBabyMaker::Shutdown()
{
    mChildDNA = nullptr;
    mFirstParentGrid = nullptr;
    mSecondParentGrid = nullptr;
    mSimOfButton.clear();
    mParentFaces.clear();
    return cTSUICASComponent::Shutdown();
}

bool cTSUICASComponentBabyMaker::Open()
{
    if (!IsActive()) {
        for (const uint32_t id : {kChildView, kFirstParentView, kSecondParentView}) {
            cRZAutoRefCount<cITSWinSceneDBShape> view;
            if (GetChildInterfaceRecursive(id, cITSWinSceneDBShape::kIid, view.AsPPVoid())) view->ResetRotation();
        }
        mSimOfButton.clear();
        mPendingThumbnails.clear();
        if (mFirstParentGrid) FillParentGrid(mFirstParentGrid.Get(), true, kFirstParentButtons);
        if (mSecondParentGrid) FillParentGrid(mSecondParentGrid.Get(), false, kSecondParentButtons);
        mDrawsGender = true;
        SetVisible(true);
        const uint32_t age = mSimEditor->GetAgeCode();
        if (age < kAgeTabCount) mAgeTabs.Select(kFirstAgeTab + age, true, false);
        SetItemsChanged(true);
        mFaceName.Sprintf("%d", mChild);
    }
    MakeChild(kMakeButton);
    return cTSUICASComponent::Open();
}

bool cTSUICASComponentBabyMaker::Close()
{
    Hide();
    mImages.clear();
    mParentFaces.clear();
    return cTSUICASComponent::Close();
}

void cTSUICASComponentBabyMaker::OnCancel(uint32_t)
{
    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    const CancelText title(CancelText::kTitle);
    const CancelText question(CancelText::kQuestion);
    if (toolbar->ShowDialog(&question.mString, &title.mString, kYesNoDialog, 0, nullptr) == kAnsweredNo) return;
    mSimEditor->OnCoveringPanelClosed(0, 1);
    Close();
}

void cTSUICASComponentBabyMaker::OnAccept(uint32_t)
{
    mSimEditor->QueueEvent(cTSUISimEditor::kDoneCreateBaby, 0);
    mSimEditor->OnCoveringPanelClosed(1, 0);
    Close();
}

// ---- the parents ----

void cTSUICASComponentBabyMaker::FillParentGrid(cIGZWinGrid *grid, bool men, uint32_t firstButton)
{
    cITSUIServiceManager *const services = GetUIServiceManager();
    if (!grid || !services || !services->GetService3()) return;
    auto *const pictures = static_cast<cITSUIThumbnailService *>(services->GetService3());
    cITSGlobals *const globals = TSGlobals();

    const cRZAutoRefCount<cIGZUnknownList> family(new cRZUnknownList);
    if (static_cast<cITSUIBridge *>(globals->GetUIBridge())->ListFamilyOnLot(family.Get()) == 0) return;
    const std::list<uint32_t> parents = FindParents(family.Get(), men, mChild);

    grid->ClearAllCells();
    int32_t column = 0;
    int32_t row = 0;
    uint32_t index = 0;
    for (const uint32_t id : parents) {
        const uint32_t button = index++ | firstButton;
        mSimOfButton[button] = id;
        const uint32_t scriptId = mProperties.GetNumber("kParentThumbnailScriptId", true);

        cRZAutoRefCount<cITSUIThumbnailFactoryCASContext> context;
        GZCOM()->GetClassObject(cITSUIThumbnailFactoryCASContext::kClassId, cITSUIThumbnailFactoryCASContext::kIid,
                                context.AsPPVoid());
        if (mProperties.Has("kCASThumbnailSaveAndRestoreBPS"))
            context->SetKeepBody(mProperties.GetBool("kCASThumbnailSaveAndRestoreBPS"));
        context->SetThumbnailId(id);
        cRZAutoRefCount<cIGZBuffer> picture;
        pictures->GetSimThumbnail(id, cIGZBuffer::kIid, picture.AsPPVoid());

        cRZString name;
        if (cITSPerson *const sim = FindSim(globals->GetObjectTable(), id)) ReadFullName(sim, &name);

        clothing::WindowRef window;
        const bool isChosen = id == mFirstParent || id == mSecondParent;
        AddThumbnail(&name, button, true, isChosen, scriptId, window.AsPPVoid(), context.Get(), &name, 0xffff, picture.Get(),
                     false);
        SetButtonHandler(button, static_cast<cTSUIButtonHandler>(&cTSUICASComponentBabyMaker::OnParentButton));
        if (!window) continue;

        SetUserDataOfTree(window.Get(), GetWindow());
        grid->SetColumnWidth(column, 1, window->GetWidth());
        grid->SetRowHeight(row, 1, window->GetHeight());
        grid->SetCellWindow(column, row, As<cIGZWin>(window.Get()), true, true, 1);
        ++column;
        if (static_cast<uint32_t>(column) >= mProperties.GetNumber("kParentGridNumColumns", false)) {
            column = 0;
            ++row;
        }
    }
}

// Only the button of the Sim stays down.
void cTSUICASComponentBabyMaker::MarkParent(cIGZWinGrid *grid, uint32_t firstButton, uint32_t simId)
{
    if (!grid) return;
    const uint32_t count = mProperties.GetNumber("kParentGridNumPerPage", false);
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t id = i | firstButton;
        const auto sim = mSimOfButton.find(id);
        if (sim == mSimOfButton.end()) continue;
        cRZAutoRefCount<cIGZWinBtn> button;
        if (!grid->GetWindow()->GetChildInterfaceRecursive(id, cIGZWinBtn::kIID, button.AsPPVoid())) continue;
        const bool isChosen = sim->second == simId;
        if (button->IsOn() == isChosen) continue;
        if (isChosen) button->SetOn();
        else button->SetOff();
    }
}

void cTSUICASComponentBabyMaker::SetFirstParent(uint32_t simId)
{
    mFirstParent = simId;
    MarkParent(mFirstParentGrid.Get(), kFirstParentButtons, simId);
    ShowFirstParent(simId);
}

void cTSUICASComponentBabyMaker::SetSecondParent(uint32_t simId)
{
    mSecondParent = simId;
    MarkParent(mSecondParentGrid.Get(), kSecondParentButtons, simId);
    ShowSecondParent(simId);
}

void cTSUICASComponentBabyMaker::OnParentButton(uint32_t buttonId)
{
    const bool isFirst = (buttonId & kFirstParentButtons) == kFirstParentButtons;
    if (!isFirst && (buttonId & kSecondParentButtons) != kSecondParentButtons) return;
    const auto button = mSimOfButton.find(buttonId);
    if (button == mSimOfButton.end()) return;

    const uint32_t chosen = button->second;
    const uint32_t previous = isFirst ? mFirstParent : mSecondParent;
    if (isFirst) SetFirstParent(chosen);
    else SetSecondParent(chosen);
    if (chosen != previous) MakeChild(kMakeButton);
}

void cTSUICASComponentBabyMaker::ShowFirstParent(uint32_t simId) { ShowSim(simId, kFirstParentView, false); }

void cTSUICASComponentBabyMaker::ShowSecondParent(uint32_t simId) { ShowSim(simId, kSecondParentView, false); }

// ---- the child ----

void cTSUICASComponentBabyMaker::SetChild(uint32_t simId, nTSGenetics::cITSSimDNA *dna)
{
    mChild = simId;
    mChildDNA = dna;
    ShowSim(simId, kChildView, true);
}

void cTSUICASComponentBabyMaker::KeepFaceLoaded(cITSPerson *parent)
{
    const Key key{cTSBodyPartData::kResourceType, CharacterGroup(parent), 1, 0};
    if (mParentFaces.find(key) != mParentFaces.end()) return;
    cRZAutoRefCount<cITSBodyPartData> face;
    clothing::PersistSystem()->GetResource(&key.type, cITSBodyPartData::kInterfaceId, face.AsPPVoid(), 0, 0);
    mParentFaces[key] = face;
}

// The first child is a boy or a girl at random; for the next ones the tabs decide.
void cTSUICASComponentBabyMaker::MakeChild(uint32_t)
{
    cITSGlobals *const globals = TSGlobals();
    auto *const genetics = static_cast<nTSGenetics::cITSGeneticsManager *>(globals->GetGeneticsManager());
    ifaces::GscObjectTable *const objects = globals->GetObjectTable();
    if (!objects || !genetics) return;

    cRZAutoRefCount<cIGZTimerService> timer;
    QueryServiceInto<cGZTimerService::kServiceId, cIGZTimerService::kIid>(timer.AsPPVoid());
    cRZRandom random;
    random.ConstructAt(0xffffffffu, 0x5f2ddd); // from the time, should the game's timer be missing
    if (timer) random.Seed(timer->GetTime());
    if (mDrawsGender) {
        const bool isMale = random.RandomUint32Uniform(2) == 0;
        mGenderTabs.Select(isMale ? kMaleTab : kFemaleTab, true, false);
        mSimEditor->SetGenderCode(isMale);
        mDrawsGender = false;
    }

    cITSCASBodyPartSystem *const bodyParts = BodyPartSystem();
    bodyParts->ClearStacks();
    bodyParts->SetAge(1);

    cITSPerson *const first = FindSim(objects, mFirstParent);
    cITSPerson *const second = FindSim(objects, mSecondParent);
    cITSPerson *const child = FindSim(objects, mChild);
    if (!first || !second || !child) return;

    KeepFaceLoaded(first);
    KeepFaceLoaded(second);
    genetics->Breed(nTSGenetics::kHuman, first->GetSimRow(), second->GetSimRow(), child->GetSimRow(), mFaceName.ToChar(),
                    false);
    bodyParts->ApplyAllPasses(GetEditedPartKind(), GetEditedPartSubKind(), 1, 0);
    bodyParts->AddMorph(mFaceName.ToChar(), 1.0f, 1);
    mSimEditor->SetChildDNA(mChildDNA);
    ShowSim(mChild, kChildView, true);
}

void cTSUICASComponentBabyMaker::RefreshChild()
{
    SetItemsChanged(true);
    mSimEditor->Refresh(true, true);
    ShowSim(mChild, kChildView, true);
}

void cTSUICASComponentBabyMaker::OnGenderTab(uint32_t tabId)
{
    if (mGenderTabs.GetSelected() != tabId) return;
    mSimEditor->SetGenderCode(tabId == kMaleTab);
    RefreshChild();
}

void cTSUICASComponentBabyMaker::OnAgeTab(uint32_t tabId)
{
    if (mAgeTabs.GetSelected() != tabId) return;
    const uint32_t age = tabId - kFirstAgeTab;
    if (age < kAgeTabCount) mSimEditor->SetAgeCode(age);
    RefreshChild();
}

// ---- the views ----

void cTSUICASComponentBabyMaker::SetUpView(uint32_t viewId)
{
    ifaces::cIGZWin *const window = GetChildWindowFromIDRecursive(viewId);
    if (!window) return;
    cRZAutoRefCount<cITSWinPersonHead> sim;
    cRZAutoRefCount<cITSWinSceneDBShape> view;
    if (!window->QueryInterface(cITSWinSceneDBShape::kIid, view.AsPPVoid()) ||
        !window->QueryInterface(cITSWinPersonHead::kIID, sim.AsPPVoid()))
        return;
    view->LoadLighting("CASUIMAB");
    view->InitAnimation(nullptr);
    sim->SetCameraAngle(kViewZoom);
    view->ScaleLightIntensities(1.0f);
    view->SetRotationControl(true, false, mProperties.GetFloat("kUpAxisRotationSpeed"), 1.0f);
}

void cTSUICASComponentBabyMaker::ShowSim(uint32_t simId, uint32_t viewId, bool withFace)
{
    cITSGlobals *const globals = TSGlobals();
    if (!globals || !globals->GetObjectTable()) return;
    cITSPerson *const sim = FindSim(globals->GetObjectTable(), simId);
    ifaces::cIGZWin *const window = GetChildWindowFromIDRecursive(viewId);
    if (!sim || !window) return;

    cRZAutoRefCount<cITSWinPersonHead> head;
    cRZAutoRefCount<cITSWinSceneDBShape> view;
    window->QueryInterface(cITSWinPersonHead::kIID, head.AsPPVoid());
    window->QueryInterface(cITSWinSceneDBShape::kIid, view.AsPPVoid());
    if (!head || !view) return;

    head->SetPersonOutfit(sim, kShownOutfit);
    const float angle = mProperties.GetFloat("kZAxisRotation");
    if (angle != 0.0f) {
        const math::Quaternion rotation = math::Quaternion::FromAxisHalfAngle(kUpAxis, angle * 0.5f);
        view->SetViewerRotation(&rotation.x);
    }
    if (withFace) PutFaceOn(sim, view.Get());
}

// The model wears the face its outfit was saved with: the one the body part system has now goes in its place.
void cTSUICASComponentBabyMaker::PutFaceOn(cITSPerson *sim, cITSWinSceneDBShape *view)
{
    using nGZSceneGraph::cICompositionTreeNode;
    using nGZSceneGraph::cIShape;
    using nGZSceneGraph::cIShapeRefNode;

    cITSCASBodyPartSystem *const bodyParts = BodyPartSystem();
    const Key key{cTSSimOutfitData::kClassId, CharacterGroup(sim), 1, 0};
    cRZAutoRefCount<cITSSimOutfitData> outfit;
    clothing::PersistSystem()->GetResource(&key.type, cITSSimOutfitData::kInterfaceId, outfit.AsPPVoid(), 0, 0);
    cRZAutoRefCount<cIShapeRefNode> shown;
    if (!outfit || !view->QueryShapeInterface(cIShapeRefNode::kIid, shown.AsPPVoid())) return;

    cRZAutoRefCount<cICompositionTreeNode> skeleton;
    nGZSceneGraph::FindNodeOfKindByName(SkeletonOfAge(GetEditedPartKind()), shown.Get(), kSkippedNodes,
                                        cICompositionTreeNode::kIid, skeleton.AsPPVoid());
    if (!skeleton) return;
    const cRZAutoRefCount<cICompositionTreeNode> model(skeleton->GetParent());
    nGZSceneGraph::UndoSkinsWithWord(model.Get(), kSkinWordFace);

    const auto putOn = [&](cIShape *shape) {
        outfit->AttachSkin(model.Get(), skeleton.Get(), shape, kSkinWordFace, SkinNameOf(kBodyPartFace), false);
    };
    const cRZAutoRefCount<cIShape> face(
        static_cast<cIShape *>(bodyParts->GetPart(GetEditedPartKind(), GetEditedPartSubKind(), kBodyPartFace)));
    cRZAutoRefCount<cIShape> ownFace; // a copy, which the skins may change
    face->Clone(1, cIShape::kIid, ownFace.AsPPVoid(), nullptr);
    putOn(ownFace.Get());

    ServiceRefVector linked{};
    bodyParts->CollectLinkedParts(GetEditedPartKind(), GetEditedPartSubKind(), kBodyPartFace, &linked, nullptr, nullptr);
    for (void **at = linked.mFirst; at != linked.mLast; ++at) putOn(static_cast<cIShape *>(*at));
    linked.ReleaseAndFree();
}

// ---- the game's RVA ----

bool __fastcall cTSUICASComponentBabyMakerAdapters::QueryInterface(cTSUICASComponentBabyMaker *self, void *, uint32_t riid,
                                                                   void **ppv)
{
    return self->cTSUICASComponentBabyMaker::QueryInterface(riid, ppv);
}

} // namespace nTSUICAS
