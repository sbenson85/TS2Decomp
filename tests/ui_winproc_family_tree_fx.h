#pragma once
// The world of the family tree window and its relationship dialog (tests/ui_winproc_family_tree*.cpp), on the fakes of
// the vacation dialogs' tests: windows that keep their place, children and properties; the connectors' bitmaps; the
// neighbours with their ties, which are real cTSFamilyRelationship objects.
//
// The windows' areas, order, flags and texts are compared as they are when a step is done, so a move that another one
// overrides is compared as well: each call with an effect is in the log.
#include "ui_vacation_dialogs_fx.h"

#include "gz/GraphicsClassIds.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZWin.h"
#include "gz/cRZCursor.h"
#include "misc/ClassesRound4.h"
#include "rz/cIGZVariant.h"
#include "ts/cTSFamilyRelationship.h"
#include "ts/cTSNeighbor.h"
#include "ui/FamilyTreeParts.h"
#include "ui/cGZWinDragAndDropManager.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinDragAndDropManager.h"
#include "ui/cTSWinProcFamilyTree.h"
#include "ui/cTSWinProcFamilyTreeRelDialog.h"

#include <algorithm>
#include <list>
#include <random>
#include <set>

namespace famtree {

using namespace vacdlg;
using Tree = cTSWinProcFamilyTree;
using Dialog = cTSWinProcFamilyTreeRelDialog;

struct FamilyWorld;
inline FamilyWorld *gFamily = nullptr;
inline Win *gMainPane = nullptr; // the main window

inline std::string RectText(const cGZRect &r)
{
    return "(" + N(r.left) + "," + N(r.top) + "," + N(r.right) + "," + N(r.bottom) + ")";
}

// A window that keeps what it is told.
struct Pane : Win {
    int32_t area[4] = {};
    cRZString caption;
    std::map<uint32_t, cRZAutoRefCount<cIGZVariant>> properties;
    std::vector<cRZAutoRefCount<ifaces::cIGZWinMessageFilter>> hooks;
    bool handles = true; // what DoMessage answers

