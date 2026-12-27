// Differential tests for cTSWinProcSimEditorDialog (src/ui/cTSWinProcSimEditorDialog.h, lane 261226z): the constructor, the
// destructors, every slot body of its own on its four faces, and the two helpers only it calls: CASComponentList::GetActive
// and cTSUISimViewCtrl::ApplySpeciesSettings. The world is tests/ui_sim_editor_fixture.h, with a window, a view of the Sim,
// Create-a-Sim panels and the object the dialog is about.
//
// The class is abstract. Each side's object is made by its own constructor and then gets copies of its own four vtables in
// which the panels' ids are the test's, as a derived class's would be. Each case runs twice: a function entered through its
// slot, and through its RVA or our hook's adapter.
//
// Narrowings:
//  - 0x7c70b5 (the constructor) leaves its Sim's mAllCategories as the block had it, through 0x5eb16c: see
//    tests/ui_sim_editor_lite.cpp. The fixture clears it on both sides.
// Preconditions (the original reads through these unchecked):
//  - 0x7c7361 (LoadOutfit) runs with a body part system when the editor has body parts (0x7c73dc), as Init leaves it.
//  - 0x7c7548 (Bind) runs with a target: its base, 0x7c3a16, throws without one, and the harness cannot catch the game's
//    exceptions.
//  - 0x7c72b1 (DoWinProcMessage) gets a message (0x7c72b8).
//  - 0x7c3dee: a list holds no null panel (0x7c3e09); CASComponentList::Add takes none.

#include "ui_sim_editor_fixture.h"

#include "gz/cGZWin.h"
#include "gz/cIGZWinProc.h"
#include "ifaces/GscObjectTable.h"
#include "ts/cTSObject.h"
#include "ui/cTSWinProcCameraCtrl.h"
#include "ui/cTSWinProcSimEditorDialog.h"

#include <array>

