#pragma once
// The world of the full sim editor's tests (tests/ui_sim_editor_helpers.cpp, _window.cpp; lane 261223zz): the sim editors'
// world (ui_sim_editor_fixture.h) with the windows of the script, the running lot and the family.
//
// The object is a test's class on both sides (Editor below), with the compiler's tables: the original's functions and ours
// are run on the same kind of object, and what they ask of the editor itself is logged there or answered by
// cTSUISimEditorBase, which is tested on its own. The editor as the factory makes it: tests/ui_sim_editor_class.cpp.
//
// A window is made when it is first asked for, named by the ids that lead to it, so a wrong id shows as another name.
// `missing` holds the ids of windows and interfaces that are not there.

#include "ui_sim_editor_fixture.h"

#include "gz/cGZMessageServer2.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/SimServiceC.h"
#include "ifaces/SimTuning.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cITSFamilyRelationship.h"
#include "rz/TopCallersA.h"
#include "sg/SGNodeInterfaces.h"
#include "simantics/TreeSim.h"
#include "ts/cTSFamily.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSFamilyRelationshipArray.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSSimulator.h"
#include "ts/cTSString.h"
#include "ui/GZWinHelpers.h"
#include "ui/UINameText.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIBridge.h"
#include "gz/cIGZWinScrollbar2.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSUICASComponent.h"
#include "ui/cTSUICASComponentSkinTone.h"
#include "ui/cTSUISimEditor.h"
#include "ui/cTSWinProcPlaceLotDialog.h"
#include "ui/cTSWinProcUCPSubPanel.h"

#include <list>
#include <new>
#include <set>
#include <span>

// The editor's members, for the tests.
struct cTSUISimEditorTestAccess {
    using T = cTSUISimEditor;
    static auto &SavedLook(T &editor) { return editor.mSavedLook; }
    static auto &Mode(T &editor) { return editor.mMode; }
    static auto &Panels(T &editor) { return editor.mPanels; }
    static auto &Sims(T &editor) { return editor.mSims; }
    static auto &Histories(T &editor) { return editor.mHistories; }
    static auto &EditCount(T &editor) { return editor.mEditCount; }
    static auto &SelectedSim(T &editor) { return editor.mSelectedSim; }
    static auto &FamilyName(T &editor) { return editor.mFamilyName; }
    static auto &Family(T &editor) { return editor.mFamily; }
    static auto &Events(T &editor) { return editor.mEvents; }
    static auto &ShowsFamily(T &editor) { return editor.mShowsFamily; }
    static auto &EditsMadeSim(T &editor) { return editor.mEditsMadeSim; }
    static auto &WornParts(T &editor) { return editor.mWornParts; }
    static auto &ActiveCategory(T &editor) { return editor.mActiveCategory; }
    static auto &PanelTabWindow(T &editor) { return editor.mPanelTabWindow; }
    static auto &MainWindow(T &editor) { return editor.mMainWindow; }
    static auto &Chooser(T &editor) { return editor.mChooser; }
    static auto &MainTabs(T &editor) { return editor.mMainTabs; }
    static auto &PanelTabs(T &editor) { return editor.mPanelTabs; }
    static auto &RotatesSim(T &editor) { return editor.mRotatesSim; }
    static auto &GenderTabs(T &editor) { return editor.mGenderTabs; }
    static auto &AgeTabs(T &editor) { return editor.mAgeTabs; }
    static auto &FitnessTabs(T &editor) { return editor.mFitnessTabs; }
    static auto &SkinToneTabs(T &editor) { return editor.mSkinToneTabs; }
    static auto &PetGenderTabs(T &editor) { return editor.mPetGenderTabs; }
    static auto &PetAgeTabs(T &editor) { return editor.mPetAgeTabs; }
    static auto &PetSpeciesTabs(T &editor) { return editor.mPetSpeciesTabs; }
    static auto &SaveState(T &editor) { return editor.mSaveState; }
    static auto &CameraFlash(T &editor) { return editor.mCameraFlash; }
    static auto &LeaveTime(T &editor) { return editor.mLeaveTime; }
    static auto &DragsSim(T &editor) { return editor.mDragsSim; }
    static auto &DragSpeed(T &editor) { return editor.mDragSpeed; }
    static auto &MouseX(T &editor) { return editor.mMouseX; }
    static auto &MouseY(T &editor) { return editor.mMouseY; }
    static auto &DragStartX(T &editor) { return editor.mDragStartX; }
    static auto &DragStartY(T &editor) { return editor.mDragStartY; }
    static auto &RemovedNeighbors(T &editor) { return editor.mRemovedNeighbors; }
    static auto &MessageIds(T &editor) { return editor.mMessageIds; }

    static const void *SetUp() { return shape::MemberCode(&T::SetUp); }
    static const void *SetUpComponents() { return shape::MemberCode(&T::SetUpComponents); }
    static const void *AddComponent() { return shape::MemberCode(&T::AddComponent); }
    static const void *SetUpPetHeadBin() { return shape::MemberCode(&T::SetUpPetHeadBin); }
    static const void *SetUpTabs() { return shape::MemberCode(&T::SetUpTabs); }
    static const void *SetUpButtons() { return shape::MemberCode(&T::SetUpButtons); }

    // What the buttons and tabs run.
    struct Handler {
        const char *name;
        uint32_t rva;
        void (T::*handler)(uint32_t);
    };
    static std::span<const Handler> Handlers()
    {
        static constexpr Handler kHandlers[] = {
            {"OnPanelTab", 0x5e1da2, &T::OnPanelTab},
            {"OnCancelFamily", 0x5e0789, &T::OnCancelFamily},
            {"OnCancelSim", 0x5e085f, &T::OnCancelSim},
            {"OnFamilyDone", 0x5e12af, &T::OnFamilyDone},
            {"OnSimDone", 0x5e0b68, &T::OnSimDone},
            {"OnRandomize", 0x5e0f2f, &T::OnRandomize},
            {"OnFamilyDescription", 0x5e1356, &T::OnFamilyDescription},
            {"OnSimDescription", 0x5e1394, &T::OnSimDescription},
            {"OnOpenSimBin", 0x5e1518, &T::OnOpenSimBin},
            {"OnOpenSkinTones", 0x5e15df, &T::OnOpenSkinTones},
            {"OnUndo", 0x5e16a6, &T::OnUndo},
            {"OnRedo", 0x5e1286, &T::OnRedo},
            {"OnFamilyTab", 0x300a0, &T::OnFamilyTab},
            {"OnRelationshipsTab", 0x5e19c2, &T::OnRelationshipsTab},
            {"OnOptionsTab", 0x5e1c75, &T::OnOptionsTab},
            {"OnGenderTab", 0x5e1c1b, &T::OnGenderTab},
            {"OnAgeTab", 0x5e18f9, &T::OnAgeTab},
            {"OnFitnessTab", 0x5e1baa, &T::OnFitnessTab},
            {"OnSkinToneTab", 0x5e1d11, &T::OnSkinToneTab},
            {"OnPetGenderTab", 0x5e173c, &T::OnPetGenderTab},
            {"OnPetAgeTab", 0x5e16d5, &T::OnPetAgeTab},
            {"OnPetSpeciesTab", 0x5e1790, &T::OnPetSpeciesTab},
        };
        return kHandlers;
    }
    static const Handler &Handling(const std::string &name)
    {
        for (const Handler &each : Handlers())
            if (name == each.name) return each;
        std::abort();
    }
};

