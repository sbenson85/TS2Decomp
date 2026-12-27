#pragma once
// The world of the sim editors' panels (tests/ui_ts_uicas_component*.cpp): the editor, the collections catalog, thumbnails
// and services a cTSUICASComponent asks, and the subject that runs a scenario on the original's object, on ours through our
// tables, and on ours through the image's tables with the hook rows in them.
//
// The fakes, the log and the base world are the vacation dialogs' (tests/ui_vacation_dialogs_fx.h): only calls with an effect
// are logged, a getter's answer shows in what the code does with it. The windows below the panel are fakes; the panel's own
// cGZWin is the real one (the image's on the original side), except for the slots a scenario stands in (TestSubject::On).
#include "ui_vacation_dialogs_fx.h"

#include "cas/cTSMeshOverlayEntry.h" // ResourceKeyVector
#include "cas/cTSSkinCatalog.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinScrollbar2.h"
#include "gz/cRZKeyboard.h"
#include "ui/cIGZWinFlatRect.h"
#include "ui/cTSUICASComponent.h"

#include <initializer_list>
#include <type_traits>

namespace uipanelfx {

using namespace vacdlg;
using Key = cGZPersistResourceKey;
using Component = nTSUICAS::cTSUICASComponent;
using Pending = Component::PendingThumbnail;

inline std::string KeyText(const Key &key)
{
    return X(key.type) + "/" + X(key.group) + "/" + X(key.instance) + "/" + X(key.resource);
}
inline std::string KeyText(uint32_t key) { return KeyText(*reinterpret_cast<const Key *>(key)); }
inline Key MakeKey(uint32_t type, uint32_t group, uint32_t instance, uint32_t resource)
{
    Key key{};
    key.type = type;
    key.group = group;
    key.instance = instance;
    key.resource = resource;
    return key;
}
// An answer in al, with junk above it.
inline uint32_t Al(bool value) { return 0xabcdef00u | (value ? 1u : 0u); }
// A narrow argument as the game may push it: only the low byte counts.
inline uint32_t Junk(bool value) { return Al(value); }
inline std::string B(uint32_t word) { return (word & 0xff) ? "true" : "false"; }

// ---- windows ---------------------------------------------------------------------------------------------------------

constexpr uint32_t kIidFlatRect = cIGZWinFlatRect::kIID, kIidScrollbar = cIGZWinScrollbar2::kIID, kIidGrid = 0xdaa6b9be;

// The slots of a window the panels use and the dialogs do not.
inline void Extend(Win &w, Obj **handler = nullptr)
{
    w.On<56, 0>([&w](const uint32_t *) { return U(&w.left); }); // left, top, width, height: any four words
    w.On<63, 1>([&w](const uint32_t *a) {
        const auto *r = reinterpret_cast<const int32_t *>(a[0]);
        Log(w.name + ".SetAreaRect(" + N(r[0]) + "," + N(r[1]) + "," + N(r[2]) + "," + N(r[3]) + ")");
        return 0u;
    });
    w.On<86, 0>([&w](const uint32_t *) { return Al((w.flags & 1) != 0); });
    w.On<82, 1>([&w](const uint32_t *a) { return Al((w.flags & a[0]) != 0); });
    w.On<84, 1>([&w](const uint32_t *a) {
        w.flags = (a[0] & 0xff) ? w.flags | 1 : w.flags & ~1u;
        Log(w.name + ".SetVisible(" + B(a[0]) + ")");
        return 0u;
    });
    w.On<85, 0>([&w](const uint32_t *) {
        w.flags &= ~1u;
        Log(w.name + ".Hide");
        return 0u;
    });
    w.On<99, 1>([&w](const uint32_t *a) {
        Log(w.name + ".SetHandler(" + (a[0] ? "handler" : "null") + ")");
        return 0u;
    });
    if (handler) w.GetObj<100>(*handler);
}

struct TabButton : Button {
    std::string tooltip;
    uint32_t states = 0x5157a7e5; // its picture of four states, only passed on

