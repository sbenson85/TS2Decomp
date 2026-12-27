#pragma once
// What the tests of the personality and the relationship panel share (tests/ui_winproc_panel_personality.cpp,
// tests/ui_winproc_panel_relationships.cpp): on the live mode panels' world (tests/ui_live_panel_fx.h) a selected Sim with
// person data, fill bars that the COM makes, the two message servers, and stand-ins on both sides for the popups' and the
// grid's base classes, which have tests of their own. The stand-ins log their arguments.
//
// fakes: cITSWinProcFillBar, cITSWinProcStepFillBar, cITSPerson, cITSObject, cITSObjectSelector, cITSCatalogResource,
// fakes: cIGZWin, cIGZWinTextEdit, cIGZMessage2Standard
#include "ui_live_panel_fx.h"

#include "ui/cTSWinProcGrid.h"
#include "ui/cTSWinProcPopup.h"

#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace panelfx {

using namespace livefx;

constexpr uint32_t kIidMessageTarget = 0xe98b2f57;
inline std::string B(uint32_t answer) { return (answer & 0xff) != 0 ? "true" : "false"; } // a bool result: only al counts

// A fill bar as the COM makes it: both of its interfaces are slots of one face.
struct FillBar : Obj {
    Obj proc;
    bool attaches = true; // what the window procedure says to its window
    int32_t value = 0;
    bool changed = false;
    explicit FillBar(const std::string &label) : Obj(label), proc(label + ".proc")
    {
        proc.On<6, 2>([this](const uint32_t *) { return attaches ? 1u : 0xabcdef00u; });
        proc.On<7, 2>([](const uint32_t *) { return 1u; });
        On<3, 0>([this](const uint32_t *) { return U(&proc); });
        Note<4>("SetOrientation");
        Note<5>("SetStyle");
        Note<6>("SetMin");
        Note<7>("SetMax");
        On<8, 3>([this](const uint32_t *a) {
            value = static_cast<int32_t>(a[0]);
            return Log(name + ".SetValue(" + N(value) + "," + B(a[1]) + "," + B(a[2]) + ")"), 0u;
        });
        Note<9>("SetUpperLimit");
        Note<10>("SetLowerLimit");
        On<11, 1>([this](const uint32_t *a) {
            changed = (a[0] & 0xff) != 0;
            return Log(name + ".SetChanged(" + B(a[0]) + ")"), 0u;
        });
        On<12, 1>([this](const uint32_t *a) { return Log(name + ".SetEditable(" + B(a[0]) + ")"), 0u; });
        On<14, 1>([this](const uint32_t *a) { return Log(name + ".SetHostWindow(" + NameOf(a[0]) + ")"), 0u; });
        Get<15>(value);
        On<22, 0>([this](const uint32_t *) { return 0xabcdef00u | (changed ? 1u : 0u); });
        Note<25>("SetStep");
    }
    template <int S> void Note(const char *what)
    {
        On<S, 1>([this, what](const uint32_t *a) {
            return Log(name + "." + what + "(" + N(static_cast<int32_t>(a[0])) + ")"), 0u;
        });
    }
};

