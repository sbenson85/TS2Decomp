#pragma once
// The world of tests/ui_tutorial_manager.cpp: the services, windows, episodes and files a cTSTutorialManager reaches, as
// recording fakes, and Compare, which plays a scenario on a manager of the game's factory and on one of ours.
//
// The dialogs and the episodes' parser are each side's real classes, with their work (the dialogs' windows, the parser's
// files) stood in for.
// fakes: cIGZWinMgr, cIGZCursorManager, cIGZWin, cIGZWinBitmap, cIGZBuffer, cIGZMessageServer2, cIGZCOM, cITSGlobals,
// fakes: cITSGameStateController, cITSNeighborhoodInfo, cITSPersistSystem, cITSObjectFileRef, cITSSimulator,
// fakes: cITSFamilyManager, cITSFamily, cITSTutorialEpisodeInfo, GscObjectTable, cTSObject, cTSTreeSim
#include "app/AppInit.h"
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "fuzz_helpers.h"
#include "gz/CommandParser.h"
#include "gz/cGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "ifaces/cIGZVariant.h"
#include "rz/GameAllocator.h"
#include "rz/cRZMessage2Standard.h"
#include "shape.h"
#include "ts/cTSCatalog.h" // GZStringList
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSSimulator.h"
#include "ts_services_fixture.h"
#include "ts_win_cheat_console_fakes.h"
#include "ui/cTSTutorialManager.h"
#include "ui/cTSUIPaintingService.h"
#include "ui_world_fx.h"

#include <cstdint>
#include <cstring>
#include <deque>
#include <map>
#include <memory>
#include <new>
#include <string>
#include <utility>
#include <vector>

namespace tutorialfx {

using cc_test::StoreOutPtr;
using cc_test::cfx::Fake;
using cc_test::cfx::gLog;
using cc_test::cfx::Hex;
using cc_test::cfx::Log;
using fuzz::DirtyBool;
using uiworld::CountRefs;

constexpr uint32_t kRvaCreate = 0x7232a2, kRvaCtor = 0x722bd3, kRvaDtor = 0x722cfa, kRvaDeletingDtor = 0x722e0c;

constexpr uint32_t kCellController = 0x10cc2a8, kCellPersist = 0x10faf6c, kCellCachedMsgServer = 0x10f519c;
constexpr uint32_t kMsgServerService = 0x04fa845b;
constexpr uint32_t kEnabled = cGZWin::kFlagEnabled;
constexpr uint32_t kButtonCommand = 0x287259f6;

inline uint32_t U(const void *p) { return shape::P(p); }
inline std::string Num(int64_t v) { return std::to_string(v); }
inline std::string Text(const cIGZString *s) { return s ? "'" + std::string(s->ToChar()) + "'" : "null"; }
inline void *SlotCode(const void *face, unsigned slot) { return (*static_cast<void *const *const *>(face))[slot]; }

struct World;
inline World *gWorld = nullptr;

struct Episode {
    Fake f;
    cRZString title, neighborhood, lot;
    uint32_t state = 77;
    bool autoMoveIn = false;
    explicit Episode(const char *label, const char *hood, const char *lotName) : f(label), neighborhood(hood), lot(lotName)
    {
        CountRefs(f, 0);
        title.mString = std::string("title of ") + label;
        f.On(3, 1, [this](void *, const uint32_t *a) {
            state = a[0];
            Log(f.obj.label + ".SetState(" + Num(state) + ")");
            return 0u;
        });
        f.On(13, 0, [this](void *, const uint32_t *) { return state; });
        f.On(14, 0, [this](void *, const uint32_t *) { return U(title.AsInterface()); });
        f.On(16, 0, [this](void *, const uint32_t *) { return U(neighborhood.AsInterface()); });
        f.On(17, 0, [this](void *, const uint32_t *) { return U(lot.AsInterface()); });
        f.On(20, 0, [this](void *, const uint32_t *) { return DirtyBool(autoMoveIn, 20); });
    }
    cITSTutorialEpisodeInfo *get() { return static_cast<cITSTutorialEpisodeInfo *>(f.get()); }
};

// A window: flags, a property, hooks.
struct Window {
    Fake f;
    uint32_t flags = 0, id = 0, userData = 0;
    int32_t width = 0, height = 0, right = 0, area[4] = {};
    bool registered = true, isButton = false, visible = true;
    Window *parent = nullptr;
    ifaces::cIGZVariant *saved = nullptr;
    std::vector<cIGZWinMessageFilter *> hooks;

