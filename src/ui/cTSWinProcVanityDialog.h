#pragma once
#include "cas/cTSCASSystem.h" // SkinKey
#include "game/owned.h"
#include "gz/PadSlots.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ui/cITSUICASComponentOverlays.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSWinProcBaseObjectDialog.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <set>
#include <vector>

class cIGZWinBtn;
class cITSFamily;
class cITSPerson;
class cITSWinPersonHead;
class cTSObject;

namespace ifaces {
class cIGZWin;
}
namespace nGZSceneGraph {
class cICompositionTreeNode;
}
namespace nTSCASCore {
class cITSCASBodyPartSystem;
class cITSSimOutfitData;
}

namespace vanity {

// The sim editor the Create-a-Sim panels work on (cITSUISimEditor, iid 0x4bb92320, COM class 0xaceca13c, 95 slots).
// Only the slots the vanity dialog calls are named; the runs between them are padding.
namespace simeditor {
struct Changes : padslots::PurePadAfter<cIGZUnknown, 6> {
    virtual uint32_t GetChanges() = 0; // slot 9: not 0 when the edited look differs from the shown one
};
struct ChangesShown : padslots::PurePadAfter<Changes, 1> {
    virtual void ClearChanged() = 0; // slot 11
};
struct OutfitSetter : padslots::PurePadAfter<ChangesShown, 8> {
    virtual void SetOutfit(nTSCASCore::cITSSimOutfitData *outfit) = 0; // slot 20
};
struct AgeCode : padslots::PurePadAfter<OutfitSetter, 3> {
    virtual uint32_t GetAgeCode() = 0; // slot 24: what the body part system calls the age (4: elder)
};
struct GenderCode : padslots::PurePadAfter<AgeCode, 1> {
    virtual uint32_t GetGenderCode() = 0; // slot 26
};
struct OutfitGetter : padslots::PurePadAfter<GenderCode, 4> {
    virtual nTSCASCore::cITSSimOutfitData *GetOutfit() = 0; // slot 31
};
struct HairTone : padslots::PurePadAfter<OutfitGetter, 1> {
    virtual const cGZPersistResourceKey *GetHairTone() = 0; // slot 33
};
struct SkinTone : padslots::PurePadAfter<HairTone, 2> {
    virtual const cGZPersistResourceKey *GetSkinTone() = 0; // slot 36
};
struct HairKeys : padslots::PurePadAfter<SkinTone, 19> {
    virtual const cGZPersistResourceKey *GetHairKey(uint32_t category) = 0; // slot 56: one per outfit category index
    virtual void LoadParts(nTSCASCore::cITSSimOutfitData *outfit) = 0;      // slot 57
};
struct ActiveCategory : padslots::PurePadAfter<HairKeys, 4> {
    virtual uint32_t GetCategory() = 0;              // slot 62: an outfit category index
    virtual void SetCategory(uint32_t category) = 0; // slot 63
};
struct AllCategories : padslots::PurePadAfter<ActiveCategory, 1> {
    virtual void SetAllCategories(bool all) = 0; // slot 65: a change goes to every category
};
struct Window : padslots::PurePadAfter<AllCategories, 11> {
    virtual void SetWindow(ifaces::cIGZWin *window) = 0; // slot 77
};
} // namespace simeditor

class cITSUISimEditor : public simeditor::Window {
public:
    static constexpr uint32_t kIid = 0x4bb92320;
    static constexpr uint32_t kClassId = 0xaceca13c;
};

// One panel of Create-a-Sim content (nTSUICAS::cITSUICASComponent, iid 0x4bb92321, 22 slots).
namespace component {
struct Editor : cIGZUnknown {
    virtual void SetEditor(cITSUISimEditor *editor) = 0; // slot 3
};
struct Activation : padslots::PurePadAfter<Editor, 1> {
    virtual void Refresh(uint32_t force) = 0;    // slot 5
    virtual void Activate() = 0;                 // slot 6
    virtual void Deactivate() = 0;               // slot 7
    virtual void NotifyChange(uint32_t what) = 0; // slot 8: param2 of kCommandComponentChange, or kHairColorChange
};
} // namespace component

class cITSUICASComponent : public padslots::PurePadAfter<component::Activation, 1> {
public:
    static constexpr uint32_t kIid = 0x4bb92321;
    static constexpr uint32_t kHairColorChange = 8;