// The selected Sim, with its object and its person data.
struct Sim : Obj {
    Obj object, info, catalog;
    Obj *objectObj = &object, *infoObj = &info, *catalogObj = &catalog, *currentInteraction = nullptr,
        *selectedInteraction = nullptr;
    uint16_t data[256] = {};
    uint32_t guid = 0x1234, row = 12, objectId = 40, body = 1;
    bool human = true, toddler = false, child = false, onLot = true;
    std::string simName = "Ada", biography = "  a life  ";
    explicit Sim(const std::string &label)
        : Obj(label), object(label + ".object"), info(label + ".info"), catalog(label + ".catalog")
    {
        faces[0x5a69d3d5] = this;
        GetObj<8>(objectObj);
        On<10, 2>([this](const uint32_t *a) {
            if (a[0] >= 256 || (a[1] & 0xff) != 1) std::abort();
            return 0x7b7b0000u | data[a[0]]; // only the low half is the answer
        });
        On<11, 3>([this](const uint32_t *a) {
            if (a[0] >= 256) std::abort();
            data[a[0]] = static_cast<uint16_t>(a[1]);
            return Log(name + ".SetPersonData(" + X(a[0]) + "," + N(static_cast<int16_t>(a[1])) + "," + N(a[2]) + ")"), 0u;
        });
        On<12, 0>([this](const uint32_t *) { return U(data); });
        Get<21>(body);
        On<38, 0>([this](const uint32_t *) { return 0xabcdef00u | (human ? 1u : 0u); });
        On<40, 0>([this](const uint32_t *) { return 0xabcdef00u | (toddler ? 1u : 0u); });
        On<41, 0>([this](const uint32_t *) { return 0xabcdef00u | (child ? 1u : 0u); });
        On<57, 0>([this](const uint32_t *) { return 0x5a5a0000u | (row & 0xffff); });
        GetObj<132>(currentInteraction);
        GetObj<133>(selectedInteraction);
        object.On<47, 0>([this](const uint32_t *) { return 0x5a5a0000u | (objectId & 0xffff); });
        object.GetObj<61>(infoObj);
        object.On<188, 0>([this](const uint32_t *) { return 0xabcdef00u | (onLot ? 1u : 0u); });
        info.Get<28>(guid);
        info.On<49, 1>([this](const uint32_t *a) { return Hand(a[0], simName); });
        info.On<53, 1>([this](const uint32_t *a) { return Hand(a[0], biography); });
        info.GetObj<54>(catalogObj);
        catalog.On<13, 1>([this](const uint32_t *a) {
            return Log(catalog.name + ".SetText('" + std::string(Text(a[0])) + "')"), 1u;
        });
    }
    static uint32_t Hand(uint32_t out, const std::string &text)
    {
        reinterpret_cast<cIGZString *>(out)->Copy(cRZString(text));
        return 1;
    }
    void Watch(World &world) const
    {
        for (const Obj *part : {static_cast<const Obj *>(this), &object, &info, &catalog}) world.watched.push_back(part);
    }
};

// The text edit window of a biography.
struct TextEdit : Control {
    cRZString text;
    TextEdit(const std::string &label, uint32_t id) : Control(label, id, 0x231a1c57)
    {
        On<28, 0>([this](const uint32_t *) { return Log(name + ".ScrollToTop"), 1u; });
        On<48, 0>([this](const uint32_t *) { return U(text.ToChar()); });
        On<50, 2>([this](const uint32_t *a) {
            return Log(name + ".SetText('" + std::string(Text(a[0])) + "'," + B(a[1]) + ")"), 1u;
        });
        On<72, 1>([this](const uint32_t *a) { return Log(name + ".SetInsertIndex(" + X(a[0]) + ")"), 1u; });
        On<81, 2>([this](const uint32_t *a) { return Log(name + ".SetSelection(" + N(a[0]) + "," + N(a[1]) + ")"), 1u; });
        On<82, 1>([this](const uint32_t *a) { return Log(name + ".SetFlagBits(" + X(a[0]) + ")"), 1u; });
        On<84, 1>([this](const uint32_t *a) { return Log(name + ".ClearFlagBits(" + X(a[0]) + ")"), 1u; });
    }
};

// A message of the game's (cIGZMessage2Standard).
struct GameMessage : Obj {
    uint32_t type, data1;
    GameMessage(uint32_t itsType, uint32_t itsData1) : Obj("message"), type(itsType), data1(itsData1)
    {
        faces[0x65297976] = this;
        Get<4>(type);
        Get<9>(data1);
    }
};