namespace simedit {

using Access = cTSUISimEditorTestAccess;
using Full = cTSUISimEditor;

struct FullScene;
inline FullScene *gFull = nullptr;

// The body of a function of the editor that is not virtual.
template <class M> const void *Body(M member) { return shape::MemberCode(member); }
inline std::string Low(uint32_t word) { return Hex(word & 0xff); }
inline std::string Tag(uint32_t word) { return Tag(reinterpret_cast<const void *>(uintptr_t(word))); }

class Editor : public cTSUISimEditor {
public:
    // The services Init takes.
    void Attach(nTSCASCore::cITSCASSystem *cas, nTSCASCore::cITSCASBodyPartSystem *body)
    {
        mCAS = cas;
        mBody = body;
    }
    void DrawNumbers(int count)
    {
        for (int i = 0; i < count; ++i) Random(2);
    }
    void SetChangesTo(int32_t changes)
    {
        cTSUISimEditorBase::ClearChanged();
        cTSUISimEditorBase::MarkChanged(changes);
    }
    void SpeciesIs(uint32_t species) { cTSUISimEditorBase::SetSpecies(species); }
    void ShowHidden(bool shows) { SetShowsHiddenContent(shows); }
    void TurnFeatures(uint32_t features, bool on) { SetFeatures(features, on); }

    bool QueryInterface(uint32_t, void **) override { std::abort(); }
    uint32_t AddRef() override { std::abort(); }
    uint32_t Release() override { std::abort(); }

    // the window
    ifaces::cIGZWin *GetChildWindowFromIDRecursive(uint32_t id) override;
    bool GetChildInterfaceRecursive(uint32_t id, uint32_t iid, void **out) override;
    ifaces::cIGZWin *GetWindow() override; // the handler's face and the editor's
    ifaces::cIGZWin *GetChildWindowFromID(uint32_t id) override { return GetChildWindowFromIDRecursive(id); }
    ifaces::cIGZWin *GetMainWindow() override; // the game's
    int32_t GetWidth() override { return width; }
    int32_t GetHeight() override { return height; }
    int32_t *GetScreenAreaPtr() override { return screenArea; }
    bool IsEnabled() override { return enabled; }
    void SetSize(int32_t newWidth, int32_t newHeight) override
    {
        Log("editor.SetSize(" + N(newWidth) + "," + N(newHeight) + ")");
        width = newWidth;
        height = newHeight;
    }
    void MoveTo(int32_t x, int32_t y) override { Log("editor.MoveTo(" + N(x) + "," + N(y) + ")"); }
    void AddOffset(int32_t *x, int32_t *y) override
    {
        *x += 7;
        *y += 9;
    }
    uint32_t SetFlag(uint32_t mask, uint32_t value) override
    {
        Log("editor.SetFlag(" + Hex(mask) + "," + Low(value) + ")");
        return 1;
    }
    bool SetCaption(const cIGZString *text) override
    {
        Log(std::string("editor.SetCaption(") + text->ToChar() + ")");
        return true;
    }
    bool InsertChild(ifaces::cIGZWin *child) override
    {
        Log("editor.InsertChild(" + Tag(child) + ")");
        return true;
    }
    bool DestroyChildren() override
    {
        Log("editor.DestroyChildren()");
        return true;
    }
    bool SendWindowMessage(ifaces::cIGZWin *target, uint32_t message, uint32_t param1, uint32_t param2, uint32_t param3) override
    {
        Log("editor.SendWindowMessage(" + Tag(target) + "," + Hex(message) + "," + Hex(param1) + "," + Hex(param2) + "," +
            Hex(param3) + ")");
        return true;
    }
    bool VisitChildren(uint32_t iid, ChildVisitor visitor, void *context) override;

    // the editor
    void Refresh(bool rebuild, bool repaint) override { Log("editor.Refresh(" + N(rebuild) + N(repaint) + ")"); }
    void DressModel() override { Log("editor.DressModel()"); }
    void MergeOutfit(Outfit *outfit) override { Log("editor.MergeOutfit(" + Tag(outfit) + ")"); }
    void SetChildDNA(nTSGenetics::cITSSimDNA *dna) override { Log("editor.SetChildDNA(" + Tag(dna) + ")"); }
    void OnCoveringPanelClosed(uint32_t accepted, uint32_t cancelled) override
    {
        Log("editor.OnCoveringPanelClosed(" + Low(accepted) + "," + Low(cancelled) + ")");
    }
    void SetValidParts(uint32_t) override { std::abort(); }
    bool WearsPart(const Key &key, uint32_t parts, uint32_t category) override
    {
        Log("editor.WearsPart(" + KeyText(&key) + "," + Hex(parts) + "," + Hex(category) + ")");
        return wears;
    }
    bool Undo(uint32_t keepForRedo, uint32_t apply, uint32_t changes) override
    {
        Log("editor.Undo(" + Low(keepForRedo) + "," + Low(apply) + "," + Hex(changes) + ")");
        return true;
    }
    bool Redo() override
    {
        Log("editor.Redo()");
        return true;
    }
    void ForgetUndoSteps() override { Log("editor.ForgetUndoSteps()"); }
    bool QueueEvent(uint32_t event, uint32_t value) override
    {
        Log("editor.QueueEvent(" + Hex(event) + "," + Hex(value) + ")");
        return true;
    }
    bool RecordUndoStep(uint32_t changes) override
    {
        Log("editor.RecordUndoStep(" + Hex(changes) + ")");
        return recordsSteps;
    }
    void MarkChanged(int32_t changes) override
    {
        Log("editor.MarkChanged(" + Hex(uint32_t(changes)) + ")");
        cTSUISimEditorBase::MarkChanged(changes);
    }
    void ClearChanged() override
    {
        Log("editor.ClearChanged()");
        cTSUISimEditorBase::ClearChanged();
    }
    void NotifyComponentChange(uint32_t what) override { Log("editor.NotifyComponentChange(" + Hex(what) + ")"); }
    void SetOutfit(Outfit *) override { std::abort(); }
    void HoldOutfit(Outfit *) override { std::abort(); }
    void SetSpecies(uint32_t species) override
    {
        Log("editor.SetSpecies(" + Hex(species) + ")");
        SpeciesIs(species);
    }
    void SetEyeColor(const Key *color) override { Log("editor.SetEyeColor(" + KeyText(color) + ")"); }
    void SetHairTone(const Key *tone) override { Log("editor.SetHairTone(" + KeyText(tone) + ")"); }
    const Key *GetHairTone() override { return GetEditedSim()->mOutfit->GetHairTone(); }
    const Key *GetShownHairTone() override { return &shownHairTone; }
    void SetHairKey(const Key *key, uint32_t category) override
    {
        Log("editor.SetHairKey(" + KeyText(key) + "," + Hex(category) + ")");
    }
    void WearPart(const Key &key, uint32_t category, uint32_t parts) override
    {
        Log("editor.WearPart(" + KeyText(&key) + "," + Hex(category) + "," + Hex(parts) + ")");
    }
    void SetActiveCategory(uint32_t category) override { Log("editor.SetActiveCategory(" + Hex(category) + ")"); }
    void SetWindow(ifaces::cIGZWin *) override { std::abort(); }
    SimEditorData *GetShownSim() override { return GetEditedSim(); }
    SimEditorData *GetEditedSim() override
    {
        const auto found = Access::Sims(*this).find(int32_t(edited));
        return found == Access::Sims(*this).end() ? nullptr : &found->second;
    }
    void ApplyHair(const Key *key, uint32_t category) override
    {
        SimEditorData *const sim = GetEditedSim();
        Log("editor.ApplyHair(" + KeyText(key) + "," + Hex(category) + ") over " + (sim ? KeyText(sim->HairKey(category)) : "no Sim"));
    }
    void ApplyOverlay(Key key, uint32_t category, uint32_t layer) override
    {
        Log("editor.ApplyOverlay(" + KeyText(&key) + "," + Hex(category) + "," + Hex(layer) + ")");
    }
    bool Init() override { std::abort(); }
    bool Shutdown() override { std::abort(); }
    int32_t CreateSim(uint32_t age, uint32_t gender) override;
    void RemoveSim(int32_t id) override
    {
        Log("editor.RemoveSim(" + Hex(uint32_t(id)) + ")");
        Access::Sims(*this).erase(id);
    }
    void RemoveEditedSim() override { std::abort(); }