    Pane(const std::string &label, uint32_t windowId) : Win(label, windowId)
    {
        On<3, 1>([this](const uint32_t *a) {
            const auto &m = *reinterpret_cast<const WindowMessage *>(a[0]);
            const bool isFace = static_cast<uint32_t>(m.param1) == Tree::kTiesAccepted;
            Log(name + ".DoMessage(" + X(m.id) + "," + X(static_cast<uint32_t>(m.param1)) + "," +
                (isFace ? (m.param2 ? "face" : "null") : X(static_cast<uint32_t>(m.param2))) + "," + X(m.param3) + ")");
            return 0xabcdef00u | (handles ? 1u : 0u);
        });
        On<10, 0>([](const uint32_t *) { return U(gMainPane); });
        On<19, 1>([this](const uint32_t *a) {
            Obj *const child = reinterpret_cast<Obj *>(a[0]);
            Log(name + ".InsertChild(" + child->name + ")");
            difftest::NotCounted quiet;
            ++child->refs;
            child->win->parent = this;
            children.push_back(child);
            return 1u;
        });
        On<23, 0>([this](const uint32_t *) { return Log(name + ".DestroyChildren"), Clear(), 1u; });
        On<29, 0>([this](const uint32_t *) {
            Log(name + ".MoveToEnd");
            auto &siblings = parent->win->children;
            const auto self = std::find(siblings.begin(), siblings.end(), this);
            std::rotate(self, self + 1, siblings.end());
            return 1u;
        });
        // cGZWin::VisitChildren (0x9315ca's class) walks the children with their list locked.
        On<37, 3>([this](const uint32_t *a) {
            if (a[0] != kIidWin) std::abort();
            std::vector<Obj *> now;
            {
                difftest::NotCounted quiet;
                now = children;
            }
            uint32_t failures = 0;
            for (Obj *child : now) {
                const auto visit = reinterpret_cast<bool(__cdecl *)(void *, uint32_t, void *, void *)>(a[1]);
                if (!visit(this, child->win->id, child, reinterpret_cast<void *>(a[2]))) ++failures;
            }
            difftest::NotCounted quiet;
            std::vector<Obj *>().swap(now);
            return failures == 0 ? 1u : 0u;
        });
        On<56, 0>([this](const uint32_t *) {
            const int32_t now[] = {left, top, left + width, top + height};
            std::memcpy(area, now, sizeof area);
            return U(area);
        });
        On<60, 1>([this](const uint32_t *a) { return Resize("SetWidth", static_cast<int32_t>(a[0]), height); });
        On<61, 1>([this](const uint32_t *a) { return Resize("SetHeight", width, static_cast<int32_t>(a[0])); });
        On<62, 2>([this](const uint32_t *a) {
            return Resize("SetSize", static_cast<int32_t>(a[0]), static_cast<int32_t>(a[1]));
        });
        On<63, 1>([this](const uint32_t *a) { return Place("SetAreaRect", reinterpret_cast<const int32_t *>(a[0])); });
        On<64, 4>([this](const uint32_t *a) { return Place("SetArea", reinterpret_cast<const int32_t *>(a)); });
        On<89, 0>([this](const uint32_t *) { return U(static_cast<cIGZString *>(&caption)); });
        On<90, 1>([this](const uint32_t *a) {
            Log(name + ".SetCaption(" + Text(a[0]) + ")");
            difftest::NotCounted quiet;
            caption.mString = Text(a[0]);
            return 1u;
        });
        On<98, 2>([this](const uint32_t *a) {
            return Log(name + ".SetCursor(" + NameOf(a[0]) + "," + N(a[1] & 0xff) + ")"), 0u;
        });
        On<113, 1>([this](const uint32_t *a) { return Log(name + ".SetActiveChain(" + N(a[0] & 0xff) + ")"), 1u; });
        On<126, 2>([this](const uint32_t *a) {
            const auto found = properties.find(a[0]);
            if (found == properties.end()) return Put(a[1], nullptr), 0u;
            found->second->AddRef();
            Put(a[1], found->second.Get());
            return 1u;
        });
        On<127, 2>([this](const uint32_t *a) {
            auto *const value = reinterpret_cast<cIGZVariant *>(a[1]);
            uint32_t number = 0;
            value->GetValUint32(&number);
            Log(name + ".SetProperty(" + X(a[0]) + ",type " + N(value->GetType()) + "," + X(number) + ")");
            difftest::NotCounted quiet;
            properties[a[0]] = value;
            return 1u;
        });
        On<129, 1>([this](const uint32_t *a) {
            Log(name + ".AddMessageHook(" + (a[0] ? "hook" : "null") + ")");
            difftest::NotCounted quiet;
            hooks.emplace_back(reinterpret_cast<ifaces::cIGZWinMessageFilter *>(a[0]));
            return 1u;
        });
    }
    // Lets the children go, and what they hold of the code under test.
    void Clear()
    {
        for (Obj *child : children) {
            --child->refs;
            Forget(child->win);
        }
        difftest::NotCounted quiet;
        children.clear();
    }
    static void Forget(Win *window)
    {
        auto *const pane = static_cast<Pane *>(window);
        for (auto &hook : pane->hooks) hook = nullptr;
        for (auto &property : pane->properties) property.second = nullptr;
        for (Obj *child : pane->children) Forget(child->win);
        difftest::NotCounted quiet;
        pane->hooks.clear();
        pane->properties.clear();
    }
    uint32_t Resize(const char *what, int32_t w, int32_t h)
    {
        width = w, height = h;
        return Log(name + "." + what + "(" + N(w) + "," + N(h) + ")"), 0;
    }
    uint32_t Place(const char *what, const int32_t *r)
    {
        left = r[0], top = r[1], width = r[2] - r[0], height = r[3] - r[1];
        return Log(name + "." + what + "(" + N(r[0]) + "," + N(r[1]) + "," + N(r[2]) + "," + N(r[3]) + ")"), 0;
    }
    std::string State() const
    {
        std::string text = name + " " + X(id) + " " + N(left) + "," + N(top) + " " + N(width) + "x" + N(height) + " flags " +
                           X(flags) + " '" + caption.mString + "'";
        for (const Obj *child : children) text += "\n    " + static_cast<const Pane *>(child->win)->State();
        return text;
    }
};

// A control on a window of its own, reached as `iid`.
struct PaneControl : Obj {
    Pane window;
    PaneControl(const std::string &label, uint32_t id, uint32_t iid) : Obj(label), window(label + ".win", id)
    {
        win = &window;
        faces[iid] = this;
        faces[kIidWin] = &window;
        window.faces[iid] = this;
        On<3, 0>([this](const uint32_t *) { return U(&window); });
    }
};

struct PaneButton : PaneControl {
    bool isOn = false;
    PaneButton(const std::string &label, uint32_t id) : PaneControl(label, id, kIidButton)
    {
        On<48, 0>([this](const uint32_t *) { return window.id; });
        On<5, 2>([this](const uint32_t *a) {
            return Log(name + ".SetStyle(" + X(a[0]) + "," + N(a[1] & 0xff) + ")"), 1u;
        });
        On<6, 0>([this](const uint32_t *) { return Set(true); });
        On<7, 0>([this](const uint32_t *) { return Set(false); });
        Get<8>(isOn);
        On<35, 1>([this](const uint32_t *a) { return Log(name + ".SetTooltip(" + Text(a[0]) + ")"), 1u; });
        // cITSUIHandledWindow::SetHandler, of the tab group's buttons.
        window.On<99, 1>([this](const uint32_t *a) { return Log(name + ".SetHandler(" + NameOf(a[0]) + ")"), 0u; });
    }
    uint32_t Set(bool value)
    {
        isOn = value;
        return Log(name + (value ? ".SetOn" : ".SetOff")), 1;
    }
};

struct Picture : Buffer {
    cGZRect bounds;
    Picture(const std::string &label, uint32_t w, uint32_t h, int32_t x = 0, int32_t y = 0)
        : Buffer(label, w, h), bounds{x, y, x + static_cast<int32_t>(w), y + static_cast<int32_t>(h)}
    {
        On<12, 0>([this](const uint32_t *) { return U(&bounds); });
    }
};

struct PaneBitmap : PaneControl {
    Obj *image = nullptr;
    PaneBitmap(const std::string &label, uint32_t id) : PaneControl(label, id, kIidBitmap)
    {
        On<4, 1>([this](const uint32_t *a) {
            image = reinterpret_cast<Obj *>(a[0]); // counted by the real one; the pictures here outlive it
            return Log(name + ".SetImage(" + NameOf(a[0]) + ")"), 0u;
        });
        On<5, 2>([this](const uint32_t *a) { return image ? image->Query(a[0], a[1]) : (Put(a[1], nullptr), false); });
        On<11, 2>([this](const uint32_t *a) {
            return Log(name + ".SetFlag(" + X(a[0]) + "," + N(a[1] & 0xff) + ")"), 0u;
        });
    }
};

struct Sim : Neighbor {
    int16_t age, gender;
    uint32_t species = 1;
    cTSFamilyRelationship *ties = nullptr; // the neighbourhood's own