    explicit Window(const char *label) : f(label)
    {
        CountRefs(f, 10);
        const auto log = [this](const std::string &text) { Log(f.obj.label + "." + text); };
        f.On(0, 2, [this, log](void *, const uint32_t *a) {
            log("QueryInterface(" + Hex(a[0]) + ")");
            if (a[0] != cIGZWinBtn::kIID || !isButton) return DirtyBool(false);
            StoreOutPtr(a[1], f.get());
            f.obj.handlers[1](f.get(), nullptr);
            return DirtyBool(true);
        });
        f.On(11, 0, [this](void *, const uint32_t *) { return parent ? U(parent->f.get()) : 0u; });
        f.On(19, 1, [log](void *, const uint32_t *a) { return log("InsertChild(" + Name(a[0]) + ")"), 1u; });
        f.On(21, 1, [log](void *, const uint32_t *a) { return log("DestroyWindow(" + Name(a[0]) + ")"), 1u; });
        f.On(28, 0, [log](void *, const uint32_t *) { return log("BringToFront"), 1u; });
        f.On(49, 0, [this](void *, const uint32_t *) { return uint32_t(width); });
        f.On(50, 0, [this](void *, const uint32_t *) { return uint32_t(height); });
        f.On(53, 0, [this](void *, const uint32_t *) { return uint32_t(right); });
        f.On(58, 1, [this](void *, const uint32_t *a) {
            std::memcpy(reinterpret_cast<void *>(a[0]), area, sizeof(area));
            return 0u;
        });
        f.On(63, 1, [this, log](void *, const uint32_t *a) {
            const auto *const r = reinterpret_cast<const int32_t *>(a[0]);
            log("SetAreaRect(" + Num(r[0]) + "," + Num(r[1]) + "," + Num(r[2]) + "," + Num(r[3]) + ")");
            width = r[2] - r[0], height = r[3] - r[1];
            return 0u;
        });
        f.On(66, 2, [log](void *, const uint32_t *a) {
            return log("MoveTo(" + Num(int32_t(a[0])) + "," + Num(int32_t(a[1])) + ")"), 0u;
        });
        f.On(78, 0, [this](void *, const uint32_t *) { return id; });
        f.On(82, 1, [this, log](void *, const uint32_t *a) {
            log("IsFlagSet(" + Hex(a[0]) + ")");
            return DirtyBool((flags & a[0]) != 0, 82);
        });
        f.On(83, 2, [this, log](void *, const uint32_t *a) {
            const bool on = (a[1] & 0xff) != 0; // as the window's: `test bl, bl` at 0x932c9b
            log("SetFlag(" + Hex(a[0]) + "," + Num(on) + ")");
            flags = on ? flags | a[0] : flags & ~a[0];
            return 0u;
        });
        f.On(84, 1, [log](void *, const uint32_t *a) { return log("SetVisible(" + Hex(a[0]) + ")"), 0u; });
        f.On(85, 0, [log](void *, const uint32_t *) { return log("Hide"), 0u; });
        f.On(86, 0, [this](void *, const uint32_t *) { return DirtyBool(visible, 86); });
        f.On(100, 0, [this](void *, const uint32_t *) { return userData; });
        f.On(105, 0, [log](void *, const uint32_t *) { return log("Invalidate"), 0u; });
        f.On(126, 2, [this, log](void *, const uint32_t *a) {
            log("GetProperty(" + Hex(a[0]) + ")");
            if (!saved) return DirtyBool(false);
            saved->AddRef();
            StoreOutPtr(a[1], saved);
            return DirtyBool(true);
        });
        f.On(127, 2, [this, log](void *, const uint32_t *a) {
            auto *const value = reinterpret_cast<ifaces::cIGZVariant *>(a[1]);
            log("SetProperty(" + Hex(a[0]) + "," + (value ? Num(*value->AsBoolRef()) : "null") + ")");
            if (value) value->AddRef();
            if (saved) log("last of the old value: " + Num(int64_t(saved->Release())));
            saved = value;
            return DirtyBool(true);
        });
        f.On(129, 1, [this, log](void *, const uint32_t *a) {
            log("AddMessageHook");
            hooks.push_back(reinterpret_cast<cIGZWinMessageFilter *>(a[0]));
            hooks.back()->AddRef();
            return DirtyBool(true);
        });
        f.On(130, 1, [this, log](void *, const uint32_t *a) {
            for (size_t i = 0; i < hooks.size(); ++i) {
                if (U(hooks[i]) != a[0]) continue;
                log("RemoveMessageHook(" + Num(int64_t(i)) + ") of " + Num(int64_t(hooks.size())));
                hooks[i]->Release();
                hooks.erase(hooks.begin() + int32_t(i));
                return DirtyBool(true);
            }
            log("RemoveMessageHook(unknown)");
            return DirtyBool(false);
        });
    }
    static std::string Name(uint32_t window); // of any window of the world
    cIGZWin *get() { return static_cast<cIGZWin *>(f.get()); }
};

struct Family {
    Fake f{"family"};
    cRZString name;
    explicit Family(const char *text) : name(text)
    {
        f.On(37, 0, [this](void *, const uint32_t *) { return U(&name); });
    }
};

// What a file of episodes gives the parser.
struct EpisodeFile {
    std::vector<Episode *> episodes; // null: an entry without an episode
    bool broken = false;             // an error after them
};

struct World {
    svcfx::AllocatorScope allocator;
    uiworld::Cells cells;
    Fake framework{"framework"}, winMgr{"winMgr"}, cursor{"cursor"}, msgServer{"msgServer"}, com{"com"}, globals{"globals"},
        controller{"controller"}, neighborhood{"neighborhood"}, persist{"persist"}, fileRef{"fileRef"}, simulator{"simulator"},
        families{"families"}, bitmap{"bitmap"}, picture{"picture"}, table{"table"}, object{"object"}, treeSim{"treeSim"},
        controls{"controls"};
    Window mainWindow{"mainWindow"}, arrow{"arrow"}, target{"target"}, outer{"outer"}, button{"button"}, button2{"button2"},
        panel{"panel"}, panel2{"panel2"};
    std::vector<Window *> windows{&mainWindow, &arrow, &target, &outer, &button, &button2, &panel, &panel2};
    Episode first{"first", "N001", "One"}, second{"second", "Tutorial", "Two"}, third{"third", "Tutorial", "Three"},
        cas{"cas", "Tutorial", "cas!"};
    cc_test::COMDirectorOverride director;
    const uint8_t *manager = nullptr; // the object under test