    // the message filter and the message target
    bool FilterMessage(ifaces::cIGZWin *, WindowMessage *) override { std::abort(); }
    using cTSUIWinHandler::DoMessage;
    bool DoMessage(void *) override { std::abort(); }

    uint32_t edited = 0; // the CAS id of the Sim being edited
    int32_t width = 640, height = 480, screenArea[4] = {0, 120, 640, 600};
    bool enabled = true;
    bool recordsSteps = true, wears = false;
    Key shownHairTone = K(2, 6, 7, 8);
};

// A window of the script, with its children and interfaces.
struct WinThing : Thing {
    cRZString caption;
    int32_t width = 640, height = 480, bottom = 600;
    uint32_t id = 0;
    bool visible = false;
    std::map<uint32_t, WinThing *> children;
    std::map<uint32_t, Thing *> faces;

    explicit WinThing(const std::string &name);
};

// The pets' bin: a real object, for its interface has more slots than a fake.
struct PetBinThing : Thing {
    struct Bin final : cITSUICASPetBin {
        Thing *owner = nullptr;
        bool QueryInterface(uint32_t, void **) override { std::abort(); }
        uint32_t AddRef() override { return ++owner->net, 2; }
        uint32_t Release() override { return --owner->net, 1; }
        void SetBinKind(uint32_t kind) override { Log(owner->obj.label + ".SetBinKind(" + Hex(kind) + ")"); }
    } bin;

    explicit PetBinThing(const std::string &name) : Thing(name) { bin.owner = this; }
};

// One of the family's Sims.
struct FamilySim {
    NeighborThing neighbor;
    OutfitThing outfit;
    Thing person, ties;
    std::set<int32_t> tieKinds; // the relatives it has
    bool related = true;        // it has a record of relatives

    FamilySim(const std::string &name, uint32_t neighborId);
    void SetAttribute(int32_t index, uint32_t value)
    {
        difftest::NotCounted notCounted;
        neighbor.attributes[index] = value;
    }
};

struct FullScene : Scene {
    Editor *e = nullptr;
    std::set<uint32_t> missing;
    bool active = false, buttonOn = false, buttonSticks = false; // panels are open; the button is on, and stays so
    std::map<uint32_t, std::unique_ptr<FamilySim>> sims;

    WinThing mainWindow{"main"}, editorWindow{"editor"}, handlerWindow{"handler"}, gameWindow{"game"};
    std::vector<WinThing *> visited; // the editor's children, as VisitChildren goes through them
    bool hasGame = true;
    Thing chooser{"chooser"}, winMgr{"winMgr"}, toolbar{"toolbar"}, bridge{"bridge"}, objects{"objects"}, selected{"selected"},
        family{"family"}, families{"families"}, relations{"relations"}, simulator{"simulator"}, server{"server"},
        services{"services"}, tuning{"tuning"}, runner{"runner"}, definition{"definition"}, owner{"owner"}, trees{"trees"},
        holder{"holder"}, turned{"turned"}; // the nodes above the model
    bool hasWinMgr = false, hasBridge = true, hasFamilies = true, hasSimulator = true, hasObjects = true, hasRelations = true,
         hasTuning = true, hasRunner = true, hasTrees = true, treeAnswer = true, validName = true, isHeld = true, isTransform = true;
    std::string badName = "?"; // is not valid
    bool hasText = false; // the fields that have to be filled in are
    int32_t vertical = 1; // the scroll bar beside a text; -1: it does not know
    uint32_t nextSim = 0; // the id of the Sim that CreateSim makes, 0 for none
    uint32_t dialogAnswer = 0, selectedKind = 1, members = 1;
    uint32_t tunedFunds[2] = {20000, 500};

    FullScene(difftest::Context &context, int whichSide, bool directRoute);
    ~FullScene() { gFull = nullptr; }

    // The window or interface `id` is not there.
    void Lack(uint32_t id)
    {
        difftest::NotCounted notCounted;
        missing.insert(id);
    }
    void LackNothing()
    {
        difftest::NotCounted notCounted;
        missing.clear();
    }
    void SetLot();
    void SetNodes();
    void SetFamily();
    WinThing *Child(WinThing &parent, uint32_t id);
    Thing *Face(WinThing &win, uint32_t iid);
    std::unique_ptr<Thing> MakeFace(WinThing &win, uint32_t iid);

    // A new Sim of the family; the first is the one edited.
    SimEditorData &AddSim(uint32_t id, uint32_t age = kEditorAdult, uint32_t gender = 0, uint32_t species = 1);
    FamilySim &Of(uint32_t id) { return *sims.at(id); }
    // An undo step, older than those there are.
    SimEditorData &AddStep(uint32_t id, int32_t changes, uint32_t number);