    TabButton(const std::string &label, uint32_t id) : Button(label, id)
    {
        Extend(window);
        On<5, 2>([this](const uint32_t *a) {
            Log(name + ".SetStyle(" + X(a[0]) + "," + B(a[1]) + ")");
            return 1u;
        });
        On<8, 0>([this](const uint32_t *) { return Al(isOn); });
        On<12, 3>([this](const uint32_t *a) {
            Log(name + ".SetImage(" + N(a[0]) + "," + X(a[1]) + "," + (a[2] ? "rect" : "null") + ")");
            return 1u;
        });
        On<18, 1>([this](const uint32_t *a) {
            std::memcpy(reinterpret_cast<void *>(a[0]), &states, 4);
            return 1u;
        });
        On<35, 1>([this](const uint32_t *a) {
            Log(name + ".SetTooltip(" + (a[0] ? Text(a[0]) : "null") + ")");
            difftest::NotCounted quiet;
            tooltip = a[0] ? Text(a[0]) : "";
            return 1u;
        });
        On<36, 1>([this](const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->Copy(cRZString(tooltip));
            return 1u;
        });
        On<48, 0>([this](const uint32_t *) { return window.id; });
    }
};

struct Frame : Control { // a flat rectangle, the window of a thumbnail
    Frame(const std::string &label, uint32_t id) : Control(label, id, kIidFlatRect) { Extend(window); }
};

struct Scrollbar : Control {
    Scrollbar(const std::string &label, uint32_t id) : Control(label, id, kIidScrollbar)
    {
        Extend(window);
        On<6, 2>([this](const uint32_t *a) { return Note("SetValue", a); });
        On<9, 2>([this](const uint32_t *a) { return Note("SetMinValue", a); });
        On<11, 2>([this](const uint32_t *a) { return Note("SetMaxValue", a); });
        On<13, 2>([this](const uint32_t *a) { return Note("SetVisibleRange", a); });
    }
    uint32_t Note(const char *what, const uint32_t *a)
    {
        Log(name + "." + what + "(" + N(static_cast<int32_t>(a[0])) + "," + B(a[1]) + ")");
        return 1;
    }
};

struct Picture : Bitmap { // the bitmap of a thumbnail
    Picture(const std::string &label, uint32_t id) : Bitmap(label, id)
    {
        Extend(window);
        On<4, 1>([this](const uint32_t *a) {
            Log(name + ".SetImage(" + NameOf(a[0]) + ")");
            return 0u;
        });
    }
};

// ---- what a panel asks -----------------------------------------------------------------------------------------------

// The outfit of a Sim shown by a thumbnail.
struct Outfit : Obj {
    Key key = MakeKey(0xac598eac, 0x11, 0x22, 0x33);
    uint32_t category = 0x20;
    Key skinTone = MakeKey(0x51, 0x52, 0x53, 0x54), hairTone = MakeKey(0x61, 0x62, 0x63, 0x64),
        eyeColor = MakeKey(0x71, 0x72, 0x73, 0x74);
    uint32_t validParts = 0x21, ages = 0x10, genders = 2, species = 1, fitness = 1;
    // The keys of a part in a category, as (category << 16 | part).
    std::map<uint32_t, nTSCASCore::ResourceKeyVector *> partKeys;
    Outfit() : Obj("outfit")
    {
        On<3, 1>([this](const uint32_t *a) {
            std::memcpy(reinterpret_cast<void *>(a[0]), &key, sizeof key);
            return a[0];
        });
        Get<21>(validParts);
        Get<22>(ages);
        Get<23>(genders);
        Get<24>(species);
        On<28, 0>([this](const uint32_t *) { return U(&skinTone); });
        On<29, 0>([this](const uint32_t *) { return U(&hairTone); });
        On<30, 0>([this](const uint32_t *) { return U(&eyeColor); });
        Get<40>(fitness);
        Get<41>(category);
        On<42, 2>([this](const uint32_t *a) { return U(Find(partKeys, a[1] << 16 | a[0])); });
    }
};

struct ThumbnailContext : Obj {
    uint32_t kind = 1;
    Obj *outfit = nullptr;
    Key family = MakeKey(1, 2, 3, 4), entryKey = MakeKey(5, 6, 7, 8), cacheKey{};
    explicit ThumbnailContext(const std::string &label) : Obj(label)
    {
        Get<5>(kind);
        GetObj<17>(outfit);
        On<25, 0>([this](const uint32_t *) { return U(&family); });
        On<27, 0>([this](const uint32_t *) { return U(&entryKey); });
        On<35, 0>([this](const uint32_t *) { return U(&cacheKey); });
    }
    cITSUIThumbnailFactoryCASContext *get() { return As<cITSUIThumbnailFactoryCASContext>(); }
};

// A panel inside the panel (its +0x168 face).
struct InnerPanel : Obj {
    Win window;
    bool active = true;
    bool ok = true;
    explicit InnerPanel(const std::string &label) : Obj(label), window(label + ".window", 0x7001)
    {
        Extend(window);
        window.flags = 1;
        On<3, 1>([this](const uint32_t *a) { return Tell("Init(" + NameOf(a[0]) + ")"); });
        On<4, 0>([this](const uint32_t *) { return Tell("Shutdown"); });
        On<5, 1>([this](const uint32_t *a) { return Tell("Update(" + N(a[0]) + ")"); });
        On<6, 0>([this](const uint32_t *) { return Tell("Open"); });
        On<7, 0>([this](const uint32_t *) { return Tell("Close"); });
        On<8, 1>([this](const uint32_t *a) { return Tell("NotifyPanels(" + X(a[0]) + ")"); });
        On<9, 0>([this](const uint32_t *) { return Al(active); });
        On<10, 0>([this](const uint32_t *) { return U(&window); });
    }
    uint32_t Tell(const std::string &what)
    {
        Log(name + "." + what);
        return Al(ok);
    }
    nTSUICAS::cITSUICASComponent *get() { return As<nTSUICAS::cITSUICASComponent>(); }
};

// A skin or hair tone of the skin catalog, or an overlay (its cITSSkinEntryBase).
struct Tone : Obj {
    Obj base;
    std::string label;
    Key family;
    bool custom = false;
    Tone(const std::string &itsLabel, const Key &itsFamily)
        : Obj("tone " + itsLabel), base("tone base " + itsLabel), label(itsLabel), family(itsFamily)
    {
        On<3, 0>([this](const uint32_t *) { return U(&base); });
        On<4, 0>([this](const uint32_t *) { return U(&family); });
        for (Obj *face : {static_cast<Obj *>(this), &base}) {
            face->On<13, 0>([this](const uint32_t *) { return U(label.c_str()); });
            face->On<18, 0>([this](const uint32_t *) { return Al(custom); });
        }
    }
};

struct SkinEntry : Obj {
    Obj base{"entry base"};
    std::string label = "skin entry";
    Key skinTone{}, hairTone{};
    uint32_t category = 0, age = 0x10, gender = 2;
    SkinEntry() : Obj("entry")
    {
        faces[0xebcf3e20] = this;
        On<3, 0>([this](const uint32_t *) { return U(&base); });
        On<5, 0>([this](const uint32_t *) { return U(&skinTone); });
        On<6, 0>([this](const uint32_t *) { return U(&hairTone); });
        On<7, 0>([this](const uint32_t *) { return 0xabcd0000u | category; }); // only ax is the answer
        base.On<13, 0>([this](const uint32_t *) { return U(label.c_str()); });
        base.Get<19>(age);
        base.Get<20>(gender);
    }
};

struct PanelWorld;
inline PanelWorld *gPanelWorld = nullptr;

struct PanelWorld : World {
    // The panel's window tree and the window around it.
    Win root{"root", 0}, parent{"parent", 0x6000}, owner{"owner", 0x6001};
    Obj *parentHandler = &owner;