struct PanelWorld : SeasonsWorld {
    Win window{"panel", 0x500}, outer{"outer", 0x501};
    Obj messageServer2{"messageServer2"}, target{"windowTarget"};
    Sim sim{"sim"}, otherSim{"otherSim"};
    Obj *selected = &sim;
    bool cheats = false;
    // What the stood-in bases answer.
    bool popupLoads = true, popupShown = false, popupAttaches = true, gridAttaches = true;
    // The COM: the bars it made, those whose window procedure refuses its window, and the classes it does not have.
    std::vector<FillBar *> bars;
    std::set<size_t> refusing;
    std::set<uint32_t> noClass;
    std::function<Obj *(uint32_t classId, uint32_t iid)> makeOther = [](uint32_t, uint32_t) { return nullptr; };
    static inline PanelWorld *sWorld = nullptr;

    explicit PanelWorld(difftest::Context &ctx) : SeasonsWorld(ctx)
    {
        const Handler services = framework.on[5];
        framework.On<5, 3>([this, services](const uint32_t *a) {
            Obj *server = nullptr;
            if (a[0] == 0x64063387 && a[1] == 0xc1085722) server = &messageServer;
            if (a[0] == 0x04fa845b && a[1] == 0x652294c7) server = &messageServer2;
            if (!server) return services(a);
            ++server->refs;
            Put(a[2], server);
            return 1u;
        });
        messageServer.faces[0xc1085722] = &messageServer;
        messageServer.On<5, 2>([](const uint32_t *a) { return Log("add " + NameOf(a[0]) + " " + X(a[1])), 1u; });
        messageServer.On<6, 2>([](const uint32_t *a) { return Log("remove " + NameOf(a[0]) + " " + X(a[1])), 1u; });
        // The target here is a face of the object under test.
        messageServer2.On<5, 2>([](const uint32_t *a) { return Log("add2 " + X(a[1])), 1u; });
        messageServer2.On<6, 2>([](const uint32_t *a) { return Log("remove2 " + X(a[1])), 1u; });
        window.faces[kIidMessageTarget] = &target;
        window.parent = &outer;
        for (Win *w : {&window, &outer}) {
            w->flags = 1;
            Watch(*w);
        }
        globals.On<31, 0>([this](const uint32_t *) { return 0xabcdef00u | (cheats ? 1u : 0u); });
        bridge.GetObj<9>(selected);
        toolbar.On<4, 0>([](const uint32_t *) { return Log("toolbar.MarkModified"), 0u; });
        winMgr.On<38, 1>([](const uint32_t *a) { return Log("winMgr.SetFocus(" + NameOf(a[0]) + ")"), 1u; });
        window.On<6, 0>([this](const uint32_t *) { return U(winMgrService); });
        sim.Watch(*this);
        otherSim.guid = 0x1235;
        otherSim.objectId = 0xffd8; // -40
        otherSim.simName = "Cy";
        otherSim.Watch(*this);
        for (const Obj *object : {&messageServer, &messageServer2, &target}) watched.push_back(object);
        sWorld = this;
    }
    ~PanelWorld() { sWorld = nullptr; }

    void Watch(const Win &w)
    {
        watched.push_back(&w);
        watched.push_back(&w.gen);
    }
    // A child of `parent`, made and counted with the rest.
    Win &AddWin(Win &parent, const std::string &label, uint32_t id)
    {
        Win &child = Make<Win>(label, id);
        child.gen.On<3, 0>([&child](const uint32_t *) { return U(&child); });
        Watch(child);
        parent.children.push_back(&child);
        return child;
    }
    template <class T> T &AddControl(Win &parent, const std::string &label, uint32_t id)
    {
        T &child = Make<T>(label, id);
        Watch(child.window);
        parent.children.push_back(&child);
        return child;
    }
    static void Remove(Win &parent, uint32_t id)
    {
        std::erase_if(parent.children, [id](const Obj *child) { return child->win->id == id; });
    }
    void RemoveBridge() { bridgeObj = nullptr; }
    void RemoveGlobals() { cells.Set(0x10cc288, nullptr), cells.Set(0x10c9378, nullptr); }
    void RemoveToolbar() { cells.Set(0x10cc28c, nullptr), cells.Set(0x10c9378, nullptr); }

