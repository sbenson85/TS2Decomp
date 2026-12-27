#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "misc/ClassesRound4.h" // cITSUIService
#include "rz/MessageIdSet.h"
#include "rz/cRZString.h"
#include "ts/cTSEffectsManager.h" // cITSVisualEffect
#include "ts/cTSFamily.h"
#include "ui/SimEditorData.h"
#include "ui/SimEditorPanels.h"
#include "ui/cIGZWinMessageFilter.h"
#include "ui/cTSUISimEditorBase.h"
#include "ui/cTSUIWinHandler.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <map>
#include <unordered_map>
#include <vector>

class cIGZPersistResource;
namespace nTSCASCore {
class cITSSkinEntry;
}

// cTSUISimEditor (0x7b0 bytes; RVAs 1.18.0.187): Create-a-Sim. A window that holds a family of new Sims and shows either
// the family or one Sim with the panels that change it. It keeps undo steps for each Sim, and the lot behind the window
// acts out what happens (Event).
//   +0x000 cTSUIWinHandler (game vtable 0xddb6e8; its cITSUIWinHandler face at +0xf8, 0xddb9a0)
//   +0x168 cTSUISimEditorBase (0xddb9b8)
//   +0x198 cITSUIService (0xddbb38)
//   +0x19c cIGZWinMessageFilter (0xddbb54)
//   +0x1a0 cIGZMessageTarget2 (0xddbb68)
//
// A real class. The factory (0x5e0021) is the only way to one, so its hook puts every function here in effect.

// A window has a tick of its own (cGZWin::OnTick): the service's reaches the editor under another name.
class cTSUISimEditorService : public cITSUIService {
public:
    bool OnTick(uint32_t counter) override;
};