    // The editor's function: `rva` on the original's side, `ours` on ours.
    template <class R = void, class... Args> R Do(uint32_t rva, const void *ours, Args... args)
    {
        return On<R>(e, rva, ours, args...);
    }
    // What a button or a tab runs.
    void Run(const std::string &handler, uint32_t id)
    {
        const Access::Handler &what = Access::Handling(handler);
        Do(what.rva, shape::MemberCode(what.handler), id);
    }
    // The editor's virtual function at `rva`, past the test's own: `ours` calls it by its class's name. The original's is
    // entered at the face it is a function of.
    template <class R = void, class Ours, class... Args> R Slot(uint32_t rva, Ours ours, Args... args)
    {
        return Face<R>(static_cast<cTSUISimEditorBase *>(e), rva, ours, args...);
    }
    template <class R, class Ours, class... Args> R Face(void *face, uint32_t rva, Ours ours, Args... args)
    {
        if (side == 0) return ctx.Original<R(__thiscall *)(void *, Args...)>(rva)(face, args...);
        return ours(static_cast<Full &>(*e), args...);
    }
    // Another object's. (The scene counts the heap around a whole case, not around each call.)
    template <class R, class... Args> R On(void *self, uint32_t rva, const void *ours, Args... args)
    {
        using Fn = R(__thiscall *)(void *, Args...);
        const Fn fn = side == 0 ? ctx.Original<Fn>(rva) : reinterpret_cast<Fn>(const_cast<void *>(ours));
        return fn(self, args...);
    }
    std::string HandlerText(cTSUIButtonHandler handler) const;
    void Dump(const char *when);
    void Finish()
    {
        hasWinMgr = true; // ~cTSUISimEditor's Teardown asks it unchecked (0x5e8773)
        Counted([&] { delete e; });
    }
};

inline WinThing::WinThing(const std::string &name) : Thing(name)
{
    using Win = ifaces::cIGZWin;
    On(&Win::QueryInterface, [this](const uint32_t *a) {
        Thing *const face = gFull->Face(*this, a[0]);
        if (!face) return Al(false);
        face->HandOut(a[1]);
        if (a[0] == cITSUICASPetBin::kIid) Out(a[1], static_cast<cITSUICASPetBin *>(&static_cast<PetBinThing *>(face)->bin));
        return Al(true);
    });
    On(&Win::GetChildWindowFromIDRecursive, [this](const uint32_t *a) {
        WinThing *const child = gFull->Child(*this, a[0]);
        return child ? U(child->get()) : 0u;
    });
    On(&Win::GetChildInterfaceRecursive, [this](const uint32_t *a) {
        WinThing *const child = gFull->Child(*this, a[0]);
        Thing *const face = child ? gFull->Face(*child, a[1]) : nullptr;
        if (!face) return Al(false);
        face->HandOut(a[2]);
        return Al(true);
    });
    Says(&Win::SetVisible, "SetVisible", "b");
    Says(&Win::Hide, "Hide", "");
    Says(&Win::SetFlag, "SetFlag", "xb");
    Says(&Win::BringToFront, "BringToFront", "", Al(true));
    Says(&Win::SetCaption, "SetCaption", "s", Al(true));
    Answer(&Win::GetCaption, [this] { return U(&caption); });
    Answer(&Win::IsVisible, [this] { return Al(visible); });
    Answer(&Win::GetWidth, [this] { return uint32_t(width); });
    Answer(&Win::GetHeight, [this] { return uint32_t(height); });
    Answer(&Win::GetBottom, [this] { return uint32_t(bottom); });
    Answer(&Win::GetID, [this] { return id; });
    Says(&Win::SetID, "SetID", "x");
    Says(&Win::Teardown, "Teardown", "", Al(true));
    Says(&Win::SetSize, "SetSize", "xx");
    Says(&Win::SetCursor, "SetCursor", "pb");
    Says(&Win::InsertChild, "InsertChild", "p", Al(true));
    Says(&Win::AddMessageHook, "AddMessageHook", "p", Al(true));
    Says(&Win::RemoveMessageHook, "RemoveMessageHook", "p", Al(true));
    Says(&Win::MoveNextTo, "MoveNextTo", "pb", Al(true));
    On(&Win::ConvertPointTo, [this](const uint32_t *a) {
        Log(obj.label + ".ConvertPointTo(" + Tag(a[0]) + ")");
        *reinterpret_cast<int32_t *>(uintptr_t(a[1])) += 100;
        *reinterpret_cast<int32_t *>(uintptr_t(a[2])) += 1000;
        return Al(true);
    });
    On(&Win::GetChildWindowFromID, [this](const uint32_t *a) {
        WinThing *const child = gFull->Child(*this, a[0]);
        return child ? U(child->get()) : 0u;
    });
    On(&Win::GetChildInterface, [this](const uint32_t *a) {
        WinThing *const child = gFull->Child(*this, a[0]);
        Thing *const face = child ? gFull->Face(*child, a[1]) : nullptr;
        if (!face) return Al(false);
        face->HandOut(a[2]);
        return Al(true);
    });
    Do(SlotNumber(&Win::DoMessage), 1, [this](const uint32_t *a) {
        Log(obj.label + ".DoMessage(" + KeyText(reinterpret_cast<const void *>(uintptr_t(a[0]))) + ")"); // four words, like a key
        return Al(true);
    });
}

inline FamilySim::FamilySim(const std::string &name, uint32_t neighborId)
    : neighbor(name + ".neighbor", neighborId), outfit(name + ".outfit"), person(name + ".person"), ties(name + ".ties")
{
    person.On(&ifaces::cITSPerson::GetPersonData, [this](const uint32_t *a) {
        Log(person.Text("GetPersonData", "xx", a));
        return Ax(a[0] * 3 + 7);
    });
    person.Says(&ifaces::cITSPerson::SetPersonData, "SetPersonData", "xhx", Al(true));
    ties.On(&ifaces::cITSFamilyRelationship::GetTie, [this](const uint32_t *a) { return Al(tieKinds.count(int32_t(a[0])) != 0); });
    ties.Says(&ifaces::cITSFamilyRelationship::RemoveSim, "RemoveSim", "h", Al(true));
}

inline WinThing *FullScene::Child(WinThing &parent, uint32_t id)
{
    difftest::NotCounted notCounted;
    if (missing.count(id)) return nullptr;
    WinThing *&child = parent.children[id];
    if (!child) {
        auto fresh = std::make_unique<WinThing>(parent.obj.label + "/" + Hex(id));
        child = fresh.get();
        Know(*child);
        owned.push_back(std::move(fresh));
    }
    return child;
}

inline Thing *FullScene::Face(WinThing &win, uint32_t iid)
{
    if (missing.count(iid)) return nullptr;
    Thing *&face = win.faces[iid];
    if (!face) {
        auto fresh = MakeFace(win, iid);
        face = fresh.get();
        Know(*face);
        owned.push_back(std::move(fresh));
    }
    return face;
}

inline std::unique_ptr<Thing> FullScene::MakeFace(WinThing &win, uint32_t iid)
{
    const std::string &of = win.obj.label;
    const auto component = [this, &win] { return U(Face(win, nTSUICAS::cITSUICASComponent::kIid)->get()); };
    if (iid == nTSUICAS::cITSUICASComponent::kIid) {
        using Component = nTSUICAS::cITSUICASComponent;
        auto fresh = std::make_unique<Thing>(of + ".component");
        fresh->Says(&Component::Open, "Open", "", Al(true));
        fresh->Says(&Component::Close, "Close", "", Al(true));
        fresh->Answer(&Component::IsActive, [this] { return Al(active); });
        fresh->Says(&Component::Init, "Init", "p", Al(true));
        fresh->Says(&Component::Update, "Update", "x", Al(true));
        fresh->Answer(&Component::GetWindow, [&win] { return U(win.get()); });
        return fresh;
    }
    if (iid == nTSUICAS::cITSUICASComponentBin::kIid) {
        auto fresh = std::make_unique<Thing>(of + ".bin");
        fresh->Says(&nTSUICAS::cITSUICASComponentBin::SetShowsWholeSims, "SetShowsWholeSims", "b");
        fresh->Answer(&nTSUICAS::cITSUICASComponentBin::GetComponent, component);
        return fresh;
    }
    if (iid == cITSUICASPetBin::kIid) {
        return std::make_unique<PetBinThing>(of + ".petBin");
    }
    if (iid == cITSUICASBabyMaker::kIid) {
        using Maker = cITSUICASBabyMaker;
        auto fresh = std::make_unique<Thing>(of + ".babyMaker");
        fresh->Says(&Maker::SetFirstParent, "SetFirstParent", "x");
        fresh->Says(&Maker::SetSecondParent, "SetSecondParent", "x");
        fresh->Says(&Maker::SetChild, "SetChild", "xp");
        fresh->Says(&Maker::ShowFirstParent, "ShowFirstParent", "x");
        fresh->Says(&Maker::ShowSecondParent, "ShowSecondParent", "x");
        fresh->Answer(&Maker::GetComponent, component);
        return fresh;
    }
    if (iid == cIGZWinBtn::kIID) {
        auto fresh = std::make_unique<Thing>(of + ".button");
        fresh->Answer(&cIGZWinBtn::IsOn, [this] { return Al(buttonOn); });
        fresh->On(&cIGZWinBtn::SetOff, [this, of](const uint32_t *) {
            Log(of + ".button.SetOff()");
            if (!buttonSticks) buttonOn = false;
            return Al(true);
        });
        return fresh;
    }
    if (iid == cIGZWinGen::kIID) {
        auto fresh = std::make_unique<Thing>(of + ".gen");
        fresh->Answer(&cIGZWinGen::GetWindow, [&win] { return U(win.get()); });
        fresh->Says(&cIGZWinGen::SetWinProc, "SetWinProc", "p", Al(true));
        fresh->On(&cIGZWinGen::GetWinProcInterface, [this, &win](const uint32_t *a) {
            Thing *const face = Face(win, a[0]);
            if (!face) return Al(false);
            face->HandOut(a[1]);
            return Al(true);
        });
        return fresh;
    }
    if (iid == cITSWinProcRequiredText::kIid) {
        auto fresh = std::make_unique<Thing>(of + ".text");
        fresh->Says(&cITSWinProcRequiredText::ShowHint, "ShowHint", "");
        fresh->Says(&cITSWinProcRequiredText::SetText, "SetText", "s");
        fresh->Says(&cITSWinProcRequiredText::TakeFocus, "TakeFocus", "");
        fresh->Answer(&cITSWinProcRequiredText::HasText, [this] { return Al(hasText); });
        return fresh;
    }
    if (iid == cITSWinProcUCPSubPanel::kIID) {
        auto fresh = std::make_unique<Thing>(of + ".panel");
        fresh->Says(&cITSWinProcUCPSubPanel::UnidentifiedPanel4, "UnidentifiedPanel4", "");
        return fresh;
    }
    if (iid == nTSUICAS::cITSUICASComponentSkinTone::kIid) {
        auto fresh = std::make_unique<Thing>(of + ".skinTones");
        fresh->Answer(&nTSUICAS::cITSUICASComponentSkinTone::GetComponent, component);
        return fresh;
    }
    if (iid == cIGZWinTextEdit::kIID) {
        auto fresh = std::make_unique<Thing>(of + ".edit");
        fresh->Answer(&cIGZWinTextEdit::GetWindow, [&win] { return U(win.get()); });
        fresh->Answer(&cIGZWinTextEdit::GetTextLength, [] { return 17u; });
        fresh->Says(&cIGZWinTextEdit::SetSelection, "SetSelection", "xx", Al(true));
        fresh->Says(&cIGZWinTextEdit::SetExternalVScrollbar, "SetExternalVScrollbar", "p", Al(true));
        fresh->Says(&cIGZWinTextEdit::SetExternalHScrollbar, "SetExternalHScrollbar", "p", Al(true));
        return fresh;
    }
    if (iid == cIGZWinScrollbar2::kIID) {
        auto fresh = std::make_unique<Thing>(of + ".scrollbar");
        fresh->On(&cIGZWinScrollbar2::GetVertical, [this](const uint32_t *a) {
            if (vertical < 0) return Al(false);
            *reinterpret_cast<uint32_t *>(uintptr_t(a[0])) = uint32_t(vertical);
            return Al(true);
        });
        return fresh;
    }
    return std::make_unique<Thing>(of + ".face" + Hex(iid));
}

inline ifaces::cIGZWin *AsWindow(cGZWin &window) { return As<ifaces::cIGZWin>(static_cast<cIGZWin *>(&window)); }
inline ifaces::cIGZWin *Editor::GetChildWindowFromIDRecursive(uint32_t id)
{
    difftest::NotCounted notCounted;
    WinThing *const child = gFull->Child(gFull->editorWindow, id);
    return child ? child->As<ifaces::cIGZWin>() : nullptr;
}
inline bool Editor::GetChildInterfaceRecursive(uint32_t id, uint32_t iid, void **out)
{
    difftest::NotCounted notCounted;
    WinThing *const child = gFull->Child(gFull->editorWindow, id);
    Thing *const face = child ? gFull->Face(*child, iid) : nullptr;
    if (!face) return false;
    face->HandOut(U(out));
    return true;
}
inline ifaces::cIGZWin *Editor::GetMainWindow() { return gFull->hasGame ? gFull->gameWindow.As<ifaces::cIGZWin>() : nullptr; }
inline bool Editor::VisitChildren(uint32_t iid, ChildVisitor visitor, void *context)
{
    Log("editor.VisitChildren(" + Hex(iid) + ")");
    for (WinThing *const child : gFull->visited) visitor(this, 0, child->get(), context);
    return true;
}
inline int32_t Editor::CreateSim(uint32_t age, uint32_t gender)
{
    Log("editor.CreateSim(" + Hex(age) + "," + Hex(gender) + ")");
    if (gFull->nextSim == 0) return 1;
    edited = 0; // AddSim makes the first one the edited
    gFull->AddSim(gFull->nextSim, age, gender);
    Access::SelectedSim(*this) = gFull->nextSim;
    return int32_t(gFull->nextSim);
}
inline ifaces::cIGZWin *Editor::GetWindow() { return gFull->handlerWindow.As<ifaces::cIGZWin>(); }

inline FullScene::FullScene(difftest::Context &context, int whichSide, bool directRoute)
    : Scene(context, whichSide, directRoute)
{
    gFull = this;
    for (Thing *thing : std::initializer_list<Thing *>{&mainWindow, &editorWindow, &handlerWindow, &gameWindow, &chooser, &winMgr, &toolbar,
                                                       &bridge, &objects, &selected, &family, &families, &relations, &simulator,
                                                       &server, &services, &tuning, &runner, &definition, &owner, &trees, &holder, &turned})
        Know(*thing);
    framework.Do(5, 3, [this](const uint32_t *a) { // GetSystemService
        if (a[0] == cGZTimerService::kServiceId && a[1] == cIGZTimerService::kIid) return timer.HandOut(a[2]), Al(true);
        if (a[0] != uiworld::kWinMgrService || a[1] != uiworld::kWinMgrIid)
            Log("framework.GetSystemService(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
        else if (hasWinMgr)
            return winMgr.HandOut(a[2]), Al(true);
        return Al(false);
    });
    cells.Set(uiworld::kCellWinMgrCache, nullptr);
    cells.Set(0x10cc2e4, winMgr.get());   // GetCachedWinMgr
    cells.Set(0x10cc290, services.get()); // GetCachedSingletonC
    cells.Set(0x10f519c, server.get());   // GetCachedMessageServer
    cells.Set(uiworld::kCellToolbar, toolbar.get());
    chooser.Says(&cITSWinProcCASSimChooser::Show, "Show", "");
    chooser.Says(&cITSWinProcCASSimChooser::Hide, "Hide", "");
    chooser.Says(&cITSWinProcCASSimChooser::Update, "Update", "");
    winMgr.Says(&ifaces::cIGZWinMgr::SetFocus, "SetFocus", "p", 0);
    winMgr.Says(&ifaces::cIGZWinMgr::SetDesignHeight, "SetDesignHeight", "x");
    winMgr.Says(&ifaces::cIGZWinMgr::OnWindowRemoved, "OnWindowRemoved", "p");
    winMgr.Says(&ifaces::cIGZWinMgr::UnregisterWindow, "UnregisterWindow", "p", Al(true));
    toolbar.On(&cITSMainToolbar::ShowDialog, [this](const uint32_t *a) {
        Log(toolbar.Text("ShowDialog", "ssxxp", a));
        return dialogAnswer;
    });
    SetLot();
    SetFamily();
    SetNodes();

    Counted([this] {
        e = new Editor;
        e->Attach(cas.As<nTSCASCore::cITSCASSystem>(), body.As<nTSCASCore::cITSCASBodyPartSystem>());
        e->ClearChanged();
        Access::Chooser(*e) = chooser.As<cITSWinProcSimChooser>();
        Access::MainWindow(*e) = mainWindow.As<ifaces::cIGZWin>();
        Access::Family(*e) = family.As<cITSFamily>();
        Access::FamilyName(*e).FromChar("Goth");
    });
    names[e] = "editor";
    names[static_cast<cITSUISimEditor *>(e)] = "the editor";
    names[static_cast<cITSUIService *>(e)] = "the editor's service";
    names[static_cast<cIGZWinMessageFilter *>(e)] = "the editor's filter";
    names[static_cast<cIGZMessageTarget2 *>(e)] = "the editor's target";
    gLog.clear();
}

inline void FullScene::SetLot()
{
    globals.Answer(&cITSGlobals::GetUIBridge, [this] { return hasBridge ? U(bridge.get()) : 0u; });
    globals.Answer(&cITSGlobals::GetObjectTable, [this] { return hasObjects ? U(objects.get()) : 0u; });
    globals.Answer(&cITSGlobals::GetSimulator, [this] { return hasSimulator ? U(simulator.get()) : 0u; });
    bridge.Says(&cITSUIBridge::SelectPerson, "SelectPerson", "x", Al(true));
    objects.Answer(&ifaces::GscObjectTable::GetSelectedPerson, [this] { return U(selected.get()); });
    selected.Answer(&ifaces::cITSPerson::BodyKind, [this] { return selectedKind; });
    objects.On(&ifaces::GscObjectTable::FindObjectWithGuid, [this](const uint32_t *a) {
        Log(objects.Text("FindObjectWithGuid", "x", a));
        return hasRunner ? U(runner.get()) : 0u;
    });
    objects.Says(&ifaces::GscObjectTable::DeleteObjectDeferred, "DeleteObjectDeferred", "xb");
    simulator.Says(&cITSSimulator::SetGlobal, "SetGlobal", "hh");
    runner.On(&ifaces::cTSObject::QueryInterface, [this](const uint32_t *a) {
        if (a[0] != 0x3ac12b12) Log("runner.QueryInterface(" + Hex(a[0]) + ")"); // cITSTreeSim
        if (!hasTrees) return Al(false);
        trees.HandOut(a[1]);
        return Al(true);
    });
    runner.Answer(&ifaces::cTSObject::GetObjectId, [] { return Ax(0x321); });
    runner.Answer(&ifaces::cTSObject::GetObjectInfo, [this] { return U(definition.get()); });
    definition.Answer(&ifaces::TokenObjectInfo::GetStringOwner, [this] { return U(owner.get()); });
    trees.OnWide<15>(&cITSTreeSim::CallTree, [this](const uint32_t *a) {
        const auto *const args = reinterpret_cast<const uint16_t *>(uintptr_t(a[5]));
        Log("trees.CallTree(" + Tag(a[0]) + "," + Hex(a[1]) + "," + Hex(a[2]) + "," + Hex(a[3]) + "," + Hex(a[4]) + ",{" +
            Hex(args[0]) + "," + Hex(args[1]) + "," + Hex(args[2]) + "," + Hex(args[3]) + "}," + Hex(a[6]) + "," + Hex(a[7]) +
            ")");
        return Al(treeAnswer);
    });
}

inline void FullScene::SetNodes()
{
    using Node = nGZSceneGraph::cITransformNode;
    holder.Answer(&nGZSceneGraph::cICompositionTreeNode::GetParent, [this] { return isHeld ? U(turned.get()) : 0u; });
    turned.On(&Node::QueryInterface, [this](const uint32_t *a) {
        if (a[0] != Node::kIid) Log("turned.QueryInterface(" + Hex(a[0]) + ")");
        if (!isTransform) return Al(false);
        turned.HandOut(a[1]);
        return Al(true);
    });
    turned.On(&Node::GetLocalTransform, [](const uint32_t *a) {
        static constexpr nGZSceneGraph::cRigidTransform kPlace = {{1.0f, 2.0f, 3.0f, 0.1f, 0.2f, 0.3f, 0.9273618f}};
        std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), &kPlace, sizeof kPlace);
        return a[0];
    });
    turned.On(&Node::SetRotation, [](const uint32_t *a) {
        const auto *const q = reinterpret_cast<const float *>(uintptr_t(a[0]));
        Log("turned.SetRotation(" + FloatText(q[0]) + "," + FloatText(q[1]) + "," + FloatText(q[2]) + "," + FloatText(q[3]) + ")");
        return 1u;
    });
}