    uint32_t MakeObject(uint32_t classId, uint32_t iid, uint32_t out)
    {
        Log("create " + X(classId) + " " + X(iid));
        Put(out, nullptr);
        if (noClass.count(classId)) return 0xabcdef00u; // only al is the answer
        const bool isBar = (classId == 0x4bdf049e && iid == 0x6bdf04ba) || (classId == 0xcc30c4fb && iid == 0xcc30c503);
        Obj *object = nullptr;
        if (isBar) {
            FillBar &bar = Make<FillBar>("bar" + N(static_cast<int32_t>(bars.size())));
            bar.attaches = refusing.count(bars.size()) == 0;
            difftest::NotCounted quiet;
            bars.push_back(&bar);
            object = &bar;
        } else {
            object = makeOther(classId, iid);
        }
        if (!object) std::abort(); // a class no test expects
        ++object->refs;
        Put(out, object);
        return 1;
    }
};

inline WindowMessage Message(uint32_t id, uint32_t param1 = 0, uint32_t param2 = 0)
{
    WindowMessage message{};
    message.id = id;
    message.param1 = static_cast<int32_t>(param1);
    message.param2 = static_cast<int32_t>(param2);
    return message;
}

// ---- stand-ins -------------------------------------------------------------------------------------------------------

inline cIGZCOM *__cdecl StandCOM()
{
    static Obj com("com");
    com.On<3, 3>([](const uint32_t *a) { return PanelWorld::sWorld->MakeObject(a[0], a[1], a[2]); });
    return com.As<cIGZCOM>();
}

inline std::string RectText(const int32_t *r) { return N(r[0]) + "," + N(r[1]) + "," + N(r[2]) + "," + N(r[3]); }

// Its script sets also find the windows of the script by id.
inline bool __cdecl StandLoadPanelScript(uint32_t instance, cIGZUnknown *arg, cIGZWinProc *proc,
                                         cIGZScriptableControlSet **out, bool screenSized)
{
    const bool loaded = StandLoadUIScript(instance, arg, proc, out, screenSized);
    if (out && *out) {
        difftest::NotCounted quiet;
        const Win *const window = Find(gWorld->scripts, instance);
        reinterpret_cast<Obj *>(*out)->On<7, 1>([window](const uint32_t *a) {
            return window ? U(Win::WindowOf(window->Find(a[0], true))) : 0u;
        });
    }
    return loaded;
}

using PopupFace = cITSWinProcPopup;
inline bool __fastcall StandPopupLoad(PopupFace *) { return Log("popup.LoadWindow"), PanelWorld::sWorld->popupLoads; }
// Which popup it is: its script.
inline std::string ScriptOf(PopupFace *face) { return X(CallSlot<uint32_t>(static_cast<cTSWinProcPopup *>(face), 25)); }
inline bool __fastcall StandPopupDestroy(PopupFace *face) { return Log("popup.DestroyWindow " + ScriptOf(face)), true; }
inline void __fastcall StandPopupHide(PopupFace *face) { Log("popup.Hide " + ScriptOf(face)); }
inline void __fastcall StandPopupShow(PopupFace *face)
{
    Log("popup.Show in " + NameOf(U(static_cast<cTSWinProcPopup *>(face)->mParentWindow.mObject)));
}
inline bool __fastcall StandPopupIsShown(PopupFace *) { return PanelWorld::sWorld->popupShown; }
inline void __fastcall StandPopupAnchor(PopupFace *, void *, int32_t x, int32_t y, uint32_t width)
{
    Log("popup.SetAnchorPosition(" + N(x) + "," + N(y) + "," + N(static_cast<int32_t>(width)) + ")");
}
inline void __fastcall StandPopupAvoid(PopupFace *, void *, const int32_t *rect)
{
    Log("popup.SetAvoidRect(" + RectText(rect) + ")");
}
inline void __fastcall StandPopupUnion(PopupFace *, void *, const int32_t *rect)
{
    Log("popup.UnionAvoidRect(" + RectText(rect) + ")");
}
inline void __fastcall StandPopupLayout(cTSWinProcPopup *) { Log("popup.UpdateLayout"); }
inline bool __fastcall StandPopupMessage(cTSWinProcPopup *, void *, void *window, WindowMessage *message)
{
    return Log("popup.DoWinProcMessage(" + NameOf(U(window)) + "," + X(message->id) + ")"), true;
}
inline bool __fastcall StandPopupAttach(cTSWinProcPopup *popup, void *, void *window, WindowMessage *)
{
    Log("popup.OnGenMessage5(" + NameOf(U(window)) + ")");
    popup->mWindow.Assign(window);
    return PanelWorld::sWorld->popupAttaches;
}
inline bool __fastcall StandPopupDetach(cTSWinProcPopup *popup, void *, void *window, WindowMessage *)
{
    Log("popup.OnGenMessage6(" + NameOf(U(window)) + ")");
    popup->mWindow.Assign(nullptr);
    return true;
}