    bool haveOption = true, haveController = true, haveNeighborhood = true, havePersist = true, haveFileRef = true,
         haveSimulator = true, haveBitmap = true, havePicture = true;
    int32_t neighborhoodNumber = 3;
    std::vector<std::string> optionFiles;
    std::map<std::string, EpisodeFile> files;
    std::map<std::string, int32_t> bindErrors; // by lot file
    std::map<std::string, int16_t> lotStates;  // the tutorial's global in the lot's simulator
    std::string boundLot;
    uint32_t readError = 0;
    std::vector<std::pair<int16_t, std::unique_ptr<Family>>> familyList;
    std::deque<uint32_t> elapsed; // the stopwatch's answers; the last one stays
    bool dialogMayLoad = true, dialogPicks = true;
    Episode *picked = nullptr;
    uint32_t dialogResult = 2;

    uint64_t loaded = 0, broken = 0; // episodes given to the parser, errors thrown

    // ---- stand-ins for the code of both sides ----

    static bool __cdecl OptionList(uint32_t id, void *list, uint32_t a, uint32_t b, int32_t mask)
    {
        Log("GetAppOptionList(" + Hex(id) + "," + Num(a) + "," + Num(b) + "," + Num(mask) + ")");
        if (!gWorld->haveOption) return false;
        for (const std::string &file : gWorld->optionFiles) static_cast<GZStringList *>(list)->push_back(GZString(file.c_str()));
        return true;
    }
    static bool __cdecl LoadImage(uint32_t id, uint32_t iid, void **out, uint32_t group)
    {
        Log("LoadUIImageResource(" + Hex(id) + "," + Hex(iid) + "," + Hex(group) + ")");
        if (!gWorld->havePicture) return false;
        gWorld->picture.obj.handlers[1](gWorld->picture.get(), nullptr);
        *out = gWorld->picture.get();
        return true;
    }
    static uint32_t __fastcall Elapsed(const cRZStopwatch *watch, void *)
    {
        Log("Elapsed, mode " + Num(watch->mMode));
        if (gWorld->elapsed.empty()) return 0;
        const uint32_t time = gWorld->elapsed.front();
        if (gWorld->elapsed.size() > 1) gWorld->elapsed.pop_front();
        return time;
    }
    static void __fastcall Restart(cRZStopwatch *, void *) { Log("Restart"); }
    static void __fastcall Stop(cRZStopwatch *, void *) { Log("Stop"); }