class cTSUISimEditor : public cTSUIWinHandler,
                       public cTSUISimEditorBase,
                       public cTSUISimEditorService,
                       public cIGZWinMessageFilter,
                       public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x7b0;

    enum Mode : uint32_t {
        kFamilyMode = 0,
        kYoungAdultMode = 1, // the University's: every Sim is a young adult with a last name of its own
    };

    // What the lot acts out: the constant of the main tree that stands for it is a property of the window's script,
    // "CASParamConstant_" and the event's name.
    enum Event : uint32_t {
        kTopClothingChanged = 0x0,
        kBottomClothingChanged = 0x1,
        kBodyClothingChanged = 0x2,
        kHairStyleChanged = 0x3,
        kAgeChanged = 0x4,
        kGenderChanged = 0x5,
        kEditSim = 0x6,
        kDoneEditSim = 0x7,
        kEditSimFace = 0x8,
        kDoneEditSimFace = 0x9,
        kSaveFamily = 0xa,
        kFamilyRelationshipsChanged = 0xb,
        kRotateSimClockwise = 0xc,
        kRotateSimCounterClockwise = 0xd,
        kRotateSimStop = 0xe,
        kSimRotated = 0xf,
        kPersonalityChanged = 0x10,
        kCreateBaby = 0x11,
        kDoneCreateBaby = 0x12,
        kUsedHeadBin = 0x13,
        kUsedSimBin = 0x14,
        kSimDeleted = 0x15,
        kZodiacChanged = 0x16,
        kCAPChangeCameraRequest = 0x17,
        kJewelryChangeCameraRequest = 0x1a,
    };
    struct QueuedEvent {
        uint32_t mEvent;
        uint32_t mObjectId; // the Sim's on the lot
        uint16_t mValue;
    };

    // The framework's messages the editor listens to. The first two come from the keyboard's turn keys.
    enum FrameworkMessage : uint32_t {
        kMsgStartTurning = 0x4d12e5f6, // data1: 1 clockwise, -1 the other way
        kMsgStopTurning = 0xad12e657,
        kMsgUndo = 0xcd3c5a8f,
        kMsgRedo = 0xcd3c5a97,
        kMsgDisplayModeChanged = 0x0dab45a0, // the script is loaded again
    };

    // What RandomizeSim draws again.
    enum RandomPart : uint32_t {
        kRandomSkinTone = 0x1,
        kRandomHairTone = 0x2,
        kRandomEyeColor = 0x4,
        kRandomHair = 0x8,
        kRandomClothes = 0x70,
        kRandomFace = 0x284, // the eyes' colour with it
        kRandomEverything = 0xffffffff, // and the personality
    };

    // A Sim's look as it was at some edit.
    struct SavedLook {
        using Key = cGZPersistResourceKey;

        SavedLook();  // 0x5dda33
        ~SavedLook(); // 0x5de091
        SavedLook(const SavedLook &) = delete;
        SavedLook &operator=(const SavedLook &) = delete;

        // 0x5e02e9: the look of the Sim being edited; not valid when there is none.
        void Capture(cTSUISimEditor *editor, uint32_t editNumber);
        // 0x5de7cd: the Sim being edited gets the look. From one size of dog to the other, what comes in a version for
        // each is taken in the new size's.
        void Restore(cTSUISimEditor *editor) const;

        bool mValid = false;                   // +0x00
        cRZString mFirstName;                  // +0x04
        cRZString mDescription;                // +0x24
        uint32_t mSpecies = kEditorHuman;      // +0x44. DEVIATION(init): 0x5dda33 leaves it and the next two unset
        uint32_t mAge = kEditorAdult;          // +0x48
        uint32_t mGender = 0;                  // +0x4c
        Key mEyeColor{};                       // +0x50
        Key mAltEyeColor{};                    // +0x60
        nTSCASCore::CoatLayerVector mCoatLayers; // +0x70
        nTSCASCore::OutfitNameVector mPsdNames;  // +0x7c
        nTSCASCore::OutfitNameVector mPbdNames;  // +0x88
        nTSCASCore::OutfitNameVector mPaccNames; // +0x94
        nTSCASCore::CoatShapeMod mCoatShape;   // +0xa0
        uint32_t mCoatFlags = 0;               // +0xc4. DEVIATION(init): unset in the original
        Key mPetBodyOptions[2]{};              // +0xc8
        uint32_t mEditNumber = 0;              // +0xe8. DEVIATION(init): unset in the original
    };

    // A Sim's undo steps, the newest first. The first is the Sim as it is now.
    struct History {
        std::list<SimEditorData> mUndo;
        std::list<SimEditorData> mRedo;
    };

    cTSUISimEditor();                    // 0x5ddd05
    ~cTSUISimEditor() noexcept override; // 0x5de206 (deleting: window slot 170, 0x5de6e2)
    cTSUISimEditor(const cTSUISimEditor &) = delete;
    cTSUISimEditor &operator=(const cTSUISimEditor &) = delete;

    // 0x5e0021 (__cdecl): the class's factory: a new editor, not counted.
    static cITSUISimEditor *__cdecl Create();

    // cIGZUnknown (every face)
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x5e4e87
    uint32_t AddRef() override { return cTSUIWinHandler::AddRef(); }
    uint32_t Release() override { return cTSUIWinHandler::Release(); }

    // ---- the window ----
    bool DoMessage(cGZMessage *message) override;                                                  // slot 3, 0x5df041
    bool Activate() override;                                                                      // slot 4, 0x5e228c
    bool Teardown() override;                                                                      // slot 5, 0x5e8746
    bool Draw() override; // slot 101, 0x5e01e5: keeps the window as large as the script's, at the screen's bottom left
    bool OnMouseUp(int32_t x, int32_t y, uint32_t keys) override;                                  // slot 157, 0x5e0127
    bool OnMouseMove(int32_t x, int32_t y, uint32_t keys) override;                                // slot 159, 0x5e00c7
    bool OnCaptureChanged(ifaces::cIGZWin *oldCapture, ifaces::cIGZWin *newCapture) override;      // slot 161, 0x5e006a
    bool IsBufferPixelTransparent(int32_t x, int32_t y) override;                                  // slot 171, 0x5eb0e7
    ifaces::cIGZWin *GetWindow() override { return Self(); } // the handler's slot 3 and the editor's slot 78

    // ---- cITSUISimEditor (+0x168) ----
    void Refresh(bool rebuild, bool repaint) override;                               // slot 3, 0x5e9299
    void DressModel() override;                                                      // slot 4, 0x5e4102
    void MergeOutfit(Outfit *outfit) override;                                       // slot 5, 0x5e35f9
    void SetValidParts(uint32_t) override {}                                         // slot 6 (folded 0x300a0)
    void SetChildDNA(nTSGenetics::cITSSimDNA *dna) override;                         // slot 7, 0x5e704c
    // Slot 8, 0x5dfbe0: the panel that makes a child is done with. `cancelled` wins over `accepted`.
    void OnCoveringPanelClosed(uint32_t accepted, uint32_t cancelled) override;
    void ClearChanged() override;                                                    // slot 11, 0x5e6514
    bool WearsPart(const Key &key, uint32_t parts, uint32_t category) override;      // slot 12, 0x5e210c
    void OnContentDeleted(const Key *key) override;                                  // slot 13, 0x5e5660
    bool QueueEvent(uint32_t event, uint32_t value) override;                        // slot 14, 0x5e68a9
    bool RecordUndoStep(uint32_t changes) override;                                  // slot 15, 0x5e3599
    bool Undo(uint32_t keepForRedo, uint32_t apply, uint32_t changes) override;      // slot 16, 0x5e91b6
    bool Redo() override;                                                            // slot 17, 0x5e5499
    void NotifyComponentChange(uint32_t what) override;                              // slot 18, 0x5e92d7
    void SetOutfit(Outfit *) override {}                                             // slot 20 (folded 0x300a0)
    void HoldOutfit(Outfit *) override {}                                            // slot 21 (folded 0x300a0)
    void ForgetUndoSteps() override;                                                 // slot 30, 0x5dec39
    void SetHairTone(const Key *tone) override;                                      // slot 32, 0x5e7613
    const Key *GetHairTone() override;                                               // slot 33, 0x5e067d
    const Key *GetShownHairTone() override;                                          // slot 34, 0x5e05ce
    void SetSkinTone(const Key *tone) override;                                      // slot 35, 0x5e7aec
    void WearPart(const Key &key, uint32_t category, uint32_t parts) override;       // slot 66, 0x5e6974
    void SetActiveCategory(uint32_t category) override;                              // slot 67, 0x5e85af
    void SetWindow(ifaces::cIGZWin *) override {}                                    // slot 77 (folded 0x300a0)
    SimEditorData *GetShownSim() override { return GetEditedSim(); }                 // slot 79, 0x5e0583
    SimEditorData *GetEditedSim() override;                                          // slot 80, 0x5e0583
    void ApplyHair(const Key *key, uint32_t category) override;                      // slot 81, 0x5e7512
    void ApplyOverlay(Key key, uint32_t category, uint32_t layer) override;          // slot 82, 0x5e77dc
    bool Init() override { return Activate(); }     // slot 83, 0x5e228c; the service's slot 3, too
    bool Shutdown() override { return Teardown(); } // slot 84, 0x5e8746; the service's slot 4, too
    int32_t CreateSim(uint32_t age, uint32_t gender) override;                       // slot 85, 0x5decd4
    void RemoveSim(int32_t id) override;                                             // slot 87, 0x5dee9c
    void RemoveEditedSim() override {}                                               // slot 88 (folded 0x140fe0)
    uint32_t GetAgeCount() override;                                                 // slot 89, 0x5e04b2
    uint32_t GetAgeAt(uint32_t index) override;                                      // slot 90, 0x5e0489
    void SaveEditedSim() override;                                                   // slot 93, 0x5e652a

    // The services' tick (+0x198, slot 5, 0x5e2fd7).
    bool TickEditor(uint32_t counter);

    // cIGZWinMessageFilter (+0x19c): the messages of the window the Sim is turned with the mouse in.
    bool FilterMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x5df985

    // cIGZMessageTarget2 (+0x1a0): the framework's messages.
    bool DoMessage(void *message) override; // slot 3, 0x5df725

    // ---- the window: the family, or one Sim ----
    void ShowFamilyView();            // 0x5dfdc3
    void EnterSimView();              // 0x5dfdaa
    void SetUpSimPanels();            // 0x5e7d45
    void OnPanelTab(uint32_t tabId);  // 0x5e1da2: a panel's tab is entered or left
    void OpenPetFeaturePanel();       // 0x5de704
    void ShowPetHeadBin(bool show);   // 0x5e8653
    uint32_t MainTabId() const;       // 0x5e06cb: the tab of the family's Sims
    // 0x5e04d2: a window of the pets' panels or of the humans'.
    ifaces::cIGZWin *FindPanelChild(uint32_t id, bool pet);
    // 0x5e2174: turns the edited Sim's model by an angle in radians.
    void RotateSim(float angle);

    // ---- the family ----
    void SelectSim(uint32_t simId);                         // 0x5e6b86: 0 for none
    void EditSelectedSim();                                 // 0x5dfa9d
    void OnCreateSim(uint32_t buttonId, uint32_t species);  // 0x5e0c7a
    void OnDeleteSim(uint32_t buttonId);                    // 0x5e0d28
    void StartBaby(uint32_t unused);                        // 0x5e1025: the edited Sim is to be a child of two others
    void OnRelationshipsChanged(uint32_t unused);           // 0x5e9287
    void ForgetRelationships(int32_t simId);                // 0x5e639f
    // 0x5e99d6: whether the family can be saved; the buttons follow. `tellWhy`: a dialog says what is missing.
    bool CheckFamily(bool tellWhy);
    int32_t LeaveFamily(bool save); // 0x5e4ef6: saves or drops it; the saved family's id, or -1
    void SaveFamily();              // 0x5e65e6
    void SetFamilyFunds(int32_t base); // 0x5e7c25: more for each Sim, by its age

    // ---- the edited Sim ----
    void SetSimDescription(const char *text); // 0x5e7830
    void SetSimFirstName(const char *name);   // 0x5e78b6
    void SetSimLastName(const char *name);    // 0x5e79e6
    void SetFitness(int16_t fitness);         // 0x5e6f5b: the person data field, 0 to 1000
    uint16_t GetShownFitness();               // 0x5e05b5
    uint32_t GetHumanGenderCode();            // 0x5e0764: 0 for a pet, whose outfits are for both
    void RandomizeSim(uint32_t parts);        // 0x5e5107: RandomPart bits
    // 0x5e6ccb: the outfits for the other ages and genders follow the Sim's. `onlySome`: only `parts` are drawn again.
    void MatchAgeOutfits(bool onlySome, uint32_t parts);
    void NotifyChanges(bool keepLook); // 0x5e64e1: the panels are told; without `keepLook` the look is drawn first

    // ---- undo steps ----
    uint32_t NextEditNumber();                         // 0x5e2f39
    uint32_t CountUndoSteps(const SimEditorData *sim); // 0x5e2f94
    uint32_t CountRedoSteps(const SimEditorData *sim); // 0x5e2f51
    void PushUndoStep(SimEditorData *sim, int32_t changes); // 0x5e4c5c
    // 0x5e3c74: drops the Sim's newest step and makes it what the one before says. `apply`: shows it, too.
    void PopUndoStep(SimEditorData *sim, bool apply, int32_t changes);
    void ForgetHistory(const SimEditorData *sim); // 0x5dec52
    bool RecordNameChanges();                     // 0x5deb50: a step for names typed since the last one
    // 0x5dec9e: either may be null.
    void CopySimState(const SimEditorData *source, SimEditorData *target);

    // 0x5e3e1e: has the lot act out the next event; false when that is to be tried again.
    bool RunNextEvent();

    // 0x5e06de (__cdecl): an outfit category's bit as its index; -1 for none.
    static int32_t __cdecl CategoryIndex(int32_t category);

    // 0x5e9ef7: whether the edited Sim can be kept: its names, and a human's personality, aspiration and turn-ons.
    // `tellWhy`: a dialog says what is missing, and its panel is opened.
    bool ValidateSim(bool tellWhy);