inline std::string GridText(const cTSWinProcGrid *grid)
{
    return "margins " + N(grid->mThumbMarginX[0]) + N(grid->mThumbMarginX[1]) + N(grid->mThumbMarginY[0]) +
           N(grid->mThumbMarginY[1]) + ", cells " + N(static_cast<int32_t>(grid->mMaxCells[0])) + "/" +
           N(static_cast<int32_t>(grid->mMaxCells[1])) + ", rows " + N(static_cast<int32_t>(grid->mRows[0])) + "/" +
           N(static_cast<int32_t>(grid->mRows[1])) + ", flags " + X(grid->mFlags);
}
inline bool __fastcall StandGridAttach(cTSWinProcGrid *grid, void *, void *window, WindowMessage *)
{
    Log("grid.OnGenMessage5(" + NameOf(U(window)) + "), " + GridText(grid));
    grid->mWindow = static_cast<ifaces::cIGZWin *>(window);
    return PanelWorld::sWorld->gridAttaches;
}
inline bool __fastcall StandGridDetach(cTSWinProcGrid *grid, void *, void *window, WindowMessage *)
{
    Log("grid.OnGenMessage6(" + NameOf(U(window)) + ")");
    grid->mWindow = static_cast<ifaces::cIGZWin *>(nullptr);
    return true;
}
inline bool __fastcall StandGridMessage(cTSWinProcGrid *, void *, void *window, WindowMessage *message)
{
    return Log("grid.DoWinProcMessage(" + NameOf(U(window)) + "," + X(message->id) + ")"), true;
}
inline bool __fastcall StandGridCommand(cTSWinProcGrid *, void *, void *window, WindowMessage *message)
{
    Log("grid.OnCommand(" + NameOf(U(window)) + "," + X(static_cast<uint32_t>(message->param1)) + ")");
    return true;
}
inline bool __fastcall StandGridButton(cTSWinProcGrid *, void *, void *window, WindowMessage *message)
{
    const auto button = static_cast<uint32_t>(message->param2);
    Log("grid.OnGridCommand(" + NameOf(U(window)) + "," + X(button) + ")");
    return button == 0x1004;
}
inline void __fastcall StandGridSetPage(cTSWinProcGrid *grid, void *, uint32_t page)
{
    Log("grid.SetPage(" + N(static_cast<int32_t>(page)) + ") of " +
        N(static_cast<int32_t>(CallSlot<uint32_t>(grid, 25))) + " items");
}
inline void __fastcall StandGridLayout(cITSWinProcGrid *face)
{
    auto *const grid = static_cast<cTSWinProcGrid *>(face);
    Log("grid.UpdateLayout of " + N(static_cast<int32_t>(CallSlot<uint32_t>(grid, 25))) + " items");
}

// A virtual member of a base class on both sides: the image's code, the body in our table, and what the hook row installs
// (an adapter that may have the body in it).
template <class Stand> struct BaseStand {
    shape::CodePatch image, ours, hooked;
    BaseStand(uint32_t rva, const void *ourTable, int slot, Stand *stand)
        : image(rva, shape::CodeOf(stand)), ours(static_cast<void *const *>(ourTable)[slot], shape::CodeOf(stand)),
          hooked(Replacement(rva), shape::CodeOf(stand))
    {
    }
    static void *Replacement(uint32_t rva)
    {
        const HookSpec *const row = hookedtable::HookAt(rva);
        if (!row) std::abort();
        return const_cast<void *>(reinterpret_cast<const void *>(row->replacement));
    }
};