    Sim(uint16_t simId, int16_t itsAge, int16_t itsGender)
        : Neighbor(static_cast<int16_t>(simId), 0x700u + simId, "Sim" + N(simId), "Last"), age(itsAge), gender(itsGender)
    {
        // Only ax is the answer.
        On<16, 1>([this](const uint32_t *a) {
            const int16_t value = a[0] == cTSNeighbor::kAgeAttribute      ? age
                                  : a[0] == cTSNeighbor::kGenderAttribute ? gender
                                                                          : int16_t{0x55};
            return 0x5a5a0000u | static_cast<uint16_t>(value);
        });
        Get<19>(species);
    }
};

inline std::string TiesText(cITSFamilyRelationship *ties)
{
    if (!ties) return "no ties";
    std::string text = "ties";
    for (int32_t type : {kFamilyTieMother, kFamilyTieFather, kFamilyTieSpouse}) {
        uint16_t sim = 0;
        text += ties->GetTie(type, &sim) ? " " + N(sim) : " -";
    }
    SimIdVector siblings, children;
    ties->GetSiblings(&siblings);
    ties->GetChildren(&children);
    text += " s";
    for (uint16_t sim : siblings) text += " " + N(sim);
    text += " c";
    for (uint16_t sim : children) text += " " + N(sim);
    return text;
}

struct FamilyWorld : World {
    Pane dialog{"dialog", 1}, treeWindow{"treeWindow", 2}, owner{"owner", 3}, background{"background", Tree::kBackground};
    Pane mainPane{"mainPane", 0};
    PaneButton accept{"accept", Tree::kAcceptButton}, cancel{"cancel", Tree::kCancelButton};
    Obj dragManager{"dragManager"}, cursorManager{"cursorManager"}, allTies{"allTies"}, com{"com"}, thumbnailService{"ts"};
    Obj *mainPaneObj = &mainPane, *cursorManagerObj = &cursorManager;
    std::map<uint32_t, std::unique_ptr<Obj>> cursors;
    std::map<uint32_t, Sim *> sims; // by id
    std::vector<cRZAutoRefCount<cITSFamilyRelationship>> tiesMade;
    int32_t personWidth = 60, personHeight = 80;
    int32_t cornerWidth = 12, cornerHeight = 14, lineThickness = 6;
    bool haveDragManager = true, fits = true, copies = true, havePersonPortrait = true, havePersonMask = true;
    bool haveTiesClass = true, haveBitmapClass = true, haveDrawContext = true;
    int linesUntilNone = INT32_MAX; // pictures of lines still to be had
    int madePersons = 0, madeBitmaps = 0;
    // The relationship dialog's window; `pick` is what the player does in it.
    Pane *relation = nullptr;
    std::function<void(FamilyWorld &, void *proc)> pick = [](FamilyWorld &, void *) {};
    uint32_t modalResult = 0;
    bool relationIsGen = true; // its window takes a window procedure