    Obj cursors{"cursors"}, editor{"editor"}, catalog{"catalog"}, casSystem{"casSystem"}, skins{"skins"},
        gameState{"gameState"}, notifications{"notifications"}, dialogs{"dialogs"}, selectDialog{"selectDialog"},
        collections{"collections"}, segment{"segment"}, segments{"segments"}, collection{"collection"};
    Obj *cursorManager = &cursors, *dialogsObj = &dialogs, *selectDialogObj = &selectDialog, *collectionsObj = &collections,
        *selectedCollection = &collection, *dialogCollection = &collection, *notificationsObj = &notifications;
    std::map<uint32_t, std::unique_ptr<Obj>> cursorById;

    bool showsHidden = false, testing = false, deletable = true, dialogRuns = true, itemRemoved = true, haveSegment = true,
         haveThumbnail = false;
    bool haveServices = true; // the UI service manager is there once its cell is empty
    uint32_t partKind = 2, partSubKind = 1, ageIndex = 4;
    uint32_t collectionCount = 1, collectionTypes = 0x40, lotGroup = 0x7000001;
    std::set<uint32_t> keysDown;
    std::function<Obj *(const Key &)> findResource; // what the resource manager has; without it `entry` for any key
    std::vector<Tone *> overlays, hairTones, skinTones;
    SkinEntry *entry = nullptr;
    // What the thumbnail service draws: null for nothing.
    Obj *drawn = nullptr;
    std::function<Obj *()> script; // the control set of a UI script