    virtual ifaces::cIGZWin *GetWindow() = 0; // slot 10
};

using nTSUICAS::cITSUICASComponentOverlays;

} // namespace vanity

// 0x54b0d0 (__cdecl): the person's monster flags (person data 0x54) have bit 0x100, which takes the hair tab from the
// dialog. False without a person. Which sims carry the bit is not known.
bool __cdecl HasFixedHair(cITSPerson *person);

// What SelectTab runs over the tab buttons (0x6d5f18): the button whose window has the selected id is switched on, the
// others off.
struct VanityTabSelector {
    uint32_t mSelected;

    void operator()(cIGZWinBtn *button) const; // 0x6d5f18
};

// cTSWinProcVanityDialog (0xcc bytes; RVAs 1.18.0.187): the dialog a vanity or a mirror opens to change a sim's
// appearance: hair, makeup, facial hair and jewelry, per outfit category. A compact form (mCompact) has six plain
// panels instead of the tabs.
//   +0x00 cRZWinProc4 (game vtable 0xdeddbc, 38 slots)
//   +0x08 cITSObjectDialog (game vtable 0xdede58, 13 slots)
//
// A real class: the constructor, the destructor and every slot body of its own are hooked to ours. The bodies folded
// with other classes' (GetState 0x155e40, GetTarget 0x254fd0, the two nops, AddRef, Release) are ours in our tables and
// are not hooked.
class cTSWinProcVanityDialog : public cRZWinProc4, public cITSObjectDialog {
public:
    static constexpr uint32_t kSize = 0xcc;
    static constexpr uint32_t kOriginalVTable = 0xdeddbc;
    static constexpr uint32_t kOriginalFaceVTable = 0xdede58;

    static constexpr uint32_t kScriptInstance = 0x8c159280;
    static constexpr uint32_t kCompactScriptInstance = 0x8c159286;

    // OnCommand: param1.
    static constexpr uint32_t kCommandButtonClick = 0x287259f6;
    static constexpr uint32_t kCommandButtonHeld = 0x287259f8; // param3: pressed or let go
    static constexpr uint32_t kCommandHeadChange = 0x4ea5bac5;
    static constexpr uint32_t kCommandComponentChange = 0xaea5b721;

    // The buttons.
    static constexpr uint32_t kButtonAccept = 0xa000;
    static constexpr uint32_t kButtonCancel = 0xa001;
    static constexpr uint32_t kButtonRotateRight = 0x2cafb772;
    static constexpr uint32_t kButtonRotateLeft = 0x4cafb7aa;
    static constexpr uint32_t kButtonZoomOut = 0x2d486ac2;
    static constexpr uint32_t kButtonZoomIn = 0x2d486acd;
    static constexpr uint32_t kFirstHairColorButton = 0x8800; // five; their captions are hair colour GUIDs
    static constexpr uint32_t kElderHairColorButton = 0x8804;
    static constexpr uint32_t kHairColorButtonCount = 5;
    static constexpr uint32_t kFirstJewelryButton = 0x6600; // five
    static constexpr uint32_t kJewelryButtonCount = 5;
    // The outfit category buttons.
    static constexpr uint32_t kButtonEveryday = 0x921bfda1;
    static constexpr uint32_t kButtonFormal = 0x921bfda2;
    static constexpr uint32_t kButtonUnderwear = 0x921bfda3;
    static constexpr uint32_t kButtonSleepwear = 0x921bfda4;
    static constexpr uint32_t kButtonSwimwear = 0x921bfda5;
    static constexpr uint32_t kButtonAthletic = 0x921bfda6;
    static constexpr uint32_t kButtonOuterwear = 0x921bfdb0;
    static constexpr uint32_t kButtonAllCategories = 0x921bfdb1; // the two that switch between all categories and one
    static constexpr uint32_t kButtonOneCategory = 0x921bfdb2;