    explicit FamilyWorld(difftest::Context &ctx) : World(ctx)
    {
        gFamily = this;
        gMainPane = &mainPane;
        const auto base = framework.on[5];
        framework.On<5, 3>([this, base](const uint32_t *a) {
            if (a[0] != cGZWinDragAndDropManager::kServiceId) return base(a);
            if (a[1] != cIGZWinDragAndDropManager::kIid) std::abort();
            if (haveDragManager) ++dragManager.refs;
            Put(a[2], haveDragManager ? &dragManager : nullptr);
            return haveDragManager ? 1u : 0u;
        });
        dragManager.On<13, 2>([](const uint32_t *a) {
            return Log("dragManager.SetWindowDraggable(" + NameOf(a[0]) + "," + N(a[1] & 0xff) + ")"), 1u;
        });
        mainPane.width = 1024;
        mainPane.height = 767;
        winMgr.GetObj<3>(mainPaneObj);
        winMgr.On<7, 3>([this](const uint32_t *a) {
            modalResult = a[2];
            return Log("winMgr.SendInputEvent(" + X(a[0]) + "," + NameOf(a[1]) + "," + N(static_cast<int32_t>(a[2])) + ")"), 1u;
        });
        winMgr.On<12, 5>([](const uint32_t *a) {
            return Log("winMgr.PostWinMessage(" + NameOf(a[0]) + "," + X(a[1]) + "," + X(a[2]) + "," + X(a[3]) + "," + X(a[4]) +
                       ")"),
                   0u;
        });
        winMgr.GetObj<33>(cursorManagerObj);
        winMgr.On<38, 1>([](const uint32_t *a) { return Log("winMgr.SetFocus(" + NameOf(a[0]) + ")"), 0u; });
        winMgr.On<42, 1>([this](const uint32_t *a) {
            Log("winMgr.DoModal(" + NameOf(a[0]) + ")");
            modalResult = 0;
            auto *const window = static_cast<Pane *>(reinterpret_cast<Obj *>(a[0]));
            Log(window->State());
            pick(*this, window->proc);
            return modalResult;
        });
        cursorManager.On<9, 1>([this](const uint32_t *a) {
            difftest::NotCounted quiet;
            std::unique_ptr<Obj> &cursor = cursors[a[0]];
            if (!cursor) {
                cursor = std::make_unique<Obj>("cursor" + X(a[0]));
                Obj *const it = cursor.get();
                it->On<5, 1>([it](const uint32_t *b) { return Log(it->name + ".SetCursor(" + N(b[0] & 0xff) + ")"), 0u; });
            }
            return U(cursor.get());
        });
        globals.On<29, 0>([this](const uint32_t *) { return U(&allTies); });
        allTies.On<3, 2>([](const uint32_t *a) {
            return Log("SetRelationship(" + N(a[0] & 0xffff) + "," + TiesText(reinterpret_cast<cITSFamilyRelationship *>(a[1])) +
                       ")"),
                   1u;
        });
        allTies.On<7, 1>([this](const uint32_t *a) {
            Sim *const sim = Find(sims, a[0] & 0xffff);
            return sim ? U(static_cast<cITSFamilyRelationship *>(sim->ties)) : 0u;
        });
        thumbnails.On<15, 3>([this](const uint32_t *a) {
            Log("thumbnail(" + X(a[0]) + ")");
            if (!portraitWidth) return Put(a[2], nullptr), false;
            return Make<Picture>("portrait" + X(a[0]), portraitWidth, portraitWidth).Query(a[1], a[2]);
        });
        portraitWidth = 64;

        dialog.children = {&treeWindow, &accept, &cancel, &background};
        dialog.left = 30, dialog.top = 40, dialog.width = 420, dialog.height = 380;
        treeWindow.left = 10, treeWindow.top = 12, treeWindow.width = 400, treeWindow.height = 320;
        accept.window.left = 100, accept.window.top = 340;
        cancel.window.left = 200, cancel.window.top = 344;
        for (Obj *child : dialog.children) child->win->parent = &dialog;
        for (const Obj *object : std::initializer_list<const Obj *>{
                 &dialog, &dialog.gen, &treeWindow, &owner, &background, &mainPane, &accept, &accept.window, &cancel,
                 &cancel.window, &dragManager, &cursorManager, &allTies}) {
            watched.push_back(object);
        }
        gLog.clear();
    }
    ~FamilyWorld()
    {
        difftest::NotCounted quiet;
        for (const auto &object : made)
            if (object->win) Pane::Forget(object->win);
        tiesMade.clear();
        gFamily = nullptr;
    }