inline void FullScene::SetFamily()
{
    globals.Answer(&cITSGlobals::GetFamilyManager, [this] { return hasFamilies ? U(families.get()) : 0u; });
    globals.Answer(&cITSGlobals::GetUnidentified84, [this] { return hasRelations ? U(relations.get()) : 0u; });
    relations.On(&cITSFamilyRelationshipArray::GetRelationship, [this](const uint32_t *a) {
        for (auto &[id, sim] : sims)
            if (sim->neighbor.id == (a[0] & 0xffff) && sim->related) return U(sim->ties.get());
        return 0u;
    });
    families.Says(&cITSFamilyManager::RemoveFamily, "RemoveFamily", "p");
    family.Says(&cITSFamily::SetHomeLot, "SetHomeLot", "x");
    family.Answer(&cITSFamily::GetFamilyId, [] { return 0x7002u; });
    family.Says(&cITSFamily::SetName, "SetName", "s");
    family.Says(&cITSFamily::SetDescription, "SetDescription", "s");
    family.Says(&cITSFamily::SetFunds, "SetFunds", "x");
    family.Says(&cITSFamily::SetField70, "SetField70", "x");
    family.On(&cITSFamily::CountMembers, [this](const uint32_t *a) {
        Log(family.Text("CountMembers", "x", a));
        return members;
    });
    cas.Says(&nTSCASCore::cITSCASSystem::SetEditedSim, "SetEditedSim", "p", Al(true));
    services.Answer(&ifaces::SimServiceC::GetTuning, [this] { return hasTuning ? U(tuning.get()) : 0u; });
    tuning.On(&ifaces::SimTuning::GetValue, [this](const uint32_t *a) {
        Log("tuning.GetValue(" + Hex(a[0]) + ")");
        std::memcpy(reinterpret_cast<void *>(uintptr_t(a[1])), &tunedFunds[a[0] & 1], 4);
        return Al(true);
    });
    server.On(&cIGZMessageServer2::MessagePost, [](const uint32_t *a) {
        auto *const message = reinterpret_cast<cIGZMessage2Standard *>(uintptr_t(a[0]));
        Log("server.MessagePost(" + Hex(message->GetType()) + "," + Hex(message->GetData1()) + "," + Low(a[1]) + ")");
        return Al(true);
    });
}