    static void __fastcall RunFile(void *face, void *, const char *path, uint32_t flags)
    {
        Log("RunFile(" + std::string(path) + "," + Num(flags) + ")");
        // The parser's own list, at its place in either side's object (the face is the parser's +0x1c8).
        auto *const parser = reinterpret_cast<cTSTutorialParser *>(static_cast<uint8_t *>(face) - 0x1c8);
        const EpisodeFile &file = gWorld->files[path];
        for (Episode *const episode : file.episodes) {
            parser->mEpisodes.push_back(cRZAutoRefCount<cITSTutorialEpisodeInfo>(episode ? episode->get() : nullptr));
            ++gWorld->loaded;
        }
        if (!file.broken) return;
        ++gWorld->broken;
        throw nGZCommandParser::cError("a broken file");
    }

    static uint32_t __fastcall DialogLoadWindow(cITSWinProcTutorialDialog *, void *, void **out)
    {
        Log("dialog.LoadWindow, controls " + std::string(*out ? "kept" : "null"));
        if (!gWorld->dialogMayLoad) return DirtyBool(false);
        gWorld->controls.obj.handlers[1](gWorld->controls.get(), nullptr);
        *out = gWorld->controls.get();
        return DirtyBool(true);
    }
    static uint32_t __fastcall DialogShow(cITSWinProcTutorialDialog *face, void *, void **episode, uint32_t *result)
    {
        auto *const dialog = reinterpret_cast<cTSWinProcTutorialDialog *>(reinterpret_cast<uint8_t *>(face) - 8);
        Log("dialog.Show at " + Num(dialog->mSelected) + (*episode ? ", an episode" : ", none") + (result ? "" : ", no result"));
        if (result) *result = gWorld->dialogResult;
        *episode = gWorld->picked ? gWorld->picked->get() : nullptr;
        return DirtyBool(gWorld->dialogPicks);
    }
    static uint32_t __fastcall PanelDismiss(void *, void *) { return Log("panel.Dismiss"), DirtyBool(true); }
    static uint32_t __fastcall PanelUnload(void *, void *) { return Log("panel.Unload"), DirtyBool(true); }
    static void __fastcall PanelSetShown(void *, void *, uint32_t shown) { Log("panel.SetShown(" + Num(shown & 0xff) + ")"); }
    static uint32_t __fastcall PanelShow(void *, void *, const cIGZString *episode, const cIGZString *title, const cIGZString *body,
                                         uint32_t pictureId, int32_t step, int32_t total, uint32_t modal)
    {
        Log("panel.Show(" + Text(episode) + "," + Text(title) + "," + Text(body) + "," + Hex(pictureId) + "," + Num(step) + "," +
            Num(total) + "," + Num(modal & 0xff) + ")");
        return DirtyBool(true);
    }
    static uint32_t __fastcall CallTree(void *, void *, uint32_t owner, uint32_t a, uint32_t tree, uint32_t b, uint32_t c,
                                        const uint16_t *arguments, uint32_t d, uint32_t e)
    {
        Log("CallTree(" + Hex(owner) + "," + Hex(a) + "," + Hex(tree) + "," + Hex(b) + "," + Hex(c) + ",[" + Num(arguments[0]) +
            " " + Num(arguments[1]) + " " + Num(arguments[2]) + " " + Num(arguments[3]) + "]," + Hex(d) + "," + Hex(e) + ")");
        return DirtyBool(true);
    }