    // The tabs, with the overlay subtypes (and bins) each lists (SetUpTabs in LoadWindows, 0x6d783e). The names are the
    // script's captions.
    static constexpr uint32_t kTabHair = 0x4cedf125;
    static constexpr uint32_t kTabMakeup = 0x4cedf126;      // 2, 6, 7
    static constexpr uint32_t kTabCostumeMakeup = 0x4cedf127; // 4
    static constexpr uint32_t kTabHeadAccessories = 0x4cedf128; // 5
    static constexpr uint32_t kTabBeards = 0x4cedf129;      // 0, bin 2
    static constexpr uint32_t kTabEyebrows = 0x4cedf130;    // 1
    static constexpr uint32_t kTabStubble = 0x4cedf131;     // 0, bin 1
    static constexpr uint32_t kTabJewelry = 0x4cedf132;     // mesh overlays, 8
    static constexpr uint32_t kCompactTab1 = 0x4cb80001;
    static constexpr uint32_t kCompactTab2 = 0x4cb80002;
    static constexpr uint32_t kCompactTab3 = 0x4cb80003;
    static constexpr uint32_t kCompactTab4 = 0x4cb80004;
    static constexpr uint32_t kCompactTab5 = 0x4cb80005;
    static constexpr uint32_t kCompactTab6 = 0x4cb80006;

    using IdList = std::list<uint32_t>;
    using IdSet = std::set<int>;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static cITSObjectDialog *__cdecl Create(); // 0x6d63bb: a new dialog's +0x08 face, not counted

    cTSWinProcVanityDialog();                    // 0x6d5caf
    ~cTSWinProcVanityDialog() noexcept override; // 0x6d5e06 (deleting destructor 0x6d5f46)

    cTSWinProcVanityDialog(const cTSWinProcVanityDialog &) = delete;
    cTSWinProcVanityDialog &operator=(const cTSWinProcVanityDialog &) = delete;

    // cIGZUnknown (both faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x6d8f99
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    // slot 3, 0x6d61d4: a tick turns and zooms the head while a button is held and shows what the components changed.
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override;
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x6da02d: takes the window
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x6da604: lets go of it all
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x6da486