private:
    friend struct cTSUISimEditorLayout;
    friend struct cTSUISimEditorTestAccess; // the differential tests read and set the members

    void ShowStep(const SimEditorData &step);

    // What a family is made of, for what it may still need (CheckFamily).
    struct FamilyState {
        bool mHasAdult = false; // of any species
        bool mHasMinor = false;
        bool mOnlyPets = false;
        bool mRelated = true; // every minor has a parent
    };
    FamilyState ExamineFamily() const;

    // How far the leaving of a saved family has come (TickEditor): a picture of it is taken with a flash first.
    enum SaveState : uint32_t {
        kNotSaving = 0,
        kDropThumbnail = 1,
        kFlash = 2,
        kFlashing = 3,
        kDark = 4, // until mLeaveTime
        kLeave = 5,
    };

    // ---- making the window: cTSUISimEditorSetUp.size.cpp ----
    bool SetUp(); // 0x5e8a39: false when the script is not there
    void MakeFamily();
    void SetUpFamilyName();
    void SetUpChooser();
    void SetUpRotation();
    void SetUpDescriptionScrollbar();
    void SetUpOptionsPanel();
    void SetUpComponents(); // 0x5e2a3f
    // 0x5e2bb5: loads a panel's script, named by its window's id or by `script`, and starts the component in it. `framed`:
    // it lies in the frame of the pets' or the humans' panels, or else on the script's window.
    void AddComponent(uint32_t windowId, bool framed, bool pet, uint32_t script);
    void SetUpPetHeadBin();  // 0x5e2557
    void SetUpTabs();        // 0x5e25c4
    void SetUpButtons();     // 0x5e23f4
    void DropScriptWindows();

    // ---- what the buttons and tabs do: cTSUISimEditorHandlers.size.cpp ----
    void OnCancelFamily(uint32_t buttonId);       // 0x5e0789
    void OnCancelSim(uint32_t buttonId);          // 0x5e085f
    void OnFamilyDone(uint32_t buttonId);         // 0x5e12af
    void OnSimDone(uint32_t buttonId);            // 0x5e0b68
    void OnRandomize(uint32_t buttonId);          // 0x5e0f2f
    void OnFamilyDescription(uint32_t buttonId);  // 0x5e1356
    void OnSimDescription(uint32_t buttonId);     // 0x5e1394
    void OnOpenSimBin(uint32_t buttonId);         // 0x5e1518
    void OnOpenSkinTones(uint32_t buttonId);      // 0x5e15df
    void OnUndo(uint32_t buttonId);               // 0x5e16a6
    void OnRedo(uint32_t buttonId);               // 0x5e1286
    void OnFamilyTab(uint32_t) {}                 // folded 0x300a0: its window is shown by the tab group
    void OnRelationshipsTab(uint32_t tabId);      // 0x5e19c2
    void OnOptionsTab(uint32_t tabId);            // 0x5e1c75
    void OnGenderTab(uint32_t tabId);             // 0x5e1c1b
    void OnAgeTab(uint32_t tabId);                // 0x5e18f9
    void OnFitnessTab(uint32_t tabId);            // 0x5e1baa
    void OnSkinToneTab(uint32_t tabId);           // 0x5e1d11
    void OnPetGenderTab(uint32_t tabId);          // 0x5e173c
    void OnPetAgeTab(uint32_t tabId);             // 0x5e16d5
    void OnPetSpeciesTab(uint32_t tabId);         // 0x5e1790
    void RecordChange(int32_t change);
    SimEditorData *ReplaceSim(uint32_t species, const SavedLook &look);
    void ShowReplacedSim();
    template <class Component> void OpenOverHumanPanels(uint32_t panelId);
    ifaces::cIGZWin *OpenPanel();

    // What a Sim lacks (ValidateSim), as the panel with the personality is told it.
    enum SimField : uint32_t {
        kNoField = 0,
        kFirstNameNeeded = 1,
        kLastNameNeeded = 2,
        kTraitsNeeded = 3,
        kAspirationNeeded = 4,
        kTurnOnsNeeded = 5,
    };
    bool HasPersonality(const SimEditorData &sim) const;
    static bool HasTurnOns(const SimEditorData &sim);
    void PointAt(SimField missing, uint32_t nameField);

    // ---- the window's messages: cTSUISimEditorMessages.size.cpp ----
    void OnTextChanged(uint32_t fieldId, cITSWinProcRequiredText *field);
    void SetFamilyName(const cRZString &name);
    bool OnHoldButton(uint32_t buttonId, bool pressed);
    bool OnCommand(const WindowMessage &message);
    bool OnShortcut(const WindowMessage &key);
    void ShowDebugMode(bool on);
    bool FocusPreviousField();
    void ShowUndoButtons();
    void ShowChanges();
    void TickComponents(uint32_t counter);
    void AdvanceSaving();
    void AddDarkScreen();

    // ---- the edited Sim's look: cTSUISimEditorLook.size.cpp ----
    void MatchShownOutfit(SimEditorData *sim);
    void ChangeModelOutfit(SimEditorData *sim, bool everything);
    void DressFace(SimEditorData *sim);
    void DressPetBody(SimEditorData *sim);
    void DressBodyPart(SimEditorData *sim, nGZSceneGraph::cICompositionTreeNode *skeleton, uint32_t part);
    void QueueLookEvent();
    void MergeHair(SimEditorData *sim, Outfit *outfit);
    void MergeTones(SimEditorData *sim, Outfit *own, Outfit *outfit);
    void FillOtherHalf(Outfit *outfit, uint32_t category, uint32_t parts);
    void ApplyCategoryOverlays(SimEditorData *sim);
    void ApplyBodyParts();
    void TellWhatIsMissing(const FamilyState &family, bool hasName);

    // ---- deleted content: cTSUISimEditorContent.size.cpp ----
    struct DeletedContent;
    static DeletedContent DeletedOverlay(uint32_t subtype, const Key &family);
    DeletedContent DeletedSkin(const Key &key, nTSCASCore::cITSSkinEntry *skin);
    DeletedContent Describe(const Key &key, cIGZPersistResource *resource);
    bool TakeFrom(const DeletedContent &deleted, SimEditorData &step);
    std::vector<Outfit *> OutfitsFor(const DeletedContent &skin, SimEditorData &step);
    template <class Change> bool ChangeFaceOf(const SimEditorData &step, Change change);

    // ---- the panels: cTSUISimEditorWindow.size.cpp ----
    void NotifyComponent(uint32_t panelId, uint32_t what);
    void SelectHumanTabs(const SimEditorData &sim);
    void SelectPetTabs(const SimEditorData &sim);
    uint32_t SkinToneTabId();
    bool HasCustomSkinTones();
    void ShowOnly(uint32_t panelId);
    void EnableSimControls(bool on);
    void SetUpPanelTabs(uint32_t count);
    void SetUpHumanPanels();
    void SetUpPetPanels();
    void ShowDescription(ifaces::cIGZWin *panel, const SimEditorData &sim);
    void FillNamePanel(ifaces::cIGZWin *panel, const SimEditorData &sim, bool hasNames);
    void ShowSimName(const SimEditorData &sim, const cRZString &lastName, bool pet);
    const cRZString &LastNameOf(const SimEditorData &sim) const;
    void RandomizeSkinTone(SimEditorData *sim);
    void RandomizeHairTone(SimEditorData *sim, uint32_t age);

    // +0x1a4 is unused: only the constructor (0x5ddd05) and the destructor (0x5de206) touch it.
    struct Unidentified1a4 {
        uint32_t mWords[4];
    };
    std::map<uint32_t, Unidentified1a4> mUnidentified1a4;

    SavedLook mSavedLook;                             // +0x1ac: a pet's before the edit
    MessageIdSet mMessageIds;                         // +0x298
    uint32_t mMode = kFamilyMode;                     // +0x2a0
    std::unordered_map<uint32_t, cRZAutoRefCount<ifaces::cIGZWin>> mPanels; // +0x2a4: by tab id
    std::unordered_map<int32_t, SimEditorData> mSims; // +0x2c4: the family's, by CAS id
    std::unordered_map<int32_t, History> mHistories;  // +0x2e4: by CAS id
    uint32_t mEditCount = 0;                          // +0x304
    uint32_t mSelectedSim = 0;                        // +0x308: CAS id
    cRZString mFamilyName;                            // +0x30c
    cRZAutoRefCount<cITSFamily> mFamily;              // +0x32c
    std::list<cRZAutoRefCount<cITSNeighbor>> mRemovedNeighbors; // +0x330: no longer in the family; Teardown removes them for good
    std::list<QueuedEvent> mEvents;                   // +0x338
    bool mShowsFamily = true;                         // +0x340: and no Sim's panels
    bool mEditsMadeSim = false;                       // +0x341: the Sim edited was in the family before
    uint16_t mActiveCategory = nTSCASCore::kCategoryCasual1; // +0x342. DEVIATION(init): unset in the original
    uint16_t mWornParts = 0xffff; // +0x344: OutfitPart bits of what was put on since the lot was last told
    cRZAutoRefCount<ifaces::cIGZWin> mPanelTabWindow; // +0x348: holds the panel tabs' buttons
    cRZAutoRefCount<ifaces::cIGZWin> mMainWindow;     // +0x34c: the script's
    cRZAutoRefCount<cITSWinProcSimChooser> mChooser;  // +0x350
    cTSUITabGroup mMainTabs;                          // +0x354
    cTSUITabGroup mPanelTabs;                         // +0x3cc
    cTSUITabGroup mGenderTabs;                        // +0x444
    cTSUITabGroup mAgeTabs;                           // +0x4bc
    cTSUITabGroup mFitnessTabs;                       // +0x534
    cTSUITabGroup mSkinToneTabs;                      // +0x5ac
    cTSUITabGroup mPetGenderTabs;                     // +0x624
    cTSUITabGroup mPetAgeTabs;                        // +0x69c
    cTSUITabGroup mPetSpeciesTabs;                    // +0x714
    SaveState mSaveState = kNotSaving;                // +0x78c
    cRZAutoRefCount<cITSVisualEffect> mCameraFlash;   // +0x790
    uint32_t mLeaveTime = 0;                          // +0x794: the timer service's
    bool mRotatesSim = false;                         // +0x798
    bool mDragsSim = false;                           // +0x799: with the mouse
    float mDragSpeed = 1.0f;                          // +0x79c: radians a pixel; a property of the script
    int32_t mMouseX = 0, mMouseY = 0;                 // +0x7a0: where the mouse was last (0x5e00c7)
    // +0x7a8: where the mouse goes back to after the drag (0x5e0127). DEVIATION(init): unset in the original
    int32_t mDragStartX = 0, mDragStartY = 0;
};
static_assert(sizeof(cTSUISimEditor) == cTSUISimEditor::kSize, "cTSUISimEditor size");
static_assert(sizeof(cTSUISimEditor::SavedLook) == 0xec, "SavedLook size");
static_assert(offsetof(cTSUISimEditor::SavedLook, mCoatLayers) == 0x70 &&
              offsetof(cTSUISimEditor::SavedLook, mCoatShape) == 0xa0 &&
              offsetof(cTSUISimEditor::SavedLook, mEditNumber) == 0xe8);