    // A script's portrait of a Sim: a frame, the portrait and the button.
    Pane &MakePerson()
    {
        difftest::NotCounted quiet;
        const std::string label = "person#" + N(++madePersons);
        Pane &window = Make<Pane>(label, 0x900u);
        window.left = 3, window.top = 5;
        window.width = personWidth, window.height = personHeight;
        PaneBitmap &frame = Make<PaneBitmap>(label + ".frame", Tree::kPersonFrame);
        frame.image = &Make<Picture>(label + ".frameImage", 50, 70);
        window.children.push_back(&frame);
        if (havePersonPortrait) {
            PaneBitmap &portrait = Make<PaneBitmap>(label + ".portrait", Tree::kPersonPortrait);
            portrait.window.width = 41, portrait.window.height = 43;
            if (havePersonMask) portrait.image = &Make<Picture>(label + ".mask", 41, 43);
            window.children.push_back(&portrait);
        }
        PaneButton &button = Make<PaneButton>(label + ".button", Tree::kPersonButton);
        window.children.push_back(&button);
        for (Obj *child : window.children) child->win->parent = &window;
        return window;
    }
    Pane &MakeRelationWindow()
    {
        difftest::NotCounted quiet;
        Pane &window = Make<Pane>("relation", 0x901u);
        window.width = 300, window.height = 200;
        window.left = 1, window.top = 2;
        if (!relationIsGen) window.faces.erase(kIidWinGen);
        const auto add = [&](const char *label, uint32_t id, int32_t top, const char *caption) {
            PaneButton &button = Make<PaneButton>(label, id);
            button.window.left = 7, button.window.top = top, button.window.height = 21 + static_cast<int32_t>(id & 7);
            button.window.caption.mString = caption;
            button.window.parent = &window;
            window.children.push_back(&button);
        };
        add("unrelated", family_tree::kUnrelated, 33, "unrelated to %s");
        add("sibling", family_tree::kSiblingOf, 34, "sibling of %s");
        add("spouse", family_tree::kSpouseOf, 35, "spouse of %s");
        add("child", family_tree::kChildOf, 36, "child of %s");
        add("parent", family_tree::kParentOf, 37, "parent of %s");
        add("ok", Dialog::kAcceptButton, 150, "ok");
        add("no", Dialog::kCancelButton, 151, "no");
        add("question", Dialog::kQuestionText, 10, "what is %s?");
        return window;
    }
    Sim &AddSim(uint16_t id, int16_t age, int16_t gender = 0)
    {
        difftest::NotCounted quiet;
        Sim &sim = Make<Sim>(id, age, gender);
        sim.ties = new cTSFamilyRelationship;
        tiesMade.emplace_back(sim.ties);
        sims[id] = &sim;
        neighborById[id] = &sim;
        return sim;
    }
    void Relate(uint16_t a, FamilyTieType aHasB, uint16_t b, FamilyTieType bHasA)
    {
        difftest::NotCounted quiet;
        sims.at(a)->ties->SetTie(aHasB, b);
        sims.at(b)->ties->SetTie(bHasA, a);
    }
    void Marry(uint16_t a, uint16_t b) { Relate(a, kFamilyTieSpouse, b, kFamilyTieSpouse); }
    void Siblings(uint16_t a, uint16_t b) { Relate(a, kFamilyTieSibling, b, kFamilyTieSibling); }
    void Child(uint16_t child, uint16_t parent, FamilyTieType role) { Relate(child, role, parent, kFamilyTieChild); }
};

// ---- stand-ins ------------------------------------------------------------------------------------------------------

inline bool __cdecl StandFamilyScript(uint32_t instance, cIGZUnknown *arg, cIGZWinProc *proc, cIGZScriptableControlSet **out,
                                      bool screenSized)
{
    Log("LoadUIScript(" + X(instance) + "," + (arg ? "arg" : "null") + "," + (proc ? "proc" : "null") + "," +
        N(screenSized) + ")");
    *out = nullptr;
    if (!gWorld->scriptsLoad) return false;
    if (instance != Tree::kPersonScript && instance != Tree::kRelationScript) std::abort();
    Pane *window;
    if (instance == Tree::kPersonScript) {
        window = &gFamily->MakePerson();
    } else {
        window = &gFamily->MakeRelationWindow();
        gFamily->relation = window;
    }
    difftest::NotCounted quiet;
    Obj &set = gWorld->Make<Obj>("scriptSet");
    set.On<7, 1>([window](const uint32_t *a) { return U(Win::WindowOf(window->Find(a[0], true))); });
    set.On<8, 1>([window](const uint32_t *a) { return a[0] == 0 ? U(window) : 0u; });
    set.On<9, 1>([](const uint32_t *a) { return Log("scriptSet.SetOwnsWindows(" + N(a[0] & 0xff) + ")"), 0u; });
    ++set.refs;
    *out = set.As<cIGZScriptableControlSet>();
    return true;
}
inline bool __cdecl StandFamilyImage(uint32_t instance, uint32_t iid, void **out, uint32_t group)
{
    if (gWorld->missingImages.count(instance)) return Log("no image " + X(instance)), *out = nullptr, false;
    const bool isVertical = instance == family_tree::kVerticalLine;
    const bool isLine = isVertical || instance == family_tree::kLineAbove || instance == family_tree::kLineBelow;
    FamilyWorld &w = *gFamily;
    if (isLine && --w.linesUntilNone <= 0) return *out = nullptr, false;
    return gWorld
               ->Make<Picture>("image" + X(instance) + "/" + X(group), isLine ? w.lineThickness : w.cornerWidth,
                               isLine ? w.lineThickness + 1 : w.cornerHeight)
               .Query(iid, U(out)) != 0;
}
inline bool __cdecl StandFamilyFit(cIGZBuffer *source, uint32_t width, uint32_t height, uint32_t iid, void **out)
{
    if (!gFamily->fits) return *out = nullptr, false;
    const std::string name = "fitted(" + NameOf(U(source)) + "," + N(width) + "," + N(height) + ")";
    return gWorld->Make<Picture>(name, width, height, 2, 3).Query(iid, U(out)) != 0;
}
inline bool __cdecl StandFamilyCopy(cIGZBuffer *source, uint32_t iid, void **out)
{
    if (!gFamily->copies) return *out = nullptr, false;
    auto *const from = reinterpret_cast<Buffer *>(source);
    return gWorld->Make<Picture>("copy(" + from->name + ")", from->width, from->height).Query(iid, U(out)) != 0;
}

inline bool MakeDrawContext(uint32_t iid, uint32_t out)
{
    Obj &drawing = gWorld->Make<Obj>("drawing");
    drawing.faces[iid] = &drawing;
    drawing.On<17, 1>([](const uint32_t *a) { return Log("SetTarget(" + NameOf(a[0]) + ")"), 0u; });
    drawing.On<21, 1>([](const uint32_t *a) { return Log("SetColor(" + X(a[0]) + ")"), 0u; });
    drawing.On<22, 1>([](const uint32_t *a) { return Log("SetBlendMode(" + N(a[0]) + ")"), 0u; });
    drawing.On<23, 1>([](const uint32_t *a) { return Log("SetPremultipliedAlpha(" + N(a[0] & 0xff) + ")"), 0u; });
    drawing.On<24, 1>([](const uint32_t *a) { return Log("SetTextureModulate(" + N(a[0] & 0xff) + ")"), 0u; });
    drawing.On<39, 3>([](const uint32_t *a) {
        return Log("Draw(" + NameOf(a[0]) + "," + RectText(*reinterpret_cast<const cGZRect *>(a[1])) + "," +
                   RectText(*reinterpret_cast<const cGZRect *>(a[2])) + ")"),
               0u;
    });
    return drawing.Query(iid, out);
}

// The COM: bitmap windows, draw contexts and real ties.
inline cIGZCOM *__cdecl StandFamilyCOM()
{
    static Obj com("com");
    com.On<3, 3>([](const uint32_t *a) {
        FamilyWorld &w = *gFamily;
        if (a[0] == cIGZWinBitmap::kClassID) {
            if (!w.haveBitmapClass) return Put(a[2], nullptr), false;
            difftest::NotCounted quiet;
            return w.Make<PaneBitmap>("bitmap#" + N(++w.madeBitmaps), 0u).Query(a[1], a[2]);
        }
        if (a[0] == cTSFamilyRelationship::kClassId) {
            if (a[1] != cTSFamilyRelationship::kInterfaceId) std::abort();
            auto *const ties = static_cast<cITSFamilyRelationship *>(new cTSFamilyRelationship);
            ties->AddRef();
            Put(a[2], ties);
            return true;
        }
        if (a[0] != gfxclassid::cGZDrawContextId()) std::abort();
        if (!w.haveDrawContext) return Put(a[2], nullptr), false;
        difftest::NotCounted quiet;
        return MakeDrawContext(a[1], a[2]);
    });
    return com.As<cIGZCOM>();
}

struct FamilyStands {
    shape::CodePatch gameNew{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624, shape::CodeOf(&GameDelete)};
    shape::CodePatch gameAtexit{0x824cbe, shape::CodeOf(&NoAtexit)};
    shape::StandIn com{0x1ae18d, &GZCOM, &StandFamilyCOM};
    shape::StandIn loadScript{0xb41b50, &LoadUIScript, &StandFamilyScript};
    shape::StandIn loadImage{0x743877, &ui_image::LoadUIImageResource, &StandFamilyImage};
    shape::StandIn fit{0x74206a, &ui_image::FitBuffer, &StandFamilyFit};
    shape::StandIn copy{0x7422fc, &ui_image::CopyBuffer, &StandFamilyCopy};
    shape::StandIn mask{0x741d03, &ui_image::ApplyAlphaMask, &StandMask};
    svcfx::AllocatorScope allocator;
};

// ---- the routes -----------------------------------------------------------------------------------------------------

// The function of ours that the hook at `rva` installs, or on the original's route the image's own code.
template <class Fn> Fn Body(difftest::Context &ctx, Route route, uint32_t rva)
{
    if (route == Route::kOriginal) return ctx.Original<Fn>(rva);
    const HookSpec *const hook = hookedtable::HookAt(rva);
    if (!hook) {
        std::fprintf(stderr, "famtree: no hook at 0x%x\n", rva);
        std::abort();
    }
    return reinterpret_cast<Fn>(hook->replacement);
}
template <class R, class... A> R Member(difftest::Context &ctx, Route route, uint32_t rva, void *self, A... a)
{
    return Body<R(__thiscall *)(void *, A...)>(ctx, route, rva)(self, a...);
}
// A member that answers an area through a hidden pointer.
template <class... A> cGZRect Area(difftest::Context &ctx, Route route, uint32_t rva, void *self, A... a)
{
    cGZRect out{0x5a5a, 0x5a5a, 0x5a5a, 0x5a5a};
    ++ctx.cases;
    if (Member<cGZRect *>(ctx, route, rva, self, &out, a...) != &out) ctx.Fail("%x answers another address", rva);
    return out;
}

} // namespace famtree