    static void *const *VT(const void *vtable) { return static_cast<void *const *>(vtable); }
    using Dialog = cTSWinProcTutorialDialog;
    using Panel = cTSWinProcTutorialProgressDialog;
    // The parsers' RunFile slot: the thunk that finds the parser's base, so `this` is the face.
    std::unique_ptr<shape::CodePatch> gameRunFile, ourRunFile;
    shape::StandIn optionList{0x1d0c60, &appinit::GetAppOptionList, &OptionList};
    shape::StandIn loadImage{0x743877, &ui_image::LoadUIImageResource, &LoadImage};
    shape::StandIn elapsedStand{0x1c9256, &cRZStopwatch::Elapsed, &Elapsed};
    shape::StandIn restart{0x1c95ec, &cRZStopwatch::Restart, &Restart};
    shape::StandIn stop{0x1c9842, &cRZStopwatch::Stop, &Stop};
    shape::StandIn dialogLoad{0x7ca19a, shape::VirtualMemberCode(&cITSWinProcTutorialDialog::LoadWindow, VT(Dialog::OwnFaceVTable())),
                              &DialogLoadWindow};
    shape::StandIn dialogShow{0x7ca7a4, shape::VirtualMemberCode(&cITSWinProcTutorialDialog::Show, VT(Dialog::OwnFaceVTable())),
                              &DialogShow};
    shape::StandIn panelDismiss{0x7c9348, shape::OurVirtualBody<Panel>(&Panel::Dismiss), &PanelDismiss};
    shape::StandIn panelUnload{0x7c8891, shape::OurVirtualBody<Panel>(&Panel::Unload), &PanelUnload};
    shape::StandIn panelSetShown{0x7c8924, shape::OurVirtualBody<Panel>(&Panel::SetShown), &PanelSetShown};
    shape::StandIn panelShow{0x7c8947, shape::OurVirtualBody<Panel>(&Panel::Show), &PanelShow};

    std::string WindowName(uint32_t p) const
    {
        for (const Window *const w : windows)
            if (p == U(&w->f.obj)) return w->f.obj.label;
        return p ? "unknown" : "null";
    }

    static void LogMessage(const char *what, cIGZMessage2Standard *message)
    {
        std::string line = std::string(what) + " " + Hex(message->GetType()) + " " + Hex(message->GetData1()) + " " +
                           Hex(message->GetData2());
        if (message->HasString()) {
            constexpr uint32_t kStringIid = 0x089b7dc8;
            void *found = nullptr;
            message->GetString(kStringIid, &found);
            auto *const text = static_cast<cIGZString *>(found);
            line += " " + Text(text);
            if (text) text->Release();
        }
        Log(line);
    }