static_assert(sizeof(cTSUISimEditor::QueuedEvent) == 0xc, "QueuedEvent size");

struct cTSUISimEditorLayout {
    using T = cTSUISimEditor;
    static_assert(offsetof(T, mUnidentified1a4) == 0x1a4 && offsetof(T, mSavedLook) == 0x1ac &&
                  offsetof(T, mMessageIds) == 0x298 && offsetof(T, mMode) == 0x2a0 && offsetof(T, mPanels) == 0x2a4 &&
                  offsetof(T, mSims) == 0x2c4 && offsetof(T, mHistories) == 0x2e4 && offsetof(T, mEditCount) == 0x304 &&
                  offsetof(T, mSelectedSim) == 0x308 && offsetof(T, mFamilyName) == 0x30c &&
                  offsetof(T, mFamily) == 0x32c && offsetof(T, mRemovedNeighbors) == 0x330 &&
                  offsetof(T, mEvents) == 0x338 && offsetof(T, mShowsFamily) == 0x340 &&
                  offsetof(T, mEditsMadeSim) == 0x341 && offsetof(T, mActiveCategory) == 0x342 &&
                  offsetof(T, mWornParts) == 0x344);
    static_assert(offsetof(T, mPanelTabWindow) == 0x348 && offsetof(T, mMainWindow) == 0x34c &&
                  offsetof(T, mChooser) == 0x350 && offsetof(T, mMainTabs) == 0x354 && offsetof(T, mPanelTabs) == 0x3cc &&
                  offsetof(T, mGenderTabs) == 0x444 && offsetof(T, mAgeTabs) == 0x4bc &&
                  offsetof(T, mFitnessTabs) == 0x534 && offsetof(T, mSkinToneTabs) == 0x5ac &&
                  offsetof(T, mPetGenderTabs) == 0x624 && offsetof(T, mPetAgeTabs) == 0x69c &&
                  offsetof(T, mPetSpeciesTabs) == 0x714 &&
                  offsetof(T, mSaveState) == 0x78c && offsetof(T, mCameraFlash) == 0x790 &&
                  offsetof(T, mLeaveTime) == 0x794 && offsetof(T, mRotatesSim) == 0x798 &&
                  offsetof(T, mDragsSim) == 0x799 && offsetof(T, mDragSpeed) == 0x79c && offsetof(T, mMouseX) == 0x7a0 &&
                  offsetof(T, mDragStartX) == 0x7a8);
};

inline bool cTSUISimEditorService::OnTick(uint32_t counter)
{
    return static_cast<cTSUISimEditor *>(this)->TickEditor(counter);
}

// Whether a pet's heads come to the front when they are shown (0x5e86c8). Nothing sets it.
TS2_OWNED_STATIC(bool, 10dc1f4);