struct PanelStands {
    shape::CodePatch gameNew{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624, shape::CodeOf(&GameDelete)};
    shape::CodePatch gameAtexit{0x824cbe, shape::CodeOf(&NoAtexit)};
    shape::StandIn com{0x1ae18d, &GZCOM, &StandCOM};
    shape::StandIn loadScript{0xb41b50, &LoadUIScript, &StandLoadPanelScript};
    shape::StandIn loadImage{0x743877, &ui_image::LoadUIImageResource, &StandLoadUIImage};
    shape::StandIn mask{0x741d03, &ui_image::ApplyAlphaMask, &StandMask};
    shape::StandIn formatInteger{0x743d7e, &FormatIntegerLocalized, &StandFormatInteger};
    svcfx::AllocatorScope allocator;
};

struct PopupStands {
    const void *const table = cTSWinProcPopup::OwnVTable(), *const face = cTSWinProcPopup::OwnFaceVTable();
    BaseStand<decltype(StandPopupMessage)> message{0x748f64, table, 3, StandPopupMessage};
    BaseStand<decltype(StandPopupAttach)> attach{0x7496dc, table, 6, StandPopupAttach};
    BaseStand<decltype(StandPopupDetach)> detach{0x749879, table, 7, StandPopupDetach};
    BaseStand<decltype(StandPopupLayout)> layout{0x74904d, table, 28, StandPopupLayout};
    BaseStand<decltype(StandPopupLoad)> load{0x748f02, face, 3, StandPopupLoad};
    BaseStand<decltype(StandPopupDestroy)> destroy{0x748f39, face, 4, StandPopupDestroy};
    BaseStand<decltype(StandPopupHide)> hide{0x748fa8, face, 5, StandPopupHide};
    BaseStand<decltype(StandPopupShow)> show{0x7495da, face, 6, StandPopupShow};
    BaseStand<decltype(StandPopupIsShown)> isShown{0x748ffe, face, 7, StandPopupIsShown};
    BaseStand<decltype(StandPopupAnchor)> anchor{0x74955a, face, 8, StandPopupAnchor};
    BaseStand<decltype(StandPopupAvoid)> avoid{0x7495a7, face, 10, StandPopupAvoid};
    BaseStand<decltype(StandPopupUnion)> unite{0x748ea8, face, 15, StandPopupUnion};
};

struct GridStands {
    const void *const table = cTSWinProcGrid::OwnVTable(), *const face = cTSWinProcGrid::OwnGridVTable();
    BaseStand<decltype(StandGridMessage)> message{0x746d79, table, 3, StandGridMessage};
    BaseStand<decltype(StandGridAttach)> attach{0x74892f, table, 6, StandGridAttach};
    BaseStand<decltype(StandGridDetach)> detach{0x748c31, table, 7, StandGridDetach};
    BaseStand<decltype(StandGridCommand)> command{0x748b8a, table, 13, StandGridCommand};
    BaseStand<decltype(StandGridSetPage)> setPage{0x7479f0, table, 26, StandGridSetPage};
    BaseStand<decltype(StandGridButton)> button{0x748af4, table, 39, StandGridButton};
    BaseStand<decltype(StandGridLayout)> layout{0x747151, face, 3, StandGridLayout};
};

// ---- scenarios -------------------------------------------------------------------------------------------------------