    explicit World(difftest::Context &ctx) : cells(ctx), director(ctx, com.get())
    {
        gWorld = this;
        framework.On(uiworld::slot::kFrameworkGetSystemService, 3, [this](void *, const uint32_t *a) {
            const bool server = a[0] == kMsgServerService;
            if (server) msgServer.obj.handlers[1](msgServer.get(), nullptr);
            StoreOutPtr(a[2], server ? msgServer.get() : nullptr);
            return server ? 1u : 0u;
        });
        for (Fake *const f : {&msgServer, &neighborhood, &fileRef, &simulator, &families, &bitmap, &picture, &controls})
            CountRefs(*f, 0);

        winMgr.On(3, 0, [this](void *, const uint32_t *) { return U(mainWindow.f.get()); });
        winMgr.On(12, 5, [this](void *, const uint32_t *a) {
            Log("PostWinMessage(" + WindowName(a[0]) + "," + Hex(a[1]) + "," + Hex(a[2]) + "," + Hex(a[3]) + "," + Hex(a[4]) + ")");
            return 0u;
        });
        winMgr.On(22, 1, [this](void *, const uint32_t *a) {
            for (const Window *const w : windows)
                if (a[0] == U(&w->f.obj)) return DirtyBool(w->registered, 22);
            return DirtyBool(false, 22);
        });
        winMgr.On(33, 0, [this](void *, const uint32_t *) { return U(cursor.get()); });
        cursor.On(12, 1, [](void *, const uint32_t *a) { return Log("PushAutoCursor(" + Hex(a[0]) + ")"), 1u; });
        cursor.On(13, 0, [](void *, const uint32_t *) { return Log("PopAutoCursor"), 1u; });

        msgServer.On(4, 2, [](void *, const uint32_t *a) {
            auto *const message = reinterpret_cast<cIGZMessage2Standard *>(a[0]);
            message->AddRef();
            LogMessage(a[1] & 0xff ? "posted, flag" : "posted", message);
            message->Release();
            return DirtyBool(true);
        });
        const auto notification = [this](const char *what) {
            return [this, what](void *, const uint32_t *a) {
                Log(std::string(what) + "(+" + Hex(a[0] - U(manager)) + "," + Hex(a[1]) + ")");
                return DirtyBool(true);
            };
        };
        msgServer.On(5, 2, notification("AddNotification"));
        msgServer.On(6, 2, notification("RemoveNotification"));

        com.On(3, 3, [this](void *, const uint32_t *a) {
            struct Class {
                uint32_t id, iid;
                Fake *made;
                bool there;
            };
            Log("GetClassObject(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            for (const Class &k : {Class{0x2c1e46ae, 0x0c1e4682, &families, true},
                                   Class{cTSObjectFileRef::kClassId, cITSObjectFileRef::kIid, &fileRef, haveFileRef},
                                   Class{0x53494d49, cITSSimulator::kIid, &simulator, haveSimulator},
                                   Class{cIGZWinBitmap::kClassID, cIGZWinBitmap::kIID, &bitmap, haveBitmap}}) {
                if (a[0] != k.id || a[1] != k.iid || !k.there) continue;
                k.made->obj.handlers[1](k.made->get(), nullptr);
                StoreOutPtr(a[2], k.made->get());
                return DirtyBool(true);
            }
            return DirtyBool(false);
        });

        globals.On(23, 0, [this](void *, const uint32_t *) { return haveController ? U(controller.get()) : 0u; });
        globals.On(26, 0, [this](void *, const uint32_t *) { return U(table.get()); });
        controller.On(6, 0, [this](void *, const uint32_t *) { return haveNeighborhood ? U(neighborhood.get()) : 0u; });
        neighborhood.On(12, 0, [this](void *, const uint32_t *) { return uint32_t(neighborhoodNumber); });