    explicit PanelWorld(difftest::Context &ctx) : World(ctx)
    {
        gPanelWorld = this;
        for (Win *window : {&root, &parent, &owner}) Extend(*window);
        parent.GetObj<100>(parentHandler);

        // The window manager, as cGZWin's constructor, Teardown and destructor use it.
        winMgr.On<13, 2>([](const uint32_t *a) {
            const auto &message = *reinterpret_cast<const WindowMessage *>(a[1]);
            Log("post to " + NameOf(a[0]) + ": " + X(message.id) + "," + X(static_cast<uint32_t>(message.param1)) + "," +
                X(static_cast<uint32_t>(message.param2)) + "," + X(message.param3));
            return 1u;
        });
        winMgr.On<18, 1>([](const uint32_t *) { return 1u; });
        winMgr.On<19, 1>([](const uint32_t *) { return 1u; });
        winMgr.On<20, 1>([](const uint32_t *) { return 1u; });
        SetUpWindowManager();
        cursors.On<9, 1>([this](const uint32_t *a) { return U(&Cursor(a[0])); });
        cursors.On<12, 1>([](const uint32_t *a) { return Log("push cursor " + X(a[0])), 1u; });
        cursors.On<13, 0>([](const uint32_t *) { return Log("pop cursor"), 1u; });

        const Handler findService = framework.on[5];
        framework.On<5, 3>([this, findService](const uint32_t *a) {
            if (a[0] != 0x0bd09b0b || haveServices) return findService(a);
            Put(a[2], nullptr);
            return 0u;
        });

        editor.On<3, 2>([](const uint32_t *a) { return Log("editor.Refresh(" + B(a[0]) + "," + B(a[1]) + ")"), 0u; });
        editor.On<10, 1>([](const uint32_t *a) {
            return Log("editor.MarkChanged(" + N(static_cast<int32_t>(a[0])) + ")"), 0u;
        });
        editor.On<13, 1>([](const uint32_t *a) { return Log("editor.OnContentDeleted(" + KeyText(a[0]) + ")"), 0u; });
        editor.Get<24>(partKind);
        editor.Get<26>(partSubKind);
        editor.Get<28>(ageIndex);
        editor.On<76, 0>([this](const uint32_t *) { return Al(showsHidden); });

        catalog.On<4, 0>([](const uint32_t *) { return Log("catalog.Refresh"), 0u; });
        catalog.On<9, 1>([](const uint32_t *a) { return Log("catalog.SelectFirstWithoutItem(" + B(a[0]) + ")"), 0u; });
        catalog.On<10, 1>([](const uint32_t *a) { return Log("catalog.Deselect(" + B(a[0]) + ")"), 0u; });
        catalog.Get<15>(collectionTypes);
        catalog.GetObj<17>(selectedCollection);
        catalog.Get<18>(collectionCount);

        casSystem.On<15, 1>([this](const uint32_t *) { return Al(deletable); });
        casSystem.On<16, 1>([](const uint32_t *a) { return Log("casSystem.Delete(" + KeyText(a[0]) + ")"), 1u; });
        skins.On<14, 6>([this](const uint32_t *a) { return FindTones("skin tones", skinTones, a); });
        skins.On<17, 6>([this](const uint32_t *a) { return FindTones("hair tones", hairTones, a); });
        skins.On<20, 8>([this](const uint32_t *a) {
            Log("find overlays " + X(a[1] & 0xff) + "," + X(a[2] & 0xff) + "," + X(a[3] & 0xff) + "," + (a[4] ? "tone" : "null") +
                "," + (a[5] ? "tone" : "null") + "," + KeyText(a[6]) + "," + X(a[7] & 0xffff));
            for (Tone *overlay : overlays) reinterpret_cast<nTSCASCore::SkinPtrVector *>(a[0])->push_back(overlay);
            return 0u;
        });
        gameState.Get<11>(lotGroup);
        globals.On<31, 0>([this](const uint32_t *) { return Al(testing); });

        uiServices.GetObj<3>(notificationsObj);
        uiServices.GetObj<5>(dialogsObj);
        uiServices.GetObj<9>(collectionsObj);
        notifications.On<3, 4>([](const uint32_t *a) {
            Log("notify " + N(static_cast<int32_t>(a[0])) + " '" + Text(a[1]) + "'," + (a[2] ? "info" : "null") + "," + N(a[3]));
            return 1u;
        });
        dialogs.GetObj<18>(selectDialogObj);
        selectDialog.On<4, 1>([this](const uint32_t *a) {
            return Log("selectDialog.Run(" + KeyText(a[0]) + ")"), Al(dialogRuns);
        });
        selectDialog.On<5, 1>([](const uint32_t *a) { return Log("selectDialog.SetTypeMask(" + X(a[0]) + ")"), 0u; });
        selectDialog.On<6, 1>([](const uint32_t *a) { return Log("selectDialog.SetShowsHidden(" + B(a[0]) + ")"), 0u; });
        selectDialog.GetObj<7>(dialogCollection);
        collections.On<18, 2>([](const uint32_t *a) { return Item("add", a), 1u; });
        collections.On<19, 2>([this](const uint32_t *a) { return Item("remove", a), Al(itemRemoved); });
        thumbnails.On<54, 5>([this](const uint32_t *a) {
            Log("draw " + NameOf(a[0]) + "," + KeyText(a[1]) + "," + N(static_cast<int32_t>(a[4])));
            return drawn && drawn->Query(a[2], a[3]);
        });
        thumbnails.On<56, 1>([this](const uint32_t *) { return Al(haveThumbnail); });
        thumbnails.On<57, 1>([](const uint32_t *a) { return Log("thumbnails.Remove(" + KeyText(a[0]) + ")"), 0u; });

        persist.On<3, 0>([this](const uint32_t *) { return U(&segments); });
        persist.On<5, 5>([this](const uint32_t *a) {
            Log("persist.Get(" + KeyText(a[0]) + "," + X(a[1]) + "," + N(a[3]) + "," + N(a[4]) + ")");
            Obj *const found = findResource ? findResource(*reinterpret_cast<const Key *>(a[0])) : entry;
            return found && found->Query(a[1], a[2]);
        });
        segments.On<34, 2>([this](const uint32_t *a) {
            Log("segment of " + KeyText(a[0]));
            Put(a[1], haveSegment ? &segment : nullptr);
            if (haveSegment) ++segment.refs;
            return Al(haveSegment);
        });
        segment.On<11, 1>([](const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->Copy(cRZString("sims/file.package"));
            return 0u;
        });

        for (uint16_t text : {4, 0xe, 0xf, 0x15, 0x16, 0x17, 0x18})
            Text_(0x7f549c7f, 0x8c, text, "text " + N(text));

        cells.Set(0x10cc2e4, &winMgr);
        cells.Set(0x10cc8ec, &casSystem);
        cells.Set(0x10cc2a8, &gameState);
        cells.Set(0x10faf74, &skins);
        for (const Obj *object : {static_cast<const Obj *>(&root), static_cast<const Obj *>(&parent),
                                  static_cast<const Obj *>(&owner), static_cast<const Obj *>(&editor),
                                  static_cast<const Obj *>(&catalog), static_cast<const Obj *>(&casSystem),
                                  static_cast<const Obj *>(&skins), static_cast<const Obj *>(&segment),
                                  static_cast<const Obj *>(&collection), static_cast<const Obj *>(&collections),
                                  static_cast<const Obj *>(&notifications)})
            watched.push_back(object);
    }
    ~PanelWorld() { gPanelWorld = nullptr; }