inline SimEditorData &FullScene::AddSim(uint32_t id, uint32_t age, uint32_t gender, uint32_t species)
{
    {
        difftest::NotCounted notCounted;
        auto fresh = std::make_unique<FamilySim>("sim" + Hex(id), 0x500 + id);
        fresh->neighbor.species = species;
        fresh->outfit.species = species;
        for (Thing *thing : std::initializer_list<Thing *>{&fresh->neighbor, &fresh->neighbor.personData, &fresh->neighbor.file,
                                                           &fresh->neighbor.catalog, &fresh->outfit, &fresh->person, &fresh->ties})
            Know(*thing);
        sims[id] = std::move(fresh);
    }
    if (e->edited == 0) e->edited = id;
    FamilySim &fakes = Of(id);
    SimEditorData &sim = Access::Sims(*e)[int32_t(id)];
    sim.mSimId = id;
    sim.mAge = age;
    sim.mGender = gender;
    sim.mNeighbor = fakes.neighbor.As<cITSNeighbor>();
    sim.mOutfit = fakes.outfit.As<Outfit>();
    sim.mPerson = fakes.person.As<ifaces::cITSPerson>();
    sim.mDNA = dna.As<nTSGenetics::cITSSimDNA>();
    sim.mFirstName.FromChar(("First" + Hex(id)).c_str());
    sim.mLastName.FromChar(("Last" + Hex(id)).c_str());
    return sim;
}