        persist.On(11, 1, [](void *, const uint32_t *a) {
            Log("GetGroupIdForPath(" + Text(reinterpret_cast<const cIGZString *>(a[0])) + ")");
            return 0x7a11u;
        });
        persist.On(73, 4, [this](void *, const uint32_t *a) {
            Log(std::string("ReadResourceFromSegment(") + (a[0] == U(simulator.get()) ? "simulator" : "?") + "," +
                (a[1] == U(fileRef.get()) ? "fileRef" : "?") + "," + Hex(a[2]) + "," + Hex(a[3]) + ")");
            return readError;
        });
        fileRef.On(6, 2, [this](void *, const uint32_t *a) {
            boundLot = reinterpret_cast<const cIGZString *>(a[0])->ToChar();
            Log("BindFile('" + boundLot + "'," + Num(a[1]) + ")");
            return uint32_t(bindErrors[boundLot]);
        });
        simulator.On(15, 1, [this](void *, const uint32_t *a) {
            Log("GetGlobal(" + Hex(a[0]) + ")");
            // The answer is a 16-bit word, sign extended by the caller.
            return 0x12340000u | static_cast<uint16_t>(lotStates[boundLot]);
        });

        families.On(3, 0, [](void *, const uint32_t *) { return Log("families.RegisterMessages"), 1u; });
        families.On(4, 0, [](void *, const uint32_t *) { return Log("families.UnregisterMessages"), 1u; });
        families.On(5, 1, [](void *, const uint32_t *a) { return Log("families.Load(" + Hex(a[0]) + ")"), 1u; });
        families.On(6, 0, [](void *, const uint32_t *) { return Log("families.Unload"), 0u; });
        families.On(19, 1, [this](void *, const uint32_t *a) {
            for (const auto &family : familyList)
                reinterpret_cast<std::vector<int16_t, GZServiceAllocator<int16_t>> *>(a[0])->push_back(family.first);
            return 0u;
        });
        families.On(11, 1, [this](void *, const uint32_t *a) {
            Log("GetFamily(" + Num(int32_t(a[0])) + ")");
            for (const auto &family : familyList)
                if (family.first == int32_t(a[0])) return U(family.second->f.get());
            return 0u;
        });

        bitmap.On(3, 0, [this](void *, const uint32_t *) { return U(arrow.f.get()); });
        bitmap.On(4, 1, [this](void *, const uint32_t *a) {
            return Log(a[0] == U(picture.get()) ? "bitmap.SetImage(picture)" : "bitmap.SetImage(?)"), 0u;
        });
        bitmap.On(11, 2, [](void *, const uint32_t *a) {
            return Log("bitmap.SetFlag(" + Hex(a[0]) + "," + Num(a[1] & 0xff) + ")"), 0u;
        });
        picture.On(9, 0, [](void *, const uint32_t *) { return 40u; });
        picture.On(10, 0, [](void *, const uint32_t *) { return 31u; });
        picture.On(23, 1, [](void *, const uint32_t *a) { return Log("picture.SetTransparency(" + Hex(a[0]) + ")"), 0u; });
        picture.On(30, 3, [](void *, const uint32_t *a) {
            return (a[0] & 0xff) << 16 | (a[1] & 0xff) << 8 | (a[2] & 0xff) | 0x7000000u;
        });

        table.On(29, 1, [this](void *, const uint32_t *a) {
            Log("FindObject(" + Num(int32_t(a[0])) + ")");
            return a[0] == 0x123 ? U(object.get()) : 0u;
        });
        object.On(6, 0, [this](void *, const uint32_t *) { return U(treeSim.get()); });
        object.On(89, 0, [](void *, const uint32_t *) { return 0x0b3ec7u; });
        treeSim.obj.table[15] = reinterpret_cast<void *>(&CallTree);

        cells.Set(uiworld::kCellFramework, framework.get());
        cells.Set(uiworld::kCellWinMgrCache, winMgr.get());
        cells.Set(uiworld::kCellGlobals, globals.get());
        cells.Set(kCellController, uint32_t{0});
        cells.Set(kCellCachedMsgServer, msgServer.get());

        mainWindow.right = 800;
        button.isButton = button2.isButton = true;
        button.id = 0xa1, button2.id = 0xa2;
        button.userData = U(panel.f.get()), button2.userData = U(panel2.f.get());