    // slot 25, 0x6da19f: false without a window or for a button that is not the dialog's.
    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message);
    virtual void AddMakeupComponent(vanity::cITSUICASComponent *component); // slot 26, 0x6d60b2: once, given the editor
    // slot 27, 0x6d783e: the editor, the window from its script and its components, tabs and buttons, all with the wait
    // cursor on. True when the window took this as its procedure.
    virtual bool LoadWindows();
    virtual bool AcceptChanges();                     // slot 28, 0x6d8cc1: the edited look onto the sim; closes with 1
    virtual bool CancelChanges();                     // slot 29, 0x6d8c66: the old hair tone back; closes with 0
    virtual bool SelectTab(uint32_t tab);             // slot 30, 0x6d8f5f
    virtual bool ShowTab(uint32_t tab);               // slot 31, 0x6d6cbb: whether the tab's panel is there
    virtual bool HideTab(uint32_t tab);               // slot 32, 0x6d666c: the same; the editor goes back to everyday
    virtual bool RefreshHead();                       // slot 33, 0x6d9a89: the head view rebuilt from the edited parts
    // slot 34, 0x6d724d: whether the catalog has an overlay of one of the subtypes (and, unless empty, bins) for the sim.
    virtual bool HasCosmetics(const IdSet *subtypes, const IdSet *bins);
    virtual void SetUpCompactPanel(uint32_t panelId); // slot 35, 0x6d7740
    virtual bool ShowCompactPanel(uint32_t panelId, bool show); // slot 36, 0x6d5f73: whether it held a component
    // slot 37, 0x6d7557: whether the sim's family owns a mesh overlay of one of the bins.
    virtual bool HasFamilyJewelry(const IdSet *bins);

    // cITSObjectDialog (+8)
    void UnidentifiedObjectDialog3(uint32_t) override {}
    void UnidentifiedObjectDialog4(uint32_t) override {}
    void SetTarget(cTSObject *target) override;                 // slot 5, 0x6d8fde
    void Bind(cITSObjectHandle *object, const void *) override;   // slot 6, 0x6d936b: the sim to edit and its outfit
    uint32_t GetState() override { return mState; }           // slot 7 (folded 0x155e40)
    bool Show() override;                                     // slot 8, 0x6d9502: runs the dialog modally
    void Accept() override { mState = kClosed; }              // slot 9, 0x6d5f68
    void MarkClosed() override { mState = kClosed; }          // slot 10, 0x6d5f68
    cRZString &GetName() override;                            // slot 11, 0x6d645a: an empty static
    cTSObject *GetTarget() override { return mTarget; }         // slot 12 (folded 0x254fd0)

    // The outfit category buttons and the category indices they stand for (everyday for any other value).
    static uint32_t __stdcall CategoryOfButton(uint32_t button);   // 0x5f05af
    static uint32_t __stdcall ButtonOfCategory(uint32_t category); // 0x6d6401

    void AddJewelryComponent(vanity::cITSUICASComponent *component); // 0x6d6143: as AddMakeupComponent
    void SelectCategory(uint32_t button);                            // 0x6d64b4
    void ToggleAllCategories(uint32_t button);                       // 0x6d662d
    void UpdateCategoryButtons();                                    // 0x6d8ff2
    void ShowJewelry(uint32_t button);                               // 0x6d6968
    void ShowJewelryList(IdList subtypes, IdList bins);              // 0x6d9669: one list over the whole panel
    void ShowJewelryPair(IdList subtypes, IdList leftBins, IdList rightBins); // 0x6d9806: two lists side by side
    // 0x6d741b: the skins in the outfit's segment cover the sim's age and every later one (babies aside). False without an
    // outfit or its segment.
    bool HasSkinsForLaterAges();

    std::vector<cRZAutoRefCount<vanity::cITSUICASComponent>> mMakeupComponents;  // +0x0c
    std::vector<cRZAutoRefCount<vanity::cITSUICASComponent>> mJewelryComponents; // +0x18
    cRZAutoRefCount<vanity::cITSUICASComponent> mHairComponent;                  // +0x24
    cRZAutoRefCount<vanity::cITSUICASComponentOverlays> mFaceOverlays;        // +0x28: costume makeup, head accessories
    cRZAutoRefCount<vanity::cITSUICASComponentOverlays> mFacialHair;             // +0x2c: beards, eyebrows, stubble
    std::vector<cRZAutoRefCount<cIGZWinBtn>> mTabButtons;                        // +0x30
    uint32_t mCurrentTab = 0;                                                    // +0x3c
    cRZAutoRefCount<vanity::cITSUISimEditor> mEditor;                            // +0x40
    cRZAutoRefCount<cITSWinPersonHead> mHead;                                    // +0x44
    cRZAutoRefCount<cITSPerson> mPerson;                                         // +0x48
    cRZAutoRefCount<nTSCASCore::cITSSimOutfitData> mOutfit;                      // +0x4c
    cGZPersistResourceKey mOriginalHairTone{};                                   // +0x50
    nTSCASCore::SkinKey mFacialHairColor{};                                      // +0x60
    bool mOutfitFlag = true;     // +0x70: the outfit's slot 19 at Bind, put back with its slot 15 on closing
    bool mCompact = false;       // +0x71
    bool mHairAllowed = true;    // +0x72
    float mRotationSpeed = 0.0f; // +0x74: per tick, while a rotate button is held
    float mZoomSpeed = 0.0f;     // +0x78
    float mZoom = 1.0f;          // +0x7c
    cTSUIPropertyTable mProperties;         // +0x80
    cRZAutoRefCount<ifaces::cIGZWin> mWindow; // +0xa4
    bool mBusy = false;                     // +0xa8: Show is running
    uint32_t mState = kIdle;                // +0xac
    cTSObject *mTarget = nullptr; // +0xb0
    cIGZUnknown *mBoundObject = nullptr;    // +0xb4: the sim's object, not counted
    uint32_t mCategory = 0;                 // +0xb8: the outfit category index the jewelry goes to
    uint32_t mPreviousCategory = 0;         // +0xbc
    bool mAllCategories = true;             // +0xc0
    uint32_t mJewelryTab = kFirstJewelryButton; // +0xc4: one of the jewelry buttons
    cRZAutoRefCount<cIGZUnknown> mCosmeticsBin; // +0xc8: the bin HasCosmetics looks in (null: all); never set here