inline SimEditorData &FullScene::AddStep(uint32_t id, int32_t changes, uint32_t number)
{
    SimEditorData &step = Access::Histories(*e)[int32_t(id)].mUndo.emplace_back();
    step.mChanges = changes;
    step.mPersonDataId = number;
    step.mSimId = id;
    step.mNeighbor = Of(id).neighbor.As<cITSNeighbor>();
    step.mOutfit = stored.As<Outfit>();
    step.mFirstName.FromChar("StepFirst");
    step.mLastName.FromChar("StepLast");
    step.mDescription.FromChar("StepText");
    return step;
}

inline std::string FullScene::HandlerText(cTSUIButtonHandler handler) const
{
    uint32_t code;
    std::memcpy(&code, &handler, 4);
    if (code == 0) return "null";
    for (const Access::Handler &each : Access::Handlers())
        if (code == U(ctx.image.At<void>(each.rva)) || code == U(shape::MemberCode(each.handler))) return each.name;
    return Hex(code);
}

inline void FullScene::Dump(const char *when)
{
    difftest::NotCounted notCounted;
    const std::string at = std::string(when) + ": ";
    Editor &editor = *e;
    Log(at + "family view=" + N(Access::ShowsFamily(editor)) + " made=" + N(Access::EditsMadeSim(editor)) + " rotates=" +
        N(Access::RotatesSim(editor)) + " mode=" + Hex(Access::Mode(editor)) + " selected=" + Hex(Access::SelectedSim(editor)) +
        " edits=" + Hex(Access::EditCount(editor)) + " name=" + Access::FamilyName(editor).ToChar() + " family=" +
        Tag(Access::Family(editor).Get()) + " category=" + Hex(Access::ActiveCategory(editor)) + " worn=" +
        Hex(Access::WornParts(editor)) + " tabs=" + Tag(Access::PanelTabWindow(editor).Get()) + " changes=" +
        Hex(uint32_t(editor.GetChanges())) + " species=" + Hex(editor.GetSpecies()) + " main tab=" +
        Hex(Access::MainTabs(editor).GetSelected()) + " panel tab=" + Hex(Access::PanelTabs(editor).GetSelected()) +
        " saved look=" + N(Access::SavedLook(editor).mValid));
    std::map<uint32_t, std::string> lines;
    for (const auto &[tab, panel] : Access::Panels(editor)) lines[tab] = Tag(panel.Get());
    for (const auto &[tab, line] : lines) Log(at + "panel " + Hex(tab) + " " + line);
    lines.clear();
    const cTSUITabGroup &tabs = Access::PanelTabs(editor);
    for (const auto &[tab, handler] : tabs.mEnterHandlers) lines[tab] = HandlerText(handler);
    for (const auto &[tab, handler] : tabs.mLeaveHandlers) lines[tab] += ", " + HandlerText(handler);
    for (const auto &[tab, line] : lines) Log(at + "handlers " + Hex(tab) + " " + line);
    std::set<int32_t> ids;
    for (const auto &[id, sim] : Access::Sims(editor)) ids.insert(id);
    for (const int32_t id : ids) DumpSim(Access::Sims(editor).at(id), (at + "sim " + Hex(uint32_t(id))).c_str());
    ids.clear();
    for (const auto &[id, history] : Access::Histories(editor)) ids.insert(id);
    for (const int32_t id : ids) {
        const Full::History &history = Access::Histories(editor).at(id);
        const size_t count = history.mUndo.size();
        Log(at + "history " + Hex(uint32_t(id)) + " " + N(int32_t(count)) + "," + N(int32_t(history.mRedo.size())));
        size_t index = 0;
        for (const SimEditorData &step : history.mUndo) {
            if (index < 2 || index + 3 > count) DumpSim(step, (at + "step " + N(int32_t(index))).c_str(), false); // 0x752e8a
            ++index;
        }
    }
    for (const Full::QueuedEvent &event : Access::Events(editor))
        Log(at + "event " + Hex(event.mEvent) + "," + Hex(event.mObjectId) + "," + Hex(event.mValue));
}