    void SetUpWindowManager()
    {
        static Obj *nothing = nullptr;
        winMgr.GetObj<29>(nothing); // the capture
        winMgr.On<24, 1>([](const uint32_t *) { return 1u; });
        winMgr.GetObj<25>(nothing); // the window under the mouse
        winMgr.On<27, 1>([](const uint32_t *) { return 0u; });
        winMgr.On<28, 1>([](const uint32_t *) { return 0u; });
        winMgr.On<31, 1>([](const uint32_t *) { return 1u; });
        winMgr.GetObj<33>(cursorManager);
        winMgr.GetObj<37>(nothing); // the focus
        winMgr.On<38, 1>([](const uint32_t *) { return 0u; });
        winMgr.GetObj<39>(nothing); // the keyboard
    }
    Obj &Cursor(uint32_t id)
    {
        difftest::NotCounted quiet;
        std::unique_ptr<Obj> &cursor = cursorById[id];
        if (!cursor) {
            cursor = std::make_unique<Obj>("cursor " + X(id));
            cursor->On<5, 1>([id](const uint32_t *a) { return Log("cursor " + X(id) + ".Set(" + B(a[0]) + ")"), 0u; });
        }
        return *cursor;
    }
    static void Item(const char *what, const uint32_t *a)
    {
        const auto *id = reinterpret_cast<const uint32_t *>(a[1]);
        Log(std::string(what) + " item " + X(id[0]) + "/" + X(id[1]) + "/" + X(id[2]) + "/" + X(id[3]) + " of " + NameOf(a[0]));
    }
    static uint32_t FindTones(const char *what, const std::vector<Tone *> &tones, const uint32_t *a)
    {
        Log(std::string("find ") + what + " " + X(a[1] & 0xff) + "," + X(a[2] & 0xff) + "," + X(a[3] & 0xff) + "," + X(a[4]) + "," +
            (a[5] ? "creator" : "null"));
        for (Tone *tone : tones) reinterpret_cast<nTSCASCore::SkinPtrVector *>(a[0])->push_back(tone);
        return 0;
    }
};

// ---- the control set of a thumbnail's UI script ----------------------------------------------------------------------

struct ThumbnailScript {
    Obj controls{"controls"};
    Frame frame{"frame", 5};
    TabButton button{"button", 5};
    Picture picture{"picture", 6};
    Buffer drawn{"scriptPicture", 32, 32};
    Win customBadge{"customBadge", 0x222}, baseBadge{"baseBadge", 0x100};
    Picture packBadge{"packBadge", 0x102};
    Obj *first = &frame.window;
    std::map<uint32_t, Obj *> byId;