namespace simedit {
namespace {

using Dialog = cTSWinProcSimEditorDialog;
using A = cTSWinProcSimEditorDialogAdapters;
using Panel = nTSUICAS::cITSUICASComponent;

const void *PrimaryTable() { return &ts2_cTSWinProcSimEditorDialog_vftable; }
const void *EditorTable() { return &ts2_cTSWinProcSimEditorDialog_editor_vftable; }
const void *DialogTable() { return &ts2_cTSWinProcSimEditorDialog_dialog_vftable; }
const void *ObjectDialogTable() { return &ts2_cTSWinProcSimEditorDialog_objectdialog_vftable; }
const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcSimEditorDialog", Dialog::kOriginalVTable, &PrimaryTable},
    {"cTSWinProcSimEditorDialog (editor)", Dialog::kOriginalEditorVTable, &EditorTable},
    {"cTSWinProcSimEditorDialog (dialog)", Dialog::kOriginalDialogVTable, &DialogTable},
    {"cTSWinProcSimEditorDialog (object dialog)", Dialog::kOriginalObjectDialogVTable, &ObjectDialogTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kPrimary = 0, kEditor = 0x8, kDialog = 0x320, kObjectDialog = 0x32c;

struct Face {
    uint32_t offset, table;
    size_t slots;
    const void *(*ours)();
};
constexpr Face kFaces[] = {{kPrimary, Dialog::kOriginalVTable, 11, &PrimaryTable},
                           {kEditor, Dialog::kOriginalEditorVTable, 95, &EditorTable},
                           {kDialog, Dialog::kOriginalDialogVTable, 31, &DialogTable},
                           {kObjectDialog, Dialog::kOriginalObjectDialogVTable, 13, &ObjectDialogTable}};

// A function of one of the faces: its RVA, its slot and our hook's adapter.
struct Entry {
    uint32_t rva, face;
    unsigned slot;
    const void *ours;
};
#define DIALOG_ENTRY(name, rva, face, slot) const Entry k##name{rva, face, slot, Code(&A::name)}
DIALOG_ENTRY(LoadOutfit, 0x7c7361, kPrimary, 8);
DIALOG_ENTRY(SetNeighborId, 0x7c7527, kPrimary, 9);
DIALOG_ENTRY(GetNeighborId, 0x7c735a, kPrimary, 10);
DIALOG_ENTRY(NotifyComponentChange, 0x7c75b6, kEditor, 18);
DIALOG_ENTRY(ApplyBodyToModel, 0x7c75a2, kEditor, 19);
DIALOG_ENTRY(CreateSim, 0x7c7297, kEditor, 85);
DIALOG_ENTRY(CopySim, 0x7c7281, kEditor, 86);
DIALOG_ENTRY(SaveEditedSim, 0x7c7471, kEditor, 93);
DIALOG_ENTRY(DoWinProcMessage, 0x7c72b1, kDialog, 3);
DIALOG_ENTRY(OnGenMessage5, 0x7c75cf, kDialog, 6);
DIALOG_ENTRY(OnGenMessage6, 0x7c763a, kDialog, 7);
DIALOG_ENTRY(Bind, 0x7c7548, kObjectDialog, 6);
#undef DIALOG_ENTRY

// What a derived class says of its panels.
uint32_t gFirstPanel, gLastPanel;
uint32_t __fastcall FirstPanelId(void *) { return gFirstPanel; }
uint32_t __fastcall LastPanelId(void *) { return gLastPanel; }
SimEditorData *__fastcall NoEditedSim(void *) { return nullptr; }

struct PanelThing : Thing {
    Thing window;
    uint32_t id;
    bool open = false;

    PanelThing(const std::string &name, uint32_t itsId) : Thing(name), window(name + ".window"), id(itsId)
    {
        window.Answer(&ifaces::cIGZWin::GetID, [this] { return id; });
        Answer(&Panel::GetWindow, [this] { return U(window.get()); });
        Answer(&Panel::IsActive, [this] { return Al(open); });
        Says(&Panel::Init, "Init", "p", Al(true));
        Says(&Panel::Update, "Update", "x", Al(true));
        Says(&Panel::NotifyPanels, "NotifyPanels", "x");
    }
};

struct DialogScene : Scene {
    uint8_t *object = nullptr;
    std::vector<const void *> tables[4];
    Thing dialogWindow{"dialogWindow"}, view{"view"}, table{"objectTable"}, target{"target"}, operand{"operand"},
        found{"found"};
    PanelThing panels[4] = {{"panel0", 0x100}, {"panel1", 0x101}, {"panel2", 0x102}, {"panel3", 0x103}};
    std::map<uint32_t, PanelThing *> children{{0x100, &panels[0]}, {0x101, &panels[1]}, {0x103, &panels[3]}};
    bool hasView = true;
    uint32_t argument = 0x11; // the target's first

    DialogScene(difftest::Context &context, int whichSide, bool directRoute) : Scene(context, whichSide, directRoute)
    {
        for (Thing *t : {&dialogWindow, &view, &table, &target, &operand, &found}) Know(*t);
        for (PanelThing &panel : panels) Know(panel), Know(panel.window);
        gFirstPanel = 0x100;
        gLastPanel = 0x103;
        using Window = ifaces::cIGZWin;
        dialogWindow.Says(&Window::SetFlag, "SetFlag", "xx");
        dialogWindow.On(&Window::GetChildInterfaceRecursive, [this](const uint32_t *a) {
            if (a[1] == cITSWinSimView::kIID) {
                Log("view asked for " + Hex(a[0]));
                if (hasView) view.HandOut(a[2]);
                return Al(hasView);
            }
            if (a[1] == Panel::kIid) {
                Log("panel asked for " + Hex(a[0]));
                const auto it = children.find(a[0]);
                if (it != children.end()) it->second->HandOut(a[2]);
                return Al(it != children.end());
            }
            Log("child asked for " + Hex(a[0]) + "," + Hex(a[1])); // the camera's buttons, which are not there
            return Al(false);
        });
        // The view goes when the editor has stopped, or with the dialog.
        view.Do(2, 0, [this](const uint32_t *) {
            Log("view let go, body part system " + Tag(At<const void *>(0x10)));
            return --view.net, 1u;
        });
        view.Says(&cITSWinSimView::LoadProperties, "LoadProperties", "");
        view.Says(&cITSWinSimView::SetOutfit, "SetOutfit", "pxxb");
        view.Says(&cITSWinSimView::RotateYaw, "RotateYaw", "x");
        view.Says(&cITSWinSimView::SetCameraTilt, "SetCameraTilt", "xxb", Al(true));
        view.Says(&cITSWinSimView::ApplySpeciesSettings, "ApplySpeciesSettings", "");
        globals.Answer(&cITSGlobals::GetObjectTable, [this] { return U(table.get()); });
        table.On(&ifaces::GscObjectTable::FindObject, [this](const uint32_t *a) {
            Log("FindObject(" + Hex(a[0]) + ")");
            return U(found.get());
        });
        operand.Answer(&cITSObjectHandle::GetObjectId, [] { return Ax(0x77); });
        target.On(&cTSObject::GetArgument, [this](const uint32_t *a) {
            Log("target.GetArgument(" + Hex(a[0]) + ")");
            return Ax(argument);
        });
    }

    SimEditorData &Sim() { return *reinterpret_cast<SimEditorData *>(object + 0x38); }
    template <class T> T &At(uint32_t offset) { return *reinterpret_cast<T *>(object + offset); }

    void Construct(uint32_t features)
    {
        object = static_cast<uint8_t *>(::operator new(Dialog::kSize));
        std::memset(object, 0xa7, Dialog::kSize);
        void *const answer = Call<void *>(0x7c70b5, &cTSWinProcSimEditorDialog_Constructor, object, features);
        Log(answer == object ? "constructed" : "the constructor answers something else");
        Sim().mAllCategories = false;
        difftest::NotCounted notCounted;
        for (size_t i = 0; i < 4; ++i) {
            const Face &face = kFaces[i];
            Log("table " + N(vtpair::IsTableOf(vtpair::WordAt(object, face.offset),
                                               side == 0 ? vtpair::Side::Original : vtpair::Side::Ours, face.table)));
            void *const *const own = shape::VTableAt(object, face.offset);
            tables[i].assign(own, own + face.slots);
        }
        tables[0][6] = Code(&FirstPanelId);
        tables[0][7] = Code(&LastPanelId);
        for (size_t i = 0; i < 4; ++i) At<const void *const *>(kFaces[i].offset) = tables[i].data();
    }
    // A dialog that edits the neighbour, whose window is there.
    void Begin(uint32_t features = kFeatureBodyParts)
    {
        Construct(features);
        Virtual<bool>(kEditor, 83); // Init
        Sim().mOutfit = outfit.As<Outfit>();
        Sim().mNeighbor = neighbor.As<cITSNeighbor>();
        Sim().mDNA = dna.As<nTSGenetics::cITSSimDNA>();
        At<int32_t>(0x358) = 0x11;
        Virtual<void>(kEditor, 11); // ClearChanged
        Log("begins");
    }
    void TakeView() { At<cTSUISimViewCtrl>(0x34c).mSimView = view.As<cITSWinSimView>(); }
    void TakePanels()
    {
        for (PanelThing &panel : panels) Counted([&] { At<CASComponentList>(0x340).Add(panel.As<Panel>()); });
    }
    void Dump(const char *when)
    {
        const auto word = [this](uint32_t at) { return shape::Word(object, at); };
        const auto tag = [&](uint32_t at) { return Tag(reinterpret_cast<void *>(uintptr_t(word(at)))); };
        std::string list;
        {
            difftest::NotCounted notCounted;
            for (const auto &panel : At<CASComponentList>(0x340).mComponents) list += Tag(panel.Get()) + " ";
        }
        Log(std::string(when) + ": counts=" + Hex(word(4)) + "," + Hex(word(0x324)) + " body=" + tag(0x10) + " species=" +
            Hex(word(0x14)) + " changes=" + Hex(word(0x18)) + " features=" + Hex(word(0x1c)) + " window=" + tag(0x328) +
            " busy=" + N(object[0x330]) + " state=" + Hex(word(0x334)) + " target=" + tag(0x338) + " object=" + tag(0x33c) +
            " view=" + tag(0x350) + " camera=" + tag(0x354) + " neighbor=" + N(int32_t(word(0x358))) + " panels=" + list);
        DumpSim(Sim(), when);
    }
    void Finish()
    {
        if (!object) return;
        Dump("end");
        Call<void>(0x6fbb98, &cTSWinProcSimEditorDialog_Destructor, object);
        ::operator delete(object);
    }

    template <class R, class... Args> R Virtual(uint32_t face, unsigned slot, Args... args)
    {
        const auto fn = reinterpret_cast<R(__thiscall *)(void *, Args...)>(shape::VTableAt(object, face)[slot]);
        return Counted([&] { return fn(object + face, args...); });
    }
    template <class R, class... Args> R Do(const Entry &entry, Args... args)
    {
        return direct ? Call<R>(entry.rva, entry.ours, object + entry.face, args...)
                      : Virtual<R>(entry.face, entry.slot, args...);
    }
};

void EachSide(difftest::Context &ctx, const std::string &what, const std::function<void(DialogScene &)> &body)
{
    Both<DialogScene>(ctx, what, body);
}

WindowMessage MessageOf(uint32_t id)
{
    WindowMessage message{};
    message.id = id;
    return message;
}

} // namespace

// ---- life ----

DIFF_TEST(SimEditorDialog_Life, 0x7c70b5) // with 0x6fbb98 and 0x7c7144
{
    Stands stands;
    const auto fill = [](DialogScene &s) {
        s.TakeView();
        s.TakePanels();
        s.Sim().mOutfit = s.outfit.As<Outfit>();
        s.At<ifaces::cIGZWin *>(0x328) = s.dialogWindow.As<ifaces::cIGZWin>();
        ++s.dialogWindow.net;
    };
    for (const uint32_t features : {0u, 1u, 2u, 3u}) {
        EachSide(ctx, "features " + Hex(features), [&](DialogScene &s) {
            s.Construct(features);
            s.Dump("new");
            fill(s);
        });
    }
    for (const uint32_t flags : {0u, 1u, 2u, 0x101u, 0x100u}) {
        EachSide(ctx, "deleted " + Hex(flags), [&](DialogScene &s) {
            s.Construct(0);
            fill(s);
            // Our deleting destructor is the compiler's, reached through our table (its RVA is not hooked).
            void *const answer = s.direct && s.side == 0 ? s.Call<void *>(0x7c7144, nullptr, s.object, flags)
                                                         : s.Virtual<void *>(kPrimary, 3, flags);
            Log(answer == s.object ? "answers the object" : "answers something else");
            if (!(flags & 1)) ::operator delete(s.object);
            else ++s.blocks; // the block was the test's
            s.object = nullptr;
        });
    }
}

DIFF_TEST(SimEditorDialog_Interfaces, 0x7c741f)
{
    Stands stands;
    for (const uint32_t riid : {1u, cIGZWinProc::kIid, cITSObjectDialog::kIID, cITSUISimEditor::kIid, 0u, 0xdeadbeefu}) {
        EachSide(ctx, "asked for " + Hex(riid), [&](DialogScene &s) {
            s.Construct(0);
            s.Virtual<uint32_t>(kPrimary, 1); // held, so that a Release does not delete it
            for (const Face &face : kFaces) {
                void *out = &s;
                const bool has = s.Virtual<bool>(face.offset, 0, riid, &out);
                Log("face " + Hex(face.offset) + " " + N(has) +
                    (has ? " +" + Hex(uint32_t(static_cast<uint8_t *>(out) - s.object)) : out == &s ? " untouched" : " cleared"));
                Log("null " + N(s.Virtual<bool>(face.offset, 0, riid, static_cast<void **>(nullptr))));
                Log("one more " + N(s.Virtual<uint32_t>(face.offset, 1)));
                Log("one less " + N(s.Virtual<uint32_t>(face.offset, 2)));
                s.Dump("asked");
            }
        });
    }
}

// ---- the neighbour ----

DIFF_TEST(SimEditorDialog_LoadOutfit, 0x7c7361)
{
    Stands stands;
    for (const uint32_t features : {0u, 1u}) {
        for (int variant = 0; variant < 6; ++variant) {
            EachSide(ctx, "features " + Hex(features) + " variant " + N(variant), [&](DialogScene &s) {
                s.Begin(features);
                if (variant == 1) s.At<int32_t>(0x358) = 0;
                if (variant == 2) s.At<int32_t>(0x358) = 0x33; // no such neighbour
                if (variant == 3) s.storedLoads = false;
                if (variant == 4) s.neighbor.hasPersonData = false;
                if (variant == 5) s.At<int32_t>(0x358) = 0x22;
                Log("loaded " + N(s.Do<bool>(kLoadOutfit)));
                s.Dump("loaded");
            });
        }
    }
}

DIFF_TEST(SimEditorDialog_NeighborId, 0x7c7527) // with 0x7c735a
{
    Stands stands;
    for (const int32_t id : {0, 0x11, 0x22, -1}) {
        for (const uint32_t load : {0u, 1u, 0xff00u}) {
            EachSide(ctx, "neighbour " + N(id) + " load " + Hex(load), [&](DialogScene &s) {
                s.Begin();
                Log("before " + N(s.Do<int32_t>(kGetNeighborId)));
                s.Do<void>(kSetNeighborId, id, load);
                Log("after " + N(s.Do<int32_t>(kGetNeighborId)));
            });
        }
    }
}

DIFF_TEST(SimEditorDialog_Bind, 0x7c7548)
{
    Stands stands;
    for (const uint32_t argument : {0x22u, 0u, 0x11u, 0xfffeu}) {
        for (const bool hasOperand : {true, false}) {
            EachSide(ctx, "argument " + Hex(argument) + N(hasOperand), [&](DialogScene &s) {
                s.Begin();
                s.argument = argument;
                s.At<void *>(0x338) = s.target.get();
                s.At<uint32_t>(0x334) = 3;
                s.Do<void>(kBind, hasOperand ? s.operand.get() : nullptr, static_cast<const void *>(&s));
            });
        }
    }
}

DIFF_TEST(SimEditorDialog_CreateSim, 0x7c7297) // with 0x7c7281
{
    Stands stands;
    for (const uint32_t features : {0u, 1u}) {
        for (const int32_t id : {0x22, 0, -1}) {
            EachSide(ctx, "makes " + N(id) + " features " + Hex(features), [&](DialogScene &s) {
                s.Begin(features);
                s.createdId = id;
                Log("made " + N(s.Do<int32_t>(kCreateSim, 2u, 1u)));
            });
            EachSide(ctx, "copies to " + N(id) + " features " + Hex(features), [&](DialogScene &s) {
                s.Begin(features);
                s.createdId = id;
                Log("made " + N(s.Do<int32_t>(kCopySim, 0x11)));
            });
        }
    }
}

DIFF_TEST(SimEditorDialog_SaveEditedSim, 0x7c7471)
{
    Stands stands;
    for (const uint32_t features : {0u, 1u}) {
        for (const uint32_t species : {1u, 2u, 4u, 8u}) {
            for (int variant = 0; variant < 5; ++variant) {
                EachSide(ctx, "features " + Hex(features) + " species " + Hex(species) + " variant " + N(variant),
                         [&](DialogScene &s) {
                             s.Begin(features);
                             s.stored.species = species;
                             if (variant == 1) s.At<int32_t>(0x358) = 0;
                             if (variant == 2) s.tables[1][80] = Code(&NoEditedSim);
                             if (variant == 3) s.storedLoads = false;
                             if (variant == 4) s.storesOutfit = false;
                             s.Do<void>(kSaveEditedSim);
                         });
            }
        }
    }
}

// ---- the window ----

DIFF_TEST(SimEditorDialog_WindowComesAndGoes, 0x7c75cf) // with 0x7c763a, 0x7c724d and 0x7c71ce
{
    Stands stands;
    for (const uint32_t features : {0u, 1u}) {
        for (int variant = 0; variant < 9; ++variant) {
            EachSide(ctx, "features " + Hex(features) + " variant " + N(variant), [&](DialogScene &s) {
                s.Construct(features);
                s.At<int32_t>(0x358) = variant == 1 ? 0 : 0x11;
                if (variant == 2) s.hasView = false;
                if (variant == 3) gLastPanel = gFirstPanel; // one
                if (variant == 4) gLastPanel = gFirstPanel - 1; // none
                if (variant == 5) s.children.clear();
                if (variant == 6) s.panels[1].id = 0x100; // another panel with the first one's window id
                if (variant == 7) s.storedLoads = false;
                if (variant == 8) gFirstPanel = 0x80000000u, gLastPanel = 0x80000001u, s.children[0x80000001u] = &s.panels[2];
                WindowMessage message = MessageOf(0);
                Log("comes " + N(s.Do<bool>(kOnGenMessage5, variant == 0 && features == 0 ? nullptr : s.dialogWindow.get(),
                                            &message)));
                s.Dump("came");
                Log("goes " + N(s.Do<bool>(kOnGenMessage6, s.dialogWindow.get(), &message)));
                s.Dump("gone");
            });
        }
    }
}

DIFF_TEST(SimEditorDialog_Tick, 0x7c72b1) // with 0x7c7585
{
    Stands stands;
    for (const bool hasView : {true, false}) {
        for (const bool hasPanels : {true, false}) {
            for (const int32_t changes : {0, 1, -1, 0x40000000}) {
                EachSide(ctx, "view " + N(hasView) + " panels " + N(hasPanels) + " changes " + Hex(uint32_t(changes)),
                         [&](DialogScene &s) {
                             s.Begin();
                             if (hasView) s.TakeView();
                             if (hasPanels) s.TakePanels();
                             s.Virtual<void>(kEditor, 10, changes); // MarkChanged
                             WindowMessage message = MessageOf(WindowMessage::kTick);
                             for (int i = 0; i < 2; ++i) {
                                 Log("tick " + N(s.Do<bool>(kDoWinProcMessage, s.dialogWindow.get(), &message)));
                                 s.Dump("ticked");
                             }
                         });
            }
        }
    }
    // The camera's buttons turn and zoom the view.
    for (const bool turns : {true, false}) {
        for (const bool zooms : {true, false}) {
            EachSide(ctx, "camera turns " + N(turns) + " zooms " + N(zooms), [&](DialogScene &s) {
                s.Begin();
                s.TakeView();
                cTSWinProcCameraCtrl *camera = nullptr;
                s.Counted([&] { camera = new cTSWinProcCameraCtrl(nullptr); });
                s.At<cTSUISimViewCtrl>(0x34c).mCameraCtrl = camera;
                camera->mTurnSpeed = turns ? 0.25f : 0.0f;
                camera->mZoomSpeed = zooms ? 0.125f : 0.0f;
                WindowMessage message = MessageOf(WindowMessage::kTick);
                Log("tick " + N(s.Do<bool>(kDoWinProcMessage, s.dialogWindow.get(), &message)));
                s.Counted([&] { s.At<cTSUISimViewCtrl>(0x34c).mCameraCtrl = nullptr; });
            });
        }
    }
    // The rest are the window procedure's.
    for (const uint32_t id : {0u, 1u, 0x1bu, 0x1du, uint32_t(cRZWinProc4::kGenMessage5), uint32_t(cRZWinProc4::kGenMessage6)}) {
        EachSide(ctx, "message " + Hex(id), [&](DialogScene &s) {
            s.Begin();
            s.TakePanels();
            WindowMessage message = MessageOf(id);
            Log("answer " + N(s.Do<bool>(kDoWinProcMessage, s.dialogWindow.get(), &message)));
        });
    }
}

DIFF_TEST(SimEditorDialog_NotifyComponentChange, 0x7c75b6) // with 0x7c3dee
{
    Stands stands;
    for (uint32_t open = 0; open < 16; ++open) {
        EachSide(ctx, "open " + Hex(open), [&](DialogScene &s) {
            s.Begin();
            s.Do<void>(kNotifyComponentChange, 1u);
            s.TakePanels();
            for (uint32_t i = 0; i < 4; ++i) s.panels[i].open = (open >> i & 1) != 0;
            for (const uint32_t what : {0u, 0x80000001u}) s.Do<void>(kNotifyComponentChange, what);
            Log("active " + Tag(s.Call<void *>(0x7c3dee, Code(&CASComponentListAdapters::GetActive), s.object + 0x340)));
        });
    }
}

DIFF_TEST(SimEditorDialog_ApplyBodyToModel, 0x7c75a2) // with 0x7c4136
{
    Stands stands;
    for (const uint32_t features : {0u, 1u}) {
        for (const bool hasView : {true, false}) {
            for (const bool hasModel : {true, false}) {
                EachSide(ctx, "features " + Hex(features) + " view " + N(hasView) + " model " + N(hasModel),
                         [&](DialogScene &s) {
                             s.Begin(features);
                             if (hasView) s.TakeView();
                             if (hasModel) HoldModel(s.Sim(), s.model);
                             s.Do<void>(kApplyBodyToModel);
                         });
            }
        }
    }
}

} // namespace simedit