private:
    void TurnHead();
    void CreateEditor(nTSCASCore::cITSCASBodyPartSystem *bodyParts);
    bool LoadScriptWindow();
    void SetUpCompactPanels();
    void SetUpPanels();
    void SetUpHairColors(ifaces::cIGZWin *panel);
    void SetUpTabs();
    void ApplyLook();
    void ShowPerson();
    void AttachFace(nGZSceneGraph::cICompositionTreeNode *skeleton, uint32_t category);
    void OfferJewelry(vanity::cITSUICASComponentOverlays *list, const IdList &subtypes, const IdList &bins);
    cITSFamily *GetSimFamily();
};

static_assert(sizeof(cTSWinProcVanityDialog) == cTSWinProcVanityDialog::kSize, "cTSWinProcVanityDialog size");
static_assert(offsetof(cTSWinProcVanityDialog, mMakeupComponents) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcVanityDialog, mJewelryComponents) == 0x18, "layout");
static_assert(offsetof(cTSWinProcVanityDialog, mHairComponent) == 0x24, "layout");
static_assert(offsetof(cTSWinProcVanityDialog, mFaceOverlays) == 0x28, "layout");
static_assert(offsetof(cTSWinProcVanityDialog, mFacialHair) == 0x2c, "layout");
static_assert(offsetof(cTSWinProcVanityDialog, mTabButtons) == 0x30, "layout");
static_assert(offsetof(cTSWinProcVanityDialog, mCurrentTab) == 0x3c, "layout");
static_assert(offsetof(cTSWinProcVanityDialog, mEditor) == 0x40, "layout");
static_assert(offsetof(cTSWinProcVanityDialog, mHead) == 0x44, "layout");
static_assert(offsetof(cTSWinProcVanityDialog, mPerson) == 0x48, "layout");
static_assert(offsetof(cTSWinProcVanityDialog, mOutfit) == 0x4c, "layout");
static_assert(offsetof(cTSWinProcVanityDialog, mOriginalHairTone) == 0x50, "layout");
static_assert(offsetof(cTSWinProcVanityDialog, mFacialHairColor) == 0x60, "layout");
static_assert(offsetof(cTSWinProcVanityDialog, mOutfitFlag) == 0x70, "layout");
static_assert(offsetof(cTSWinProcVanityDialog, mCompact) == 0x71, "layout");
static_assert(offsetof(cTSWinProcVanityDialog, mHairAllowed) == 0x72, "layout");
static_assert(offsetof(cTSWinProcVanityDialog, mRotationSpeed) == 0x74, "layout");
static_assert(offsetof(cTSWinProcVanityDialog, mZoomSpeed) == 0x78, "layout");
static_assert(offsetof(cTSWinProcVanityDialog, mZoom) == 0x7c, "layout");
static_assert(offsetof(cTSWinProcVanityDialog, mProperties) == 0x80, "layout");
static_assert(offsetof(cTSWinProcVanityDialog, mWindow) == 0xa4, "layout");
static_assert(offsetof(cTSWinProcVanityDialog, mBusy) == 0xa8, "layout");
static_assert(offsetof(cTSWinProcVanityDialog, mState) == 0xac, "layout");
static_assert(offsetof(cTSWinProcVanityDialog, mTarget) == 0xb0, "layout");
static_assert(offsetof(cTSWinProcVanityDialog, mBoundObject) == 0xb4, "layout");
static_assert(offsetof(cTSWinProcVanityDialog, mCategory) == 0xb8, "layout");
static_assert(offsetof(cTSWinProcVanityDialog, mPreviousCategory) == 0xbc, "layout");
static_assert(offsetof(cTSWinProcVanityDialog, mAllCategories) == 0xc0, "layout");
static_assert(offsetof(cTSWinProcVanityDialog, mJewelryTab) == 0xc4, "layout");
static_assert(offsetof(cTSWinProcVanityDialog, mCosmeticsBin) == 0xc8, "layout");