namespace vacdlg {
inline const ClassFacts kFamilyTree{0xa4, 0x5cdba9, 0x5cdd7e, {{0, 0xddaad8, 27}, {8, 0xddab48, 11}}};
inline const ClassFacts kFamilyDialog{0xd8, 0x5cdc50, 0x5cde0c, {{0, 0xddab78, 27}}};
template <> inline const ClassFacts &FactsOf<cTSWinProcFamilyTree>() { return kFamilyTree; }
template <> inline const ClassFacts &FactsOf<cTSWinProcFamilyTreeRelDialog>() { return kFamilyDialog; }
} // namespace vacdlg

namespace famtree {

inline WindowMessage Command(uint32_t command, uint32_t param2 = 0, uint32_t param3 = 0)
{
    WindowMessage message{};
    message.id = WindowMessage::kCommand;
    message.param1 = static_cast<int32_t>(command);
    message.param2 = static_cast<int32_t>(param2);
    message.param3 = param3;
    return message;
}
inline uint32_t Junk(bool value) { return 0xabcdef00u | (value ? 1u : 0u); }

constexpr uint32_t kFace = 8; // the offset of the tree's own face

inline void InitTree(Subject<Tree> &tree, FamilyWorld &world, const std::vector<uint32_t> &ids, bool center, bool draggable,
                     bool ownTreeWindow = true)
{
    const std::list<uint32_t> list(ids.begin(), ids.end());
    tree.CallFace<void>(kFace, 5, &world.owner, ownTreeWindow ? static_cast<void *>(&world.treeWindow) : nullptr, &list,
                        Junk(center), Junk(draggable));
}
inline bool AttachTree(Subject<Tree> &tree, FamilyWorld &world)
{
    WindowMessage message{};
    return tree.Call<bool>(6, &world.dialog, &message);
}
inline bool DetachTree(Subject<Tree> &tree, FamilyWorld &world)
{
    WindowMessage message{};
    return tree.Call<bool>(7, &world.dialog, &message);
}

// The people in the map's order, which the layout goes by, and the lines.
inline void LogPeople(Tree *tree)
{
    for (const auto &[id, person] : tree->mPeople) {
        Log(N(static_cast<int32_t>(id)) + "=" + N(static_cast<int32_t>(person.mId)) + " age " + N(person.mAge) + " gender " +
            N(person.mGender) + " species " + N(static_cast<int32_t>(person.mSpecies)) + " '" + person.mName.mString + "' " +
            NameOf(U(person.mPortrait.Get())) + " " + TiesText(person.mTies.Get()) + " in " + NameOf(U(person.mWindow.Get())) +
            " " + RectText(person.mSiblingsArea) + RectText(person.mCoupleArea));
    }
    for (const cGZRect &band : tree->mBands) Log("band " + RectText(band));
    Log("portraits " + N(tree->mPersonWidth) + "x" + N(tree->mPersonHeight) + ", selected " + X(tree->mSelected) +
        ", editing " + N(tree->mEditing));
}

inline void LogTree(Tree *tree, FamilyWorld &world)
{
    LogPeople(tree);
    if (tree->mDragFilter) {
        std::set<uint32_t> ids;
        for (const auto &[id, handler] : tree->mDragFilter->mHandlers) {
            if (handler.mFn && handler.mContext == tree) ids.insert(id);
        }
        std::string text = "drag handlers";
        for (uint32_t id : ids) text += " " + X(id);
        Log(text);
    }
    Log("windows " + NameOf(U(tree->mWindow)) + " " + NameOf(U(tree->mTreeWindow)) + " " + NameOf(U(tree->mOwner)) +
        " area " + RectText(tree->mTreeArea) + " " + N(tree->mCenter) + N(tree->mDraggable) + N(tree->mFitWindow) +
        " handlers " + N(static_cast<int32_t>(tree->mButtonHandlers.size())) + " filter " +
        N(static_cast<bool>(tree->mDragFilter)) + " text '" + tree->mUnidentifiedText.mString + "'");
    Log(world.dialog.State());
}

// Runs a scenario on a tree on every route; what it left in the tree window goes before the references are counted.
template <class Scenario>
void CompareTree(difftest::Context &ctx, const std::string &what, const std::string &expected,
                 const std::function<void(FamilyWorld &)> &tweak, Scenario scenario)
{
    Compare<Tree, FamilyWorld>(ctx, what, expected, tweak, [&](Subject<Tree> &tree, FamilyWorld &world) {
        scenario(tree, world);
        world.treeWindow.Clear();
    });
}

// Two parents, their two children, and a cat.
inline void SmallFamily(FamilyWorld &w)
{
    w.AddSim(11, 40, 1);
    w.AddSim(12, 45);
    w.AddSim(13, 10, 1);
    w.AddSim(14, 17);
    w.AddSim(15, 3).species = 8;
    w.Marry(11, 12);
    for (uint16_t child : {uint16_t{13}, uint16_t{14}}) {
        w.Child(child, 12, kFamilyTieMother);
        w.Child(child, 11, kFamilyTieFather);
    }
    w.Siblings(13, 14);
}
inline const std::vector<uint32_t> kSmallFamily = {11, 12, 13, 14, 15};

inline void OpenTree(Subject<Tree> &tree, FamilyWorld &world, bool center = false, bool draggable = true)
{
    InitTree(tree, world, kSmallFamily, center, draggable);
    Log("attached " + N(AttachTree(tree, world)));
}

// ---- lifetimes ------------------------------------------------------------------------------------------------------

// The deleting destructor (slot 5) on every route: what it returns, and that it frees the block for an odd flag only.
template <class T, class Fill> void CheckDeleting(difftest::Context &ctx, Fill fill)
{
    const ClassFacts &facts = FactsOf<T>();
    for (uint32_t flags : {0u, 1u, 2u, 3u}) {
        std::vector<std::string> original;
        for (Route route : kRoutes) {
            FamilyWorld world(ctx);
            gLog.clear();
            std::unique_ptr<hookedtable::HookedTable> table;
            {
                difftest::NotCounted quiet;
                table = std::make_unique<hookedtable::HookedTable>(facts.faces[0].rva, facts.faces[0].slots);
            }
            difftest::AllocationCounter counter;
            void *const memory = ::operator new(facts.size);
            Body<void *(__thiscall *)(void *)>(ctx, route, facts.constructor)(memory);
            fill(*static_cast<T *>(memory));
            if (route == Route::kHooked) {
                const uint32_t word = table->Word();
                std::memcpy(memory, &word, sizeof word);
            }
            bool freed;
            void *result;
            {
                difftest::FreeRecorder frees;
                result = CallSlot<void *>(memory, 5, flags);
                frees.Stop();
                freed = frees.Freed(memory);
            }
            Log(std::string(result == memory ? "itself" : "another") + (freed ? ", freed" : ", kept"));
            if (!freed) ::operator delete(memory);
            ++ctx.cases;
            if (counter.Blocks() != 0) ctx.Fail("blocks left (%s, flags %u)", RouteName(route), flags);
            if (route == Route::kOriginal) original = gLog;
            else SameLogs(ctx, std::string("deleting (") + RouteName(route) + ")", original, gLog);
        }
    }
}

// Either side's constructor with either side's destructor: the new object by `state`, then what is let go of what
// `fill` gave it, and in which order.
template <class T, class State, class Fill> void CheckLifetime(difftest::Context &ctx, State state, Fill fill)
{
    const ClassFacts &facts = FactsOf<T>();
    std::vector<std::string> expected;
    for (int way = 0; way < 4; ++way) {
        FamilyWorld world(ctx);
        gLog.clear();
        alignas(8) uint8_t memory[sizeof(T)];
        std::memset(memory, 0xcd, sizeof memory);
        difftest::AllocationCounter counter;
        const auto route = [way](int bit) { return (way & bit) ? Route::kOurs : Route::kOriginal; };
        void *const built = Body<void *(__thiscall *)(void *)>(ctx, route(1), facts.constructor)(memory);
        ++ctx.cases;
        if (built != memory) ctx.Fail("the constructor answers another address (way %d)", way);
        T &object = *reinterpret_cast<T *>(memory);
        state(object);
        fill(object, world);
        gLogReleases = true;
        Body<void(__thiscall *)(void *)>(ctx, route(2), facts.destructor)(memory);
        gLogReleases = false;
        world.LogReferences();
        ++ctx.cases;
        if (counter.Blocks() != 0) ctx.Fail("blocks left (way %d)", way);
        if (way == 0) expected = gLog;
        else SameLogs(ctx, "lifetime, way " + N(way), expected, gLog);
    }
}

} // namespace famtree