    ThumbnailScript()
    {
        frame.window.children = {&button};
        frame.window.left = 7;
        frame.window.top = 9;
        picture.image = &drawn;
        for (Win *window : {&customBadge, &baseBadge}) Extend(*window);
        byId = {{6, &picture.window}, {0x222, &customBadge}, {0x100, &baseBadge}, {0x102, &packBadge.window}};
        controls.faces[cIGZScriptableControlSet::kIID] = &controls;
        controls.On<7, 1>([this](const uint32_t *a) { return U(Find(byId, a[0])); });
        controls.On<8, 1>([this](const uint32_t *a) { return a[0] == 0 ? U(first) : 0u; });
        controls.On<9, 1>([](const uint32_t *a) { return Log("controls.SetOwnsWindows(" + B(a[0]) + ")"), 0u; });
        gPanelWorld->script = [this] { return &controls; };
        for (const Obj *object : {static_cast<const Obj *>(&controls), static_cast<const Obj *>(&frame),
                                  static_cast<const Obj *>(&frame.window), static_cast<const Obj *>(&button),
                                  static_cast<const Obj *>(&button.window), static_cast<const Obj *>(&picture),
                                  static_cast<const Obj *>(&picture.window), static_cast<const Obj *>(&drawn),
                                  static_cast<const Obj *>(&customBadge), static_cast<const Obj *>(&baseBadge),
                                  static_cast<const Obj *>(&packBadge), static_cast<const Obj *>(&packBadge.window)})
            gWorld->watched.push_back(object);
    }
};

// ---- stand-ins -------------------------------------------------------------------------------------------------------

inline bool __cdecl StandLoadScript(uint32_t instance, cIGZUnknown *arg, cIGZWinProc *proc, cIGZScriptableControlSet **out,
                                    bool screenSized)
{
    Log("LoadUIScript(" + X(instance) + "," + (arg ? "arg" : "null") + "," + (proc ? "proc" : "null") + "," + N(screenSized) +
        ")");
    Obj *const controls = gPanelWorld->script ? gPanelWorld->script() : nullptr;
    if (controls) ++controls->refs;
    Put(U(out), controls);
    return controls != nullptr;
}
inline bool __cdecl StandCopyPicture(cIGZBuffer *source, uint32_t iid, void **out)
{
    Log("copy " + NameOf(U(source)));
    if (!source) return false;
    return StandCopy(source, iid, out);
}
// The captions below a panel, whose window is not one of the fakes.
inline bool __fastcall StandLoadCaptions(cTSUIPropertyTable *table, void *, cIGZWin *window, uint32_t id)
{
    Log("LoadProperties(" + X(id) + ") of window " + X(window->GetID()));
    for (const auto &property : gWorld->properties)
        CallSlot<void>(table, 1, property.first.c_str(), property.second.c_str());
    return true;
}
inline bool __cdecl StandKeyDown(uint32_t key) { return gPanelWorld->keysDown.count(key) != 0; }

struct PanelStands {
    shape::CodePatch gameNew{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624, shape::CodeOf(&GameDelete)};
    shape::CodePatch gameAtexit{0x824cbe, shape::CodeOf(&NoAtexit)};
    shape::StandIn loadScript{0xb41b50, &LoadUIScript, &StandLoadScript};
    shape::StandIn loadImage{0x743877, &ui_image::LoadUIImageResource, &StandLoadUIImage};
    shape::StandIn fit{0x74206a, &ui_image::FitBuffer, &StandFit};
    shape::StandIn copy{0x7422fc, &ui_image::CopyBuffer, &StandCopyPicture};
    shape::StandIn mask{0x741d03, &ui_image::ApplyAlphaMask, &StandMask};
    shape::StandIn properties{0x744e87, &cTSUIPropertyTable::LoadFromChild, &StandLoadCaptions};
    shape::StandIn keyDown{0x9d0006, &cRZKeyboard::AsyncKeyDown, &StandKeyDown};
    svcfx::AllocatorScope allocator;
};

// ---- the subject -----------------------------------------------------------------------------------------------------

struct PanelFace {
    uint32_t offset, rva;
    const void *(*ours)();
    size_t slots;
};
struct PanelClass {
    uint32_t constructor, destructor;
    std::vector<PanelFace> faces;
};
template <class T> const PanelClass &PanelFacts();
template <> inline const PanelClass &PanelFacts<Component>()
{
    static const PanelClass facts{0x756444,
                                  0x756765,
                                  {{0, Component::kOriginalVTable, &Component::OwnVTable, 183},
                                   {0xf8, Component::kOriginalHandlerVTable, &Component::OwnHandlerVTable, 5},
                                   {0x168, Component::kOriginalComponentVTable, &Component::OwnComponentVTable, 22},
                                   {0x16c, Component::kOriginalFilterVTable, &Component::OwnFilterVTable, 4}}};
    return facts;
}
template <> inline const PanelClass &PanelFacts<cTSUIWinHandler>()
{
    static const PanelClass facts{0x7559ea,
                                  0x755a85,
                                  {{0, cTSUIWinHandler::kOriginalVTable, &cTSUIWinHandler::OwnVTable, 173},
                                   {0xf8, cTSUIWinHandler::kOriginalFaceVTable, &cTSUIWinHandler::OwnFaceVTable, 5}}};
    return facts;
}
template <> inline const PanelClass &PanelFacts<cTSUITabGroup>()
{
    static const PanelClass facts{0x745730, 0x7458dc, {}};
    return facts;
}

// Ours for functions without a hook row, by RVA: those of a class that only its factory leads to.
inline std::map<uint32_t, const void *> gOwnBodies;

// The slots a scenario stands in, by face offset and slot.
constexpr int StandKey(int face, int slot) { return face * 16 + slot; }
template <int K> inline Handler gStandSlot;
template <int K, class I> struct SlotStand;
template <int K, size_t... I> struct SlotStand<K, std::index_sequence<I...>> {
    template <size_t> using Word = uint32_t;
    static uint32_t __fastcall F(void *, void *, Word<I>... a)
    {
        const uint32_t args[] = {a..., 0};
        return gStandSlot<K>(args);
    }
};

// An object of the class on one of the routes, with copies of the route's tables. Its fields are read through our class: the
// layouts are the same.
template <class T> class TestSubject {
public:
    TestSubject(difftest::Context &ctx, Route itsRoute) : route(itsRoute), mCtx(ctx)
    {
        Rebuild();
    }
    TestSubject(const TestSubject &) = delete;
    TestSubject &operator=(const TestSubject &) = delete;
    ~TestSubject()
    {
        if constexpr (std::is_base_of_v<cGZWin, T>)
            if (get()->mRefCount != kHolders) Log("references left: " + N(static_cast<int32_t>(get()->mRefCount - kHolders)));
        Run<void>(PanelFacts<T>().destructor, mMemory);
        difftest::NotCounted quiet;
        std::vector<std::vector<void *>>().swap(mTables);
    }
    T *get() { return reinterpret_cast<T *>(mMemory); }
    T *operator->() { return get(); }

    // Runs the constructor; also for the subject's own end once a scenario has run the destructor.
    void Rebuild()
    {
        std::memset(mMemory, 0, sizeof mMemory);
        const PanelClass &facts = PanelFacts<T>();
        const uint32_t constructor = facts.constructor;
        void *const made = Run<void *>(constructor, mMemory);
        if (made != mMemory) Log("the constructor returns another object");
        // Held by somebody, so that a Release in a scenario does not end it.
        if constexpr (std::is_base_of_v<cGZWin, T>) get()->mRefCount += kHolders;
        difftest::NotCounted quiet;
        mTables.clear();
        for (const PanelFace &face : facts.faces) {
            uint32_t word;
            std::memcpy(&word, mMemory + face.offset, sizeof word);
            const void *const expected =
                route == Route::kOriginal ? GameAddress<void>(face.rva) : face.ours();
            if (word != U(expected)) Log("another table at " + X(face.offset));
            if (route == Route::kHooked) {
                mTables.push_back(hookedtable::HookedTable(face.rva, face.slots).slots);
            } else {
                const auto *const table = static_cast<void *const *>(expected);
                mTables.emplace_back(table, table + face.slots);
            }
            word = U(mTables.back().data());
            std::memcpy(mMemory + face.offset, &word, sizeof word);
        }
    }

    // Slot `Slot` of the face at `Face` answers with `handler` from now on.
    template <int Face, int Slot, int Arity> void On(Handler handler)
    {
        difftest::NotCounted quiet;
        constexpr int kKey = StandKey(Face, Slot);
        gStandSlot<kKey> = std::move(handler);
        Table(Face)[Slot] = reinterpret_cast<void *>(&SlotStand<kKey, std::make_index_sequence<Arity>>::F);
    }
    // Through the object's table.
    template <class R, class... A> R Call(unsigned slot, A... a) { return CallSlot<R>(mMemory, slot, a...); }
    template <class R, class... A> R CallFace(uint32_t offset, unsigned slot, A... a)
    {
        return CallSlot<R>(mMemory + offset, slot, a...);
    }
    // The function at `rva`: the original's, or what its hook row installs.
    template <class R, class... A> R Run(uint32_t rva, void *object, A... a)
    {
        using Fn = R(__thiscall *)(void *, A...);
        if (route == Route::kOriginal) return mCtx.Original<Fn>(rva)(object, a...);
        const HookSpec *const hook = hookedtable::HookAt(rva);
        const auto own = gOwnBodies.find(rva);
        if (!hook && own == gOwnBodies.end()) {
            std::fprintf(stderr, "uipanelfx: no hook row for 0x%x\n", rva);
            std::abort();
        }
        return reinterpret_cast<Fn>(hook ? hook->replacement : const_cast<void *>(own->second))(object, a...);
    }
    template <class R, class... A> R Fn(uint32_t rva, A... a) { return Run<R>(rva, mMemory, a...); }

    static constexpr uint32_t kHolders = 100;
    const Route route;

private:
    std::vector<void *> &Table(uint32_t offset)
    {
        const std::vector<PanelFace> &faces = PanelFacts<T>().faces;
        for (size_t i = 0; i < faces.size(); ++i)
            if (faces[i].offset == offset) return mTables[i];
        std::abort();
    }
    difftest::Context &mCtx;
    alignas(8) uint8_t mMemory[sizeof(T)];
    std::vector<std::vector<void *>> mTables;
};

// Runs `scenario(subject, world)` on every route and compares the logs, the references and what is left allocated. The
// original's log must hold `expected`, so a scenario that does nothing fails.
template <class T, class Scenario>
void Compare(difftest::Context &ctx, const std::string &what, const std::string &expected, Scenario scenario)
{
    const PanelStands stands;
    std::vector<std::string> original;
    for (Route route : kRoutes) {
        PanelWorld world(ctx);
        gLog.clear();
        int64_t blocks;
        {
            difftest::AllocationCounter counter;
            {
                TestSubject<T> subject(ctx, route);
                scenario(subject, world);
            }
            blocks = counter.Blocks();
        }
        world.LogReferences();
        if (route == Route::kOriginal) {
            original = gLog;
            bool found = false;
            for (const std::string &line : original) found = found || line.find(expected) != std::string::npos;
            ++ctx.cases;
            if (!found) ctx.Fail("%s: the original's log has no '%s'", what.c_str(), expected.c_str());
        } else {
            ++ctx.cases;
            if (blocks != 0) ctx.Fail("%s (%s): %d blocks left", what.c_str(), RouteName(route), static_cast<int>(blocks));
            SameLogs(ctx, what + " (" + RouteName(route) + ")", original, gLog);
        }
    }
}

} // namespace uipanelfx