// ---- stand-ins, both sides ----

inline uint8_t __cdecl StandWindowEnabled(ifaces::cIGZWin *window, uint32_t id, uint32_t enabled)
{
    Log("SetWindowEnabled(" + Tag(window) + "," + Hex(id) + "," + Low(enabled) + ")");
    return 1;
}
inline void __cdecl StandOnlyInRange(void *window, uint32_t first, uint32_t count, uint32_t which)
{
    Log("EnableOnlyInRange(" + Tag(window) + "," + Hex(first) + "," + Hex(count) + "," + Hex(which) + ")");
}
inline bool StandChildFlag(ifaces::cIGZWin *window, uint32_t id, uint32_t value, uint32_t notify)
{
    Log("SetChildFlagNotify(" + Tag(window) + "," + Hex(id) + "," + Low(value) + "," + Low(notify) + ")");
    return true;
}
inline const cRZString *__cdecl StandFullName(const cRZString *first, const cRZString *last)
{
    difftest::NotCounted notCounted;
    static cRZString name;
    name.FromChar((std::string(first->ToChar()) + "+" + last->ToChar()).c_str());
    return &name;
}
inline bool __cdecl StandValidName(const cIGZString *name)
{
    Log(std::string("IsValidLotName(") + name->ToChar() + ")");
    return gFull->validName && gFull->badName != name->ToChar();
}
inline bool __cdecl StandPrice(uint32_t object, uint32_t table, int32_t index, int16_t *out)
{
    static constexpr int16_t kPrices[] = {1000, 700, 500, 300, 90};
    if (object != 0x8c9bef69 || table != 0x1009) Log("a price in " + Hex(object) + "," + Hex(table));
    *out = kPrices[index];
    return true;
}
inline cTSString *__fastcall StandTableText(cTSString *self, void *, uint16_t table, uint16_t entry, uint32_t group, uint32_t type)
{
    difftest::NotCounted notCounted;
    new (&self->mString) cRZString;
    if (type != cTSString::kStringTableType) Log("a text of type " + Hex(type));
    self->mString.FromChar((Hex(table).substr(2) + "/" + Hex(entry).substr(2) + "/" + Hex(group).substr(6)).c_str());
    return self;
}
inline nTSGenetics::DNAResourceKey *__cdecl StandPickKey(nTSGenetics::DNAResourceKey *out, uint32_t ages, uint32_t genders,
                                                         const nTSGenetics::DNAResourceKey *key)
{
    Log("ValidateOrPickSkinKey(" + Hex(ages) + "," + Hex(genders) + "," + KeyText(key) + ")");
    const nTSGenetics::DNAResourceKey found{{key->words[0], 0xc0200000u | ages << 8 | genders, 3, 4}};
    *out = found;
    return out;
}
inline void *__fastcall StandWaitBegins(void *self, void *)
{
    Log("wait cursor");
    return self;
}
inline void __fastcall StandWaitEnds(void *, void *) { Log("no wait cursor"); }
inline std::map<std::string, cTSUITabGroup *> TabGroups(Full &editor)
{
    return {{"mainTabs", &Access::MainTabs(editor)},         {"panelTabs", &Access::PanelTabs(editor)},
            {"genderTabs", &Access::GenderTabs(editor)},     {"ageTabs", &Access::AgeTabs(editor)},
            {"fitnessTabs", &Access::FitnessTabs(editor)},   {"skinToneTabs", &Access::SkinToneTabs(editor)},
            {"petGenderTabs", &Access::PetGenderTabs(editor)}, {"petAgeTabs", &Access::PetAgeTabs(editor)},
            {"petSpeciesTabs", &Access::PetSpeciesTabs(editor)}};
}
inline std::string GroupName(const cTSUITabGroup *group)
{
    difftest::NotCounted notCounted;
    for (const auto &[name, each] : TabGroups(*gFull->e))
        if (group == each) return name;
    return "<unknown>";
}
inline void __fastcall StandTabInit(cTSUITabGroup *self, void *, ifaces::cIGZWin *window, cGZWin *handler, uint32_t base,
                                    uint32_t count, uint32_t which)
{
    Log(GroupName(self) + ".Init(" + Tag(window) + "," + Tag(handler) + "," + Hex(base) + "," + Hex(count) + "," + Hex(which) +
        ")");
}
inline bool __fastcall StandTabSelect(cTSUITabGroup *self, void *, uint32_t id, uint32_t clicked, uint32_t runHandlers)
{
    Log(GroupName(self) + ".Select(" + Hex(id) + "," + Low(clicked) + "," + Low(runHandlers) + ")");
    self->mSelected = id;
    return true;
}

struct FullStands : Stands {
    using ConstructText = cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t);

    shape::StandIn windowEnabled{0x93526f, &SetWindowEnabled, &StandWindowEnabled};
    shape::StandIn onlyInRange{0x9350d2, &GZWinEnableOnlyInRange, &StandOnlyInRange};
    shape::StandIn childFlag{0x9352d8, &SetChildFlagNotify, &StandChildFlag};
    shape::StandIn fullName{0x743aef, &ui_text::JoinFullName, &StandFullName};
    shape::StandIn lotName{0x744884, &IsValidLotName, &StandValidName};
    shape::StandIn price{0x54a290, &LookupObjectBconValue, &StandPrice};
    shape::StandIn tableText{0x1d0e90, static_cast<ConstructText>(&cTSString::Construct), &StandTableText};
    shape::StandIn pickKey{0xb5e590, &nTSGenetics::ValidateOrPickSkinKey, &StandPickKey};
    shape::CodePatch waitImage{0x741842u, Code(&StandWaitBegins)}, noWaitImage{0x7418a8u, Code(&StandWaitEnds)};
    shape::CodePatch waitOurs{const_cast<uint8_t *>(&cTSUIWaitCursor_Constructor), Code(&StandWaitBegins)},
        noWaitOurs{const_cast<uint8_t *>(&cTSUIWaitCursor_Destructor), Code(&StandWaitEnds)};
    shape::StandIn tabInit{0x745cdc, &cTSUITabGroup::Init, &StandTabInit};
    shape::StandIn tabSelect{0x745a28, &cTSUITabGroup::Select, &StandTabSelect};
};

// Runs `body` on each side's editor and compares what they logged, what the editor holds afterwards, the counts and the heap.
inline void EachEditor(difftest::Context &ctx, const std::string &what, const std::function<void(FullScene &)> &body)
{
    const auto whole = [&body](FullScene &s) {
        s.Counted([&] {
            body(s);
            s.Dump("end");
        });
    };
    Both<FullScene>(ctx, what, whole, true);
}

} // namespace simedit