extern "C" const uint8_t cTSWinProcVanityDialog_Constructor; // 0x6d5caf
extern "C" const uint8_t cTSWinProcVanityDialog_Destructor;  // 0x6d5e06

extern "C" const OwnedVTable ts2_cTSWinProcVanityDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcVanityDialog_face_vftable;
inline const void *cTSWinProcVanityDialog::OwnVTable() { return &ts2_cTSWinProcVanityDialog_vftable; }
inline const void *cTSWinProcVanityDialog::OwnFaceVTable() { return &ts2_cTSWinProcVanityDialog_face_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcVanityDialog.cpp): each runs the member qualified; the calls inside stay
// virtual, as the original's.
struct cTSWinProcVanityDialogAdapters {
    using Self = cTSWinProcVanityDialog;
    using Face = cITSObjectDialog;
    using Component = vanity::cITSUICASComponent;
    using IdList = Self::IdList;
    using IdSet = Self::IdSet;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static void __fastcall AddMakeupComponent(Self *self, void *, Component *component);
    static bool __fastcall LoadWindows(Self *self);
    static bool __fastcall AcceptChanges(Self *self);
    static bool __fastcall CancelChanges(Self *self);
    static bool __fastcall SelectTab(Self *self, void *, uint32_t tab);
    static bool __fastcall ShowTab(Self *self, void *, uint32_t tab);
    static bool __fastcall HideTab(Self *self, void *, uint32_t tab);
    static bool __fastcall RefreshHead(Self *self);
    static bool __fastcall HasCosmetics(Self *self, void *, const IdSet *subtypes, const IdSet *bins);
    static void __fastcall SetUpCompactPanel(Self *self, void *, uint32_t panelId);
    static bool __fastcall ShowCompactPanel(Self *self, void *, uint32_t panelId, bool show);
    static bool __fastcall HasFamilyJewelry(Self *self, void *, const IdSet *bins);
    static void __fastcall SetTarget(Face *face, void *, cTSObject *target);
    static void __fastcall Bind(Face *face, void *, cITSObjectHandle *object, const void *unused);
    static bool __fastcall Show(Face *face);
    static void __fastcall MarkClosed(Face *face);
    static cRZString *__fastcall GetName(Face *face);
    static void __fastcall AddJewelryComponent(Self *self, void *, Component *component);
    static void __fastcall SelectCategory(Self *self, void *, uint32_t button);
    static void __fastcall ToggleAllCategories(Self *self, void *, uint32_t button);
    static void __fastcall UpdateCategoryButtons(Self *self);
    static void __fastcall ShowJewelry(Self *self, void *, uint32_t button);
    static void __fastcall ShowJewelryList(Self *self, void *, IdList subtypes, IdList bins);
    static void __fastcall ShowJewelryPair(Self *self, void *, IdList subtypes, IdList leftBins, IdList rightBins);
    static bool __fastcall HasSkinsForLaterAges(Self *self);
    static void __fastcall SelectButton(const VanityTabSelector *selector, void *, cIGZWinBtn *button);
};