template <class T> struct Calls {
    difftest::Context &ctx;
    Subject<T> &subject;
    PanelWorld &world;
    T *operator->() { return subject.get(); }
    template <class R, class... A> R Rva(uint32_t rva, A... a) { return CallRva<R>(ctx, subject.route, rva, subject.get(), a...); }
    template <class R, class... A> R Slot(unsigned slot, A... a) { return subject.Call<R>(slot, a...); }
    template <class R, class... A> R Face(uint32_t offset, unsigned slot, A... a)
    {
        return subject.CallFace<R>(offset, slot, a...);
    }
    uint32_t Attach(Win *window) { return Slot<uint32_t>(6, static_cast<void *>(window), static_cast<void *>(nullptr)); }
    uint32_t Detach(Win *window) { return Slot<uint32_t>(7, static_cast<void *>(window), static_cast<void *>(nullptr)); }
    uint32_t Send(uint32_t slot, Win *window, WindowMessage message)
    {
        return Slot<uint32_t>(slot, static_cast<void *>(window), &message);
    }
};

using Tweak = std::function<void(PanelWorld &)>;
inline const Tweak kAsItIs = [](PanelWorld &) {};

template <class T, class Place = PanelWorld, class Scenario>
void Run(difftest::Context &ctx, const std::string &what, const std::string &expected,
         const std::function<void(Place &)> &tweak, Scenario scenario)
{
    Compare<T, Place>(ctx, what, expected, tweak, [&](Subject<T> &subject, Place &world) {
        gLogReleases = false; // a scenario that turns it on means the destructor's too
        Calls<T> call{ctx, subject, world};
        scenario(call, world);
    });
    gLogReleases = false;
}

// QueryInterface through every face: what it hands out, and the count that goes with it.
template <class T, class Place = PanelWorld>
void CheckInterfaces(difftest::Context &ctx, std::initializer_list<uint32_t> iids)
{
    Run<T, Place>(ctx, "interfaces", " true +", [](Place &) {}, [&](Calls<T> &call, Place &) {
        call.template Slot<uint32_t>(1); // never down to none: that deletes it
        for (const FaceTable &face : FactsOf<T>().faces) {
            for (const uint32_t iid : iids) {
                void *out = &call;
                const uint32_t found = call.template Face<uint32_t>(face.offset, 0, iid, &out);
                Log(X(face.offset) + ": " + X(iid) + " " + B(found) +
                    ((found & 0xff) ? " +" + X(U(out) - U(call.subject.get())) : "") + ", " +
                    N(static_cast<int32_t>(call.template Face<uint32_t>(face.offset, 1))));
                call.template Face<uint32_t>(face.offset, 2);
                if ((found & 0xff) != 0) call.template Face<uint32_t>(face.offset, 2);
            }
            for (const uint32_t iid : iids)
                Log("none " + B(call.template Face<uint32_t>(face.offset, 0, iid, static_cast<void **>(nullptr))));
        }
    });
}

// The factory at `rva` hands out the +`offset` face `iid` of a new object that the last Release deletes.
template <class T> void CheckCreate(difftest::Context &ctx, uint32_t rva, uint32_t offset, uint32_t iid)
{
    for (const Route route : {Route::kOriginal, Route::kHooked}) {
        difftest::AllocationCounter counter;
        void *const face = CallFree<void *>(ctx, route, rva);
        void *out = nullptr;
        ++ctx.cases;
        if (!CallSlot<bool>(face, 0, iid, &out) || out != face)
            ctx.Fail("0x%x (%s): not the face it hands out", rva, RouteName(route));
        const uint32_t original = vtpair::WordAt(static_cast<uint8_t *>(face) - offset, 0);
        ++ctx.cases;
        if (!vtpair::IsTableOf(original, route == Route::kOriginal ? vtpair::Side::Original : vtpair::Side::Ours,
                               FactsOf<T>().faces[0].rva))
            ctx.Fail("0x%x (%s): no object of the class at -0x%x", rva, RouteName(route), offset);
        const uint32_t left = CallSlot<uint32_t>(face, 2);
        const int64_t blocks = counter.Blocks();
        ++ctx.cases;
        if (left != 0 || blocks != 0)
            ctx.Fail("0x%x (%s): %u references, %d blocks left", rva, RouteName(route), left, static_cast<int>(blocks));
    }
}

} // namespace panelfx