        const void *const stand = reinterpret_cast<const void *>(&RunFile);
        gameRunFile = std::make_unique<shape::CodePatch>(GameAddress<void *>(cTSTutorialParser::kParserVTable)[12], stand);
        cTSTutorialParser ours;
        ourRunFile = std::make_unique<shape::CodePatch>(SlotCode(static_cast<nGZCommandParser::cIBaseParser *>(&ours), 12), stand);
        gLog.clear();
    }
    ~World()
    {
        for (Window *const w : windows)
            if (w->saved) w->saved->Release();
        gWorld = nullptr;
    }

    // After havePersist is settled.
    void SetPersist() { cells.Set(kCellPersist, havePersist ? persist.get() : nullptr); }

    void AddFamily(int16_t id, const char *name) { familyList.emplace_back(id, std::make_unique<Family>(name)); }
};

inline std::string Window::Name(uint32_t window) { return gWorld->WindowName(window); }

// A manager of either side, by its faces.
struct Player {
    cITSTutorialManager *manager;
    cTSUIService *service;
    cIGZMessageTarget2 *target;
    explicit Player(cITSTutorialManager *m)
        : manager(m), service(reinterpret_cast<cTSUIService *>(reinterpret_cast<uint8_t *>(m) - 8)),
          target(reinterpret_cast<cIGZMessageTarget2 *>(reinterpret_cast<uint8_t *>(m) + 4))
    {
    }
};

// The worlds of all plays have one place: the hash map of windows walks in an order that depends on their addresses.
class WorldInPlace {
public:
    explicit WorldInPlace(difftest::Context &ctx) : mWorld(*::new (Place()) World(ctx)) {}
    ~WorldInPlace() { mWorld.~World(); }
    WorldInPlace(const WorldInPlace &) = delete;
    WorldInPlace &operator=(const WorldInPlace &) = delete;
    World &operator*() { return mWorld; }

private:
    static void *Place()
    {
        alignas(World) static uint8_t place[sizeof(World)];
        return place;
    }
    World &mWorld;
};

// Plays the scenario on both sides and compares the logs and the blocks left behind.
template <class Scenario> void Compare(difftest::Context &ctx, const char *what, uint32_t seed, Scenario scenario)
{
    std::vector<std::string> logs[2];
    long long blocks[2];
    for (const int side : {0, 1}) {
        WorldInPlace place(ctx);
        World &world = *place;
        std::vector<std::string>().swap(gLog);
        difftest::AllocationCounter heap;
        const Player player(side == 0 ? ctx.Original<cITSTutorialManager *(__cdecl *)()>(kRvaCreate)() : cTSTutorialManager::Create());
        world.manager = reinterpret_cast<const uint8_t *>(player.service);
        player.manager->AddRef();
        scenario(world, player);
        Log("released: " + Num(player.manager->Release()));
        heap.Stop();
        blocks[side] = heap.Blocks();
        logs[side] = gLog;
    }
    ++ctx.cases;
    if (blocks[0] != blocks[1]) ctx.Fail("%s seed %u: blocks left %lld / %lld", what, seed, blocks[0], blocks[1]);
    if (logs[0] == logs[1]) return;
    size_t i = 0;
    while (i < logs[0].size() && i < logs[1].size() && logs[0][i] == logs[1][i]) ++i;
    ctx.Fail("%s seed %u line %zu (after '%s'): original '%s', ours '%s'", what, seed, i, i ? logs[0][i - 1].c_str() : "",
             i < logs[0].size() ? logs[0][i].c_str() : "(end)", i < logs[1].size() ? logs[1][i].c_str() : "(end)");
}

inline cRZAutoRefCount<cIGZMessage2Standard> Message(uint32_t type, uint32_t data1 = 0, uint32_t data2 = 0)
{
    cRZAutoRefCount<cIGZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(type);
    message->SetData1(data1);
    message->SetData2(data2);
    return message;
}

} // namespace tutorialfx
