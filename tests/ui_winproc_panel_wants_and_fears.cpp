// Differential tests for cTSWinProcPanelWantsAndFears (0x118 bytes, vtables 0xde6714, +8 0xde677c, +0x14 0xde67c0), the live
// mode panel's wants and fears (docs/subsystems/ui-game.md, "Motives, wants and rewards panels").
//
// A scenario runs on an object the original's constructor made, on ours, and on ours with the image's tables and the hook
// rows in them (tests/ui_vacation_dialogs_fx.h); functions that are no slots are the original's code or what their hook row
// installs. Only calls with an effect are logged: a getter's answer shows in what is done with it. The thumbnails are fakes,
// but in TSPanelWants_Attach; the constructor of the want's popup, a class not written yet, is a stand-in.
//
// Narrowings:
//   - 0x662950: the head of the message set (+0x1c, made at 0x662990) and the locked slots' proxy (+0x104, made at 0x662a30)
//     are blocks of their own on each side; the ids and the slots in them are compared instead.
// Not compared:
//   - 0x662e83: a locked slot whose thumbnail is missing: the original calls it all the same (0x662f06). Only slots with a
//     thumbnail are ever locked.
#include "ui_winproc_panel_wants_fx.h"

#include "ui/cTSWinProcPanelWantsAndFears.h"
#include "ui/cTSWinProcWantInfoPopup.h"

#include <cstdint>
#include <memory>
#include <new>
#include <string>
#include <vector>

using namespace ucpfx;
using Panel = cTSWinProcPanelWantsAndFears;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcPanelWantsAndFears+0", Panel::kOriginalVTable, &Panel::OwnVTable},
    {"cTSWinProcPanelWantsAndFears+8", Panel::kOriginalFaceVTable, &Panel::OwnFaceVTable},
    {"cTSWinProcPanelWantsAndFears+20", Panel::kOriginalWantsVTable, &Panel::OwnWantsVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const ClassFacts kPanel{0x118, 0x662950, 0x662b72, {{0, 0xde6714, 25}, {8, 0xde677c, 16}, {0x14, 0xde67c0, 9}}};

} // namespace

namespace vacdlg {
template <> const ClassFacts &FactsOf<Panel>() { return kPanel; }
} // namespace vacdlg

namespace {

constexpr uint32_t kFace = 0x14;
constexpr uint32_t kLayoutIds[] = {0x2e9e02ba, 0xce9c9e38, 0xee9c9e55, 0xce9c9f29, 0xce9c9f2d, 0xce9c9f39, 0xce9c9f40};
constexpr int16_t kNeighbor = 12;

struct FakeThumbnail : Obj {
    Obj *want = nullptr;
    bool isSelected = false;
    explicit FakeThumbnail(const std::string &label) : Obj(label)
    {
        On<3, 1>([this](const uint32_t *a) {
            return Log(name + ".SetNeighbor(" + N(static_cast<int16_t>(a[0])) + ")"), 0u;
        });
        On<4, 4>([this](const uint32_t *a) {
            want = reinterpret_cast<Obj *>(a[0]);
            Log(name + ".SetWant(" + NameOf(a[0]) + "," + N(a[1] & 0xff) + "," + N(a[2] & 0xff) + "," + N(a[3] & 0xff) + ")");
            return 0u;
        });
        GetObj<5>(want);
        On<6, 1>([this](const uint32_t *a) {
            Log(name + ".SetLocked(" + N(a[0] & 0xff) + ")");
            if (want) static_cast<FakeWant *>(want)->isLocked = (a[0] & 0xff) != 0;
            return 0u;
        });
        On<7, 1>([this](const uint32_t *a) {
            isSelected = (a[0] & 0xff) != 0;
            return Log(name + ".SetSelected(" + N(isSelected) + ")"), 0u;
        });
        On<8, 0>([this](const uint32_t *) { return 0xabcdef00u | (isSelected ? 1u : 0u); }); // only al
    }
};

// One of the panel's seven layouts; it has places for the first two wants and the first fear only.
struct LayoutWindow {
    Win window, wants, wantsBesides, fears, fearsBesides, uncovered, anchorD000, anchorE00F, firstWant, secondWant, firstFear;
    LayoutWindow(PanelsWorld &world, const std::string &label, uint32_t id)
        : window(label, id), wants(label + ".wants", 0xe000), wantsBesides(label + ".wantsBesides", 0xe001),
          fears(label + ".fears", 0xf000), fearsBesides(label + ".fearsBesides", 0xf001),
          uncovered(label + ".uncovered", 0xc000), anchorD000(label + ".anchorD000", 0xd000),
          anchorE00F(label + ".anchorE00F", 0xe00f), firstWant(label + ".firstWant", 0xa001),
          secondWant(label + ".secondWant", 0xa002), firstFear(label + ".firstFear", 0xb001)
    {
        for (Win *part : {&window, &wants, &wantsBesides, &fears, &fearsBesides, &uncovered, &anchorD000, &anchorE00F,
                          &firstWant, &secondWant, &firstFear})
            world.Shown(*part);
        for (Win *slot : {&firstWant, &secondWant, &firstFear}) {
            world.watched.push_back(&slot->gen);
            slot->gen.On<3, 0>([slot](const uint32_t *) { return U(slot); });
            slot->On<122, 2>([slot](const uint32_t *a) {
                return Log(slot->name + ".SetDelays(" + N(static_cast<int32_t>(a[0])) + "," + N(static_cast<int32_t>(a[1])) + ")"), 0u;
            });
        }
        secondWant.flags |= 0x20;
        for (Win *group : {&wants, &fears}) {
            group->On<37, 3>([group](const uint32_t *a) {
                Log(group->name + ".VisitChildren(" + X(a[0]) + ")");
                const auto visitor = reinterpret_cast<bool(__cdecl *)(void *, uint32_t, void *, void *)>(a[1]);
                for (Obj *child : group->children)
                    if (!visitor(group, child->win->id, child, reinterpret_cast<void *>(a[2]))) Log("stopped");
                return 1u;
            });
        }
        anchorD000.screen[0] = 5, anchorE00F.screen[0] = 7;
        wants.children = {&firstWant, &secondWant};
        fears.children = {&firstFear};
        uncovered.children = {&anchorD000};
        window.children = {&wants, &wantsBesides, &fears, &fearsBesides, &uncovered, &anchorE00F};
    }
};

// What the simulator's lists look like to their readers.
struct List {
    std::vector<Obj *> wants;
    Obj **words[3];
    void *View()
    {
        words[0] = wants.data(), words[1] = words[2] = wants.data() + wants.size();
        return words;
    }
};

struct WantsWorld : PanelsWorld {
    std::vector<std::unique_ptr<LayoutWindow>> layouts;
    Animation wantsPicture{*this, "wantsPicture", 0x6eb70ac7, 700}, fifthPicture{*this, "fifthPicture", 0x6eb70ac9, 1},
        sixthPicture{*this, "sixthPicture", 0x6eb70ac8, 2}, fearsPicture{*this, "fearsPicture", 0x6eb70aca, 900},
        seventhPicture{*this, "seventhPicture", 0x6eb70ac6, 3};
    std::vector<std::unique_ptr<FakeWant>> wants;
    Obj simulatorOfWants{"wants"}, popup{"popup"}, stranger{"stranger"};
    Obj *service = &simulatorOfWants;
    List wantList, fearList;
    int32_t wantCount = 4, fearCount = 3, lockLimit = 1;
    bool popupLoads = true, windowTakesProc = true;

    explicit WantsWorld(difftest::Context &ctx) : PanelsWorld(ctx)
    {
        for (uint32_t i = 0; i < 7; ++i) {
            layouts.push_back(std::make_unique<LayoutWindow>(*this, "layout" + N(static_cast<int32_t>(i)), kLayoutIds[i]));
            window.children.push_back(&layouts.back()->window);
        }
        for (Animation *animation : Pictures()) window.children.push_back(animation);
        for (int i = 0; i < 12; ++i) {
            wants.push_back(std::make_unique<FakeWant>("want" + N(i)));
            watched.push_back(wants.back().get());
        }
        wantList.wants = {&*wants[0], &*wants[1], nullptr, &*wants[3]};
        fearList.wants = {&*wants[8], &*wants[9]};

        globals.GetObj<4>(service);
        simulatorOfWants.On<17, 3>([this](const uint32_t *a) {
            if (a[0] != static_cast<uint32_t>(kNeighbor)) return Log("Counts of " + N(static_cast<int32_t>(a[0]))), 0u;
            Put(a[1], reinterpret_cast<void *>(wantCount));
            Put(a[2], reinterpret_cast<void *>(fearCount));
            return 1u;
        });
        simulatorOfWants.On<19, 2>([this](const uint32_t *a) {
            if (static_cast<int16_t>(a[0]) != kNeighbor) return Log("Value48 of " + N(static_cast<int16_t>(a[0]))), 0u;
            Put(a[1], reinterpret_cast<void *>(lockLimit));
            return 1u;
        });
        simulatorOfWants.On<21, 1>([this](const uint32_t *a) {
            return static_cast<int16_t>(a[0]) == kNeighbor ? U(wantList.View()) : 0u;
        });
        simulatorOfWants.On<22, 1>([this](const uint32_t *a) {
            return static_cast<int16_t>(a[0]) == kNeighbor ? U(fearList.View()) : 0u;
        });

        popup.On<3, 0>([this](const uint32_t *) { return Log("popup.LoadWindow"), popupLoads ? 1u : 0xabcdef00u; });
        popup.On<4, 0>([](const uint32_t *) { return Log("popup.DestroyWindow"), 0u; });
        popup.On<5, 0>([](const uint32_t *) { return Log("popup.Hide"), 0u; });
        popup.On<6, 0>([](const uint32_t *) { return Log("popup.Show"), 0u; });
        popup.On<8, 3>([](const uint32_t *a) {
            Log("popup.SetAnchorPosition(" + N(static_cast<int32_t>(a[0])) + "," + N(static_cast<int32_t>(a[1])) + "," +
                N(static_cast<int32_t>(a[2])) + ")");
            return 0u;
        });
        popup.On<9, 1>([](const uint32_t *a) { return Log("popup.SetParentWindow(" + NameOf(a[0]) + ")"), 0u; });
        popup.On<10, 1>([](const uint32_t *a) {
            const auto *const area = reinterpret_cast<const int32_t *>(a[0]);
            Log("popup.SetAvoidRect(" + N(area[0]) + "," + N(area[1]) + "," + N(area[2]) + "," + N(area[3]) + ")");
            return 0u;
        });
        watched.push_back(&stranger);
        sWorld = this;
    }
    ~WantsWorld() { sWorld = nullptr; }
    std::vector<Animation *> Pictures()
    {
        return {&wantsPicture, &fifthPicture, &sixthPicture, &fearsPicture, &seventhPicture};
    }
    void Remove(Win &from, const Obj *child) { std::erase(from.children, child); }
    static inline WantsWorld *sWorld = nullptr;
};

// The popup's object: its cITSWinProcWantInfoPopup face at +0x90, in the block the panel allocates for it.
struct PopupFace {
    void **table;
    int refs;

    static void *__fastcall Construct(uint8_t *block, void *, uint32_t script)
    {
        static void *const sTable[] = {
            nullptr,
            reinterpret_cast<void *>(&AddRef),
            reinterpret_cast<void *>(&Release),
            reinterpret_cast<void *>(&GetPopup),
            reinterpret_cast<void *>(&SetWant),
            reinterpret_cast<void *>(&Slot5),
            reinterpret_cast<void *>(&Slot6),
        };
        Log("new popup " + X(script));
        std::memset(block, 0, 0xc0);
        ::new (block + 0x90) PopupFace{const_cast<void **>(sTable), 0};
        return block;
    }
    static uint32_t __fastcall AddRef(PopupFace *self) { return static_cast<uint32_t>(++self->refs); }
    static uint32_t __fastcall Release(PopupFace *self)
    {
        if (--self->refs > 0) return static_cast<uint32_t>(self->refs);
        Log("popup deleted");
        ::operator delete(reinterpret_cast<uint8_t *>(self) - 0x90);
        return 0;
    }
    static void *__fastcall GetPopup(PopupFace *) { return &WantsWorld::sWorld->popup; }
    static void __fastcall SetWant(PopupFace *, void *, uint32_t want) { Log("popup.SetWant(" + NameOf(want) + ")"); }
    static void __fastcall Slot5(PopupFace *, void *, uint32_t on) { Log("popup.Slot5(" + N(on & 0xff) + ")"); }
    static void __fastcall Slot6(PopupFace *, void *, uint32_t on) { Log("popup.Slot6(" + N(on & 0xff) + ")"); }
};

struct WantsStands {
    Stands stands;
    shape::StandIn popup{0x662a86, &cTSWinProcWantInfoPopup_Constructor, &PopupFace::Construct};
};

using Calls = PanelCalls<Panel, WantsWorld>;
using Tweak = std::function<void(WantsWorld &)>;
const Tweak kAsItIs = [](WantsWorld &) {};

template <class Scenario>
void CompareWants(difftest::Context &ctx, const std::string &what, const std::string &expected, const Tweak &tweak,
                  Scenario scenario)
{
    ComparePanel<Panel, WantsWorld>(ctx, what, expected, tweak, scenario);
}

std::string SlotsText(const Panel::Slots &slots)
{
    std::string text;
    for (uint32_t slot : slots) text += " " + N(static_cast<int32_t>(slot));
    return text;
}

void LogState(Calls &call)
{
    const Panel &panel = *call.subject.get();
    Log("state " + N(panel.mState) + ", layout " + N(static_cast<int32_t>(panel.mLayout)) + ", shown " +
        N(static_cast<int32_t>(panel.mShownLayout)) + ", counts " + N(static_cast<int32_t>(panel.mWantCount)) + "/" +
        N(static_cast<int32_t>(panel.mFearCount)) + ", limit " + N(static_cast<int32_t>(panel.mLockLimit)) + ", locked" +
        SlotsText(panel.mLockedSlots) + (panel.mPopup ? ", popup" : ""));
}

// The panel as it is once attached, with fakes for all the thumbnails. The third want's and the second fear's are missing.
void FillPanel(Calls &call, uint32_t layout = 0)
{
    static constexpr uint32_t kSizes[][2] = {{4, 3}, {4, 4}, {5, 3}, {5, 4}, {6, 3}, {7, 3}, {6, 4}};
    Panel &panel = *call.subject.get();
    WantsWorld &world = call.world;
    panel.mSecond.Assign(&world.window);
    panel.mNeighborId = kNeighbor;
    panel.mLayout = panel.mShownLayout = layout;
    panel.mWantCount = kSizes[layout][0], panel.mFearCount = kSizes[layout][1];
    panel.mLockLimit = 1;
    for (uint32_t i = 0; i < 7; ++i) {
        for (int kind : {0, 1}) {
            Panel::Thumbnails &thumbnails = kind ? panel.mFears[i] : panel.mWants[i];
            thumbnails.resize(kSizes[i][kind]);
            for (uint32_t k = 0; k < thumbnails.size(); ++k) {
                if (k == (kind ? 1u : 2u)) continue;
                auto &thumbnail = world.Make<FakeThumbnail>((kind ? "fear" : "want") + N(static_cast<int32_t>(i)) + "." +
                                                            N(static_cast<int32_t>(k)) + "th");
                thumbnails[k] = thumbnail.As<cITSWinProcWantThumbnail>();
            }
        }
    }
    cRZAutoRefCount<cITSWinAnimatedBMP> *const slots[] = {&panel.mWantsPicture, &panel.mFifthWantPicture,
                                                          &panel.mSixthWantPicture, &panel.mFearsPicture,
                                                          &panel.mSeventhWantPicture};
    for (size_t i = 0; i < 5; ++i)
        if (Obj *const found = world.window.Find(world.Pictures()[i]->window.id, false)) *slots[i] = found->As<cITSWinAnimatedBMP>();
}

FakeThumbnail &ThumbnailAt(Calls &call, uint32_t slot)
{
    Panel &panel = *call.subject.get();
    auto &thumbnail = slot < 100 ? panel.mWants[panel.mLayout][slot] : panel.mFears[panel.mLayout][slot - 100];
    return *reinterpret_cast<FakeThumbnail *>(thumbnail.Get());
}

// What the service can be missing.
const std::pair<const char *, std::function<void(Calls &)>> kNoService[] = {
    {"no globals", [](Calls &call) { call.world.cells.Set(0x10cc288, nullptr); }},
    {"no simulator", [](Calls &call) { call.world.service = nullptr; }},
    {"nobody", [](Calls &call) { call.subject->mNeighborId = 0; }},
    {"a negative neighbour", [](Calls &call) { call.subject->mNeighborId = -kNeighbor; }},
};

} // namespace

// And the deleting destructor, 0x662e14.
DIFF_TEST(TSPanelWants_Construct, 0x662950)
{
    WantsStands stands;
    CheckConstructor<Panel>(ctx, 0x662950, 0x662b72, {0x1c, 0x104}); // the set's head and the deque's proxy
    CheckDeleting<Panel>(ctx, 5, [](Panel &panel) { panel.mWants[2].resize(3), panel.mLockedSlots.push_back(4); });
    CompareWants(ctx, "message ids", "id 0x8fce6d7b", kAsItIs, [](Calls &call) {
        for (uint32_t id : call.subject->mMessages.mIds) Log("id " + X(id));
        LogState(call);
    });
    CompareWants(ctx, "the destructor lets go", "released", kAsItIs, [](Calls &call) {
        FillPanel(call);
        call.Rva<void>(0x6652be, static_cast<void *>(call.world.wants[0].get()));
        call.subject->mLockedSlots.assign({1u, 2u, 3u});
        gLogReleases = true;
    });
}

DIFF_TEST(TSPanelWants_Create, 0x663523)
{
    WantsStands stands;
    WantsWorld world(ctx);
    for (Route route : {Route::kOriginal, Route::kOurs}) {
        shape::DeleteRecorder deletes;
        auto *const face = static_cast<uint8_t *>(CallFree<void *>(ctx, route, 0x663523));
        ++ctx.cases;
        const vtpair::Side side = route == Route::kOriginal ? vtpair::Side::Original : vtpair::Side::Ours;
        if (!face || !vtpair::IsTableOf(vtpair::WordAt(face, 0), side, 0xde67c0) ||
            !vtpair::IsTableOf(vtpair::WordAt(face - kFace, 0), side, 0xde6714)) {
            ctx.Fail("Create (%s): not a panel's face", RouteName(route));
            continue;
        }
        const uint32_t added = CallSlot<uint32_t>(face, 1);
        deletes.Begin();
        const uint32_t left = CallSlot<uint32_t>(face, 2);
        deletes.End();
        ++ctx.cases;
        if (added != 1 || left != 0 || deletes.Count() == 0 || !deletes.Is(deletes.Count() - 1, face - kFace, 0x118))
            ctx.Fail("Create (%s): %u references, then %u, %zu blocks deleted", RouteName(route), added, left,
                     static_cast<size_t>(deletes.Count()));
        deletes.Release();
    }
}

DIFF_TEST(TSPanelWants_QueryInterface, 0x664653)
{
    WantsStands stands;
    CompareWants(ctx, "interfaces", "+0x14", kAsItIs, [](Calls &call) {
        call.Interfaces({0u, 8u, kFace}, {0x4d8fb504u, 0xcbb39432u, 1u, 0x22e85d8eu, 0x8810u, 0u});
    });
}

// The face at +0x14: 3 GetSubPanel 0x662e77, 4 SetNeighbor 0x664b24, 5 0x664b6a, 6 0x664b92 and 7 0x664bac.
DIFF_TEST(TSPanelWants_Slots, 0x664b92)
{
    WantsStands stands;
    CompareWants(ctx, "the small slots", "popup.Slot6(1)", kAsItIs, [](Calls &call) {
        const auto state = [&call] {
            Log(N(call.subject->mNeighborId) + " " + N(call.subject->mPopupBesidePanel) + " " +
                N(call.subject->mScoreIsEmpty) +
                " " + N(call.subject->mPopupForOuting));
        };
        const auto all = [&] {
            for (bool on : {true, false, true}) {
                for (unsigned slot : {5u, 6u, 7u}) {
                    call.Face<void>(kFace, slot, on);
                    state();
                }
            }
        };
        Log("face +" + X(U(call.Face<void *>(kFace, 3)) - U(call.subject.get())));
        for (int16_t neighbor : {int16_t{7}, int16_t{-1}, int16_t{0}}) {
            call.Face<void>(kFace, 4, neighbor);
            state();
        }
        all();
        FillPanel(call);
        call.Rva<void>(0x6652be, static_cast<void *>(call.world.wants[0].get()));
        all();
    });
}

// And detaching, OnGenMessage6 0x667313.
DIFF_TEST(TSPanelWants_Attach, 0x666a43)
{
    WantsStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"without the first layout", [](WantsWorld &w) { w.Remove(w.window, &w.layouts[0]->window); }},
        {"without slots", [](WantsWorld &w) {
             for (const auto &layout : w.layouts) w.Remove(layout->window, &layout->wants), w.Remove(layout->window, &layout->fears);
         }},
        {"without the pictures", [](WantsWorld &w) { for (Animation *picture : w.Pictures()) w.Remove(w.window, picture); }},
        {"without the thumbnails' script", [](WantsWorld &w) { w.scriptsReport = false; }},
    };
    const auto logThumbnails = [](Calls &call) {
        for (uint32_t i = 0; i < 7; ++i) {
            std::string line = "layout " + N(static_cast<int32_t>(i)) + ":";
            for (const auto &thumbnail : call.subject->mWants[i]) line += thumbnail ? " thumbnail" : " none";
            line += ", fears";
            for (const auto &thumbnail : call.subject->mFears[i]) line += thumbnail ? " thumbnail" : " none";
            Log(line);
        }
        for (const auto *picture : {&call.subject->mWantsPicture, &call.subject->mFifthWantPicture, &call.subject->mSixthWantPicture,
                                    &call.subject->mFearsPicture, &call.subject->mSeventhWantPicture})
            Log("picture " + NameOf(U(picture->Get())));
    };
    for (const auto &[what, tweak] : variants) {
        for (uint32_t layout : {0u, 3u, 6u}) {
            CompareWants(ctx, std::string(what) + ", layout " + N(static_cast<int32_t>(layout)), "attached 1", tweak,
                         [&](Calls &call) {
                call.subject->mLayout = layout;
                call.subject->mState = Panel::kOpenWants;
                Log("attached " + N(call.Attach(&call.world.window)));
                LogState(call);
                logThumbnails(call);
                call.Rva<void>(0x6652be, static_cast<void *>(call.world.wants[0].get()));
                gLogReleases = true;
                Log("detached " + N(call.Detach(&call.world.window)));
                LogState(call);
                logThumbnails(call);
            });
        }
    }
    CompareWants(ctx, "no window", "attached 0", kAsItIs, [&](Calls &call) {
        Log("attached " + N(call.Attach(nullptr)));
        LogState(call);
        logThumbnails(call);
        gLogReleases = true;
        Log("detached " + N(call.Detach(&call.world.window)));
    });
}

DIFF_TEST(TSPanelWants_MakeThumbnail, 0x662fcc)
{
    WantsStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"no script", [](WantsWorld &w) { w.scriptsReport = false; }},
        {"the window does not take it", [](WantsWorld &w) {
             w.layouts[0]->firstWant.gen.On<7, 1>([](const uint32_t *) { return Log("refused"), 0xabcdef00u; });
         }},
    };
    for (const auto &[what, tweak] : variants) {
        CompareWants(ctx, what, "made ", tweak, [](Calls &call) {
            Win &window = call.world.layouts[0]->window;
            for (uint32_t id : {0xa001u, 0xa002u, 0xa003u}) {
                for (uint32_t iid : {0x4d925c60u, 0x22e85d8eu, 0x1234u}) {
                    uint8_t *out = nullptr;
                    const bool made = call.Rva<bool>(0x662fcc, static_cast<void *>(&window), id, iid, &out);
                    Log("made " + N(made) + (out ? " one" : " none"));
                    if (out) Log("references " + N(static_cast<int32_t>(CallSlot<uint32_t>(out, 2))));
                }
            }
            uint8_t *out = nullptr;
            Log("without a window " + N(call.Rva<bool>(0x662fcc, static_cast<void *>(nullptr), 0xa001u, 0x4d925c60u, &out)));
        });
    }
}

DIFF_TEST(TSPanelWants_LayoutTable, 0x6635f8)
{
    WantsStands stands;
    CompareWants(ctx, "layouts", "6: 1 0xce9c9f40 6 4", kAsItIs, [](Calls &call) {
        for (uint32_t wants : {0u, 1u, 3u, 4u, 5u, 6u, 7u, 8u, 0x80000000u, 0xffffffffu})
            for (uint32_t fears : {0u, 2u, 3u, 4u, 5u, 0xffffffffu})
                Log(X(wants) + "/" + X(fears) + " " + N(static_cast<int32_t>(call.Rva<uint32_t>(0x663569, wants, fears))));
        for (uint32_t layout : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 0xffffffffu}) {
            for (int missing : {0, 1, 2, 3, 4}) {
                uint32_t id = 0x11, wants = 0x22, fears = 0x33;
                const bool found = call.Rva<bool>(0x6635f8, layout, missing == 1 || missing == 4 ? nullptr : &id,
                                                  missing == 2 || missing == 4 ? nullptr : &wants,
                                                  missing == 3 || missing == 4 ? nullptr : &fears);
                Log(X(layout).substr(2) + ": " + N(found) + " " + X(id) + " " + N(static_cast<int32_t>(wants)) + " " +
                    N(static_cast<int32_t>(fears)));
            }
            call.subject->mLayout = layout;
            call.subject->mSecond.Assign(nullptr);
            Log("no window: " + NameOf(U(call.Rva<void *>(0x6635ad))));
            call.subject->mSecond.Assign(&call.world.window);
            Log("window " + NameOf(U(call.Rva<void *>(0x6635ad))));
        }
        call.world.window.children.clear();
        call.subject->mLayout = 2;
        Log("not there: " + NameOf(U(call.Rva<void *>(0x6635ad))));
    });
}

DIFF_TEST(TSPanelWants_ShowLayout, 0x665144)
{
    WantsStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"without the slots", [](WantsWorld &w) {
             w.Remove(w.layouts[0]->window, &w.layouts[0]->wants), w.Remove(w.layouts[0]->window, &w.layouts[0]->fears);
         }},
        {"without the rest", [](WantsWorld &w) {
             w.Remove(w.layouts[0]->window, &w.layouts[0]->wantsBesides), w.Remove(w.layouts[0]->window, &w.layouts[0]->fearsBesides);
         }},
    };
    for (const auto &[what, tweak] : variants) {
        CompareWants(ctx, what, "hidden", tweak, [](Calls &call) {
            for (void *window : {static_cast<void *>(&call.world.layouts[0]->window), static_cast<void *>(nullptr)}) {
                for (int flags = 0; flags < 16; ++flags) {
                    Log("shown " + N(flags));
                    call.Rva<void>(0x665144, window, (flags & 1) != 0, (flags & 2) != 0, (flags & 4) != 0, (flags & 8) != 0);
                    if (flags >= 4) continue;
                    Log("hidden " + N(flags));
                    call.Rva<void>(0x66384c, window, (flags & 1) != 0, (flags & 2) != 0);
                }
            }
        });
    }
}

DIFF_TEST(TSPanelWants_Visitors, 0x664acc)
{
    WantsStands stands;
    CompareWants(ctx, "visitors", "SetDelays(77,77)", kAsItIs, [](Calls &call) {
        uint32_t time = 77;
        for (uint32_t rva : {0x664accu, 0x6637f3u, 0x663806u, 0x6650e7u, 0x6650fcu}) {
            for (Win *child : {&call.world.layouts[0]->firstWant, &call.world.layouts[0]->secondWant, static_cast<Win *>(nullptr)}) {
                for (uint32_t *context : {&time, static_cast<uint32_t *>(nullptr)}) {
                    Log(X(rva));
                    const bool goesOn = CallFree<bool>(call.ctx, call.subject.route, rva, static_cast<void *>(&call.world.window),
                                                       5u, static_cast<void *>(child), static_cast<void *>(context));
                    Log("goes on " + N(goesOn));
                }
            }
        }
    });
}

DIFF_TEST(TSPanelWants_Refresh, 0x6656d8)
{
    WantsStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"locked wants", [](WantsWorld &w) { w.wants[1]->isLocked = w.wants[9]->isLocked = w.wants[8]->isLocked = true; }},
        {"no wants", [](WantsWorld &w) { w.wantList.wants.clear(), w.fearList.wants.clear(); }},
        {"more wants than slots", [](WantsWorld &w) {
             w.wantList.wants = {&*w.wants[0], &*w.wants[1], &*w.wants[2], &*w.wants[3], &*w.wants[4], &*w.wants[5], &*w.wants[6],
                                 &*w.wants[7]};
             w.fearList.wants = {&*w.wants[8], &*w.wants[9], &*w.wants[10], &*w.wants[11], &*w.wants[7]};
             for (const auto &want : w.wants) want->isLocked = true;
         }},
    };
    for (const auto &[what, tweak] : variants) {
        for (uint32_t layout : {0u, 3u, 5u}) {
            for (uint32_t limit : {0u, 1u, 2u, 0xffffffffu}) {
                CompareWants(ctx, std::string(what) + ", layout " + N(static_cast<int32_t>(layout)), "SetWant(", tweak, [&](Calls &call) {
                    FillPanel(call, layout);
                    call.subject->mLockLimit = limit;
                    call.subject->mLockedSlots.assign({0u, 101u});
                    for (int flags = 0; flags < 8; ++flags) {
                        call.subject->mState = (flags & 4) ? Panel::kWantsOpening : Panel::kStill;
                        Log("refresh " + N(flags));
                        call.Rva<void>(0x6656d8, (flags & 1) != 0, (flags & 2) != 0);
                        LogState(call);
                    }
                });
            }
        }
    }
    for (const auto &[what, without] : kNoService) {
        CompareWants(ctx, what, "locked 0 101", kAsItIs, [&](Calls &call) {
            FillPanel(call);
            call.subject->mLockedSlots.assign({0u, 101u});
            without(call);
            call.Rva<void>(0x6656d8, true, true);
            LogState(call);
        });
    }
}

DIFF_TEST(TSPanelWants_RefreshSlot, 0x666802)
{
    WantsStands stands;
    const auto refresh = [](Calls &call, uint32_t rva) {
        for (uint32_t index : {0u, 1u, 2u, 3u, 4u, 7u, 0xffffffffu}) {
            Log(X(rva) + " " + X(index));
            call.Rva<void>(rva, index);
            LogState(call);
        }
    };
    // The want in the slot, the one that comes, whether each is locked, and whether the slot is selected.
    for (int flags = 0; flags < 32; ++flags) {
        for (uint32_t limit : {1u, 2u}) {
            CompareWants(ctx, "slots, flags " + N(flags), "SetWant(", [&](WantsWorld &w) {
                w.fearList.wants = {&*w.wants[8], &*w.wants[9], nullptr};
                for (const auto &want : w.wants) want->isLocked = (flags & 1) != 0;
                for (int i : {4, 5}) w.wants[static_cast<size_t>(i)]->isLocked = (flags & 2) != 0;
            }, [&](Calls &call) {
                FillPanel(call, 1);
                call.subject->mLockLimit = limit;
                call.subject->mState = (flags & 16) ? Panel::kWantsOpening : Panel::kStill;
                call.subject->mLockedSlots.assign({102u, 0u, 3u, 100u});
                for (uint32_t slot : {0u, 1u, 3u, 100u, 102u, 103u}) {
                    FakeThumbnail &thumbnail = ThumbnailAt(call, slot);
                    thumbnail.isSelected = (flags & 4) != 0;
                    if (flags & 8) thumbnail.want = call.world.wants[slot < 100 ? 4 : 5].get();
                }
                refresh(call, 0x666802);
                refresh(call, 0x665a41);
            });
        }
    }
    for (const auto &[what, without] : kNoService) {
        CompareWants(ctx, what, "0x665a41 0x7", kAsItIs, [&](Calls &call) {
            FillPanel(call);
            without(call);
            refresh(call, 0x666802);
            refresh(call, 0x665a41);
        });
    }
}

DIFF_TEST(TSPanelWants_ClearOtherLayouts, 0x662f1e)
{
    WantsStands stands;
    for (uint32_t layout : {0u, 4u, 6u, 7u}) {
        CompareWants(ctx, "current " + N(static_cast<int32_t>(layout)), "want1.0th.SetWant(null,0,0,0)", kAsItIs, [&](Calls &call) {
            FillPanel(call);
            call.subject->mLayout = layout;
            call.Rva<void>(0x662f1e);
            LogState(call);
        });
    }
}

DIFF_TEST(TSPanelWants_Locks, 0x6639b6)
{
    WantsStands stands;
    using Slots = Panel::Slots;
    const auto slotsOf = [](Calls &call, FakeWant *want) {
        alignas(Slots) uint8_t memory[sizeof(Slots)];
        auto *const slots = static_cast<Slots *>(call.Rva<void *>(0x6636dc, static_cast<void *>(memory), static_cast<void *>(want)));
        Log("slots of " + NameOf(U(want)) + ":" + SlotsText(*slots));
        slots->~Slots();
    };
    for (uint32_t layout : {0u, 3u}) {
        for (uint32_t limit : {0u, 1u, 2u, 3u, 0xffffffffu}) {
            CompareWants(ctx, "limit " + N(static_cast<int32_t>(limit)), "slots of want0: 0 3 102", kAsItIs, [&](Calls &call) {
                FillPanel(call, layout);
                call.subject->mLockLimit = limit;
                const auto &wants = call.world.wants;
                ThumbnailAt(call, 0).want = ThumbnailAt(call, 3).want = ThumbnailAt(call, 102).want = wants[0].get();
                ThumbnailAt(call, 1).want = wants[1].get();
                ThumbnailAt(call, 100).want = wants[2].get();
                for (int i : {0, 1, 2, 3}) slotsOf(call, wants[static_cast<size_t>(i)].get());
                slotsOf(call, nullptr);
                // lock: 0x6639b6, unlock: 0x66560d
                for (const auto &[rva, want] : std::initializer_list<std::pair<uint32_t, int>>{
                         {0x6639b6, 1}, {0x6639b6, 2}, {0x6639b6, 2}, {0x66560d, 1}, {0x6639b6, 0}, {0x6639b6, 1}, {0x6639b6, 3},
                         {0x66560d, 0}, {0x66560d, 0}, {0x6639b6, -1}, {0x66560d, -1}, {0x66560d, 2}, {0x66560d, 3}}) {
                    Log(X(rva) + " " + N(want));
                    call.Rva<void>(rva, static_cast<void *>(want < 0 ? nullptr : wants[static_cast<size_t>(want)].get()));
                    LogState(call);
                }
            });
        }
    }
    CompareWants(ctx, "lists of slots", "limit 1, locked 7 5 6 8 2", kAsItIs, [&](Calls &call) {
        FillPanel(call);
        const std::initializer_list<Slots> lists = {{5, 6}, {}, {6}, {7, 5}, {1, 2, 3, 4}, {5, 5}, {8, 2, 9}, {6, 3, 5, 7}, {1, 4, 9}};
        for (const Slots &slots : lists) {
            for (uint32_t rva : {0x665c16u, 0x665d21u}) {
                Log(X(rva) + SlotsText(slots));
                call.subject->mLockedSlots.assign({7u, 5u, 6u, 8u, 2u});
                call.Rva<void>(rva, &slots);
                LogState(call);
            }
        }
        call.subject->mLockedSlots.assign({7u, 5u, 6u, 8u, 2u});
        call.Rva<void>(0x665c16, &*lists.begin());
        call.Rva<void>(0x665c16, &*(lists.begin() + 4));
        LogState(call);
        call.subject->mLockedSlots.assign({7u, 5u, 6u, 8u, 2u});
        LogState(call);
    });
    for (uint32_t limit : {0u, 1u, 4u, 9u}) {
        CompareWants(ctx, "over the limit", "limit ", kAsItIs, [&](Calls &call) {
            FillPanel(call);
            call.subject->mLockLimit = limit;
            // Layout 0 has four wants and three fears.
            call.subject->mLockedSlots.assign({4u, 0u, 99u, 103u, 100u, 3u, 1u, 102u});
            call.Rva<void>(0x662e83);
            LogState(call);
        });
    }
}

DIFF_TEST(TSPanelWants_LockLimit, 0x663692)
{
    WantsStands stands;
    CompareWants(ctx, "asked for", "Value48 of 1", [](WantsWorld &w) { w.lockLimit = 3; }, [](Calls &call) {
        call.subject->mNeighborId = kNeighbor;
        Log("limit " + N(call.Rva<int32_t>(0x663692)));
        for (int16_t stranger : {int16_t{kNeighbor + 1}, int16_t{1}}) { // the simulator does not know them
            call.subject->mNeighborId = stranger;
            Log("limit " + N(call.Rva<int32_t>(0x663692)));
        }
    });
    for (const auto &[what, without] : kNoService) {
        CompareWants(ctx, what, "limit 1", [](WantsWorld &w) { w.lockLimit = 3; }, [&](Calls &call) {
            call.subject->mNeighborId = kNeighbor;
            without(call);
            Log("limit " + N(call.Rva<int32_t>(0x663692)));
        });
    }
}

DIFF_TEST(TSPanelWants_Select, 0x6652be)
{
    WantsStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"the popup does not load", [](WantsWorld &w) { w.popupLoads = false; }},
        {"without the layout", [](WantsWorld &w) { w.Remove(w.window, &w.layouts[1]->window); }},
        {"without the anchors", [](WantsWorld &w) {
             w.layouts[1]->uncovered.children.clear(), w.Remove(w.layouts[1]->window, &w.layouts[1]->anchorE00F);
         }},
        {"without the uncovered", [](WantsWorld &w) { w.Remove(w.layouts[1]->window, &w.layouts[1]->uncovered); }},
    };
    for (const auto &[what, tweak] : variants) {
        for (int flags = 0; flags < 8; ++flags) {
            CompareWants(ctx, std::string(what) + ", flags " + N(flags), "SetSelected(1)", tweak, [&](Calls &call) {
                FillPanel(call, 1);
                call.subject->mPopupBesidePanel = (flags & 1) != 0;
                call.subject->mScoreIsEmpty = (flags & 2) != 0;
                call.subject->mPopupForOuting = (flags & 4) != 0;
                ThumbnailAt(call, 0).want = ThumbnailAt(call, 103).want = call.world.wants[0].get();
                ThumbnailAt(call, 1).want = call.world.wants[1].get();
                call.Rva<void>(0x6639ae); // no popup yet
                for (int want : {0, 1, 5}) {
                    Log("select " + N(want));
                    call.Rva<void>(0x6652be, static_cast<void *>(call.world.wants[static_cast<size_t>(want)].get()));
                    LogState(call);
                }
                call.Rva<void>(0x6652be, static_cast<void *>(nullptr));
                call.Rva<void>(0x6639ae);
                call.subject->mSecond.Assign(nullptr);
                call.Rva<void>(0x6652be, static_cast<void *>(call.world.wants[1].get()));
                LogState(call);
            });
        }
    }
}

DIFF_TEST(TSPanelWants_Slot4, 0x6647a6)
{
    WantsStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"more wants", [](WantsWorld &w) { w.wantCount = 6; }},
        {"more fears", [](WantsWorld &w) { w.fearCount = 4; }},
        {"other counts, the same layout", [](WantsWorld &w) { w.wantCount = 3, w.fearCount = 1; }},
        {"no slots, a new limit", [](WantsWorld &w) { w.wantCount = w.fearCount = 0, w.lockLimit = 0; }},
        {"a higher limit", [](WantsWorld &w) { w.lockLimit = 2; }},
        {"without a layout", [](WantsWorld &w) { w.Remove(w.window, &w.layouts[0]->window), w.wantCount = 5; }},
        {"without the pictures", [](WantsWorld &w) { for (Animation *picture : w.Pictures()) w.Remove(w.window, picture); }},
    };
    for (const auto &[what, tweak] : variants) {
        for (uint32_t layout : {0u, 3u, 4u}) {
            CompareWants(ctx, std::string(what) + ", layout " + N(static_cast<int32_t>(layout)), "state 0", [&](WantsWorld &w) {
                w.wants[0]->isLocked = w.wants[1]->isLocked = w.wants[8]->isLocked = true;
                tweak(w);
            }, [&](Calls &call) {
                FillPanel(call, layout);
                call.subject->mLockedSlots.assign({0u, 1u});
                call.subject->mState = Panel::kWantsOpening;
                call.subject->mShownLayout = 5;
                call.Face<void>(8, 4);
                LogState(call);
                call.subject->mSecond.Assign(nullptr);
                call.Face<void>(8, 4);
                LogState(call);
            });
        }
    }
    for (const auto &[what, without] : kNoService) {
        CompareWants(ctx, what, "counts 0/0", kAsItIs, [&](Calls &call) {
            FillPanel(call, 3);
            call.subject->mLockLimit = 2;
            call.subject->mLockedSlots.assign({0u, 101u});
            without(call);
            call.Face<void>(8, 4);
            LogState(call);
        });
        // The limit falls to 1 and nothing else changes.
        CompareWants(ctx, std::string(what) + ", fewer locks", "want0.1th.SetLocked(0)", kAsItIs, [&](Calls &call) {
            FillPanel(call);
            call.subject->mWantCount = call.subject->mFearCount = 0;
            call.subject->mLockLimit = 2;
            call.subject->mLockedSlots.assign({0u, 1u, 100u});
            without(call);
            call.Face<void>(8, 4);
            LogState(call);
        });
    }
}

DIFF_TEST(TSPanelWants_Messages, 0x663113)
{
    WantsStands stands;
    const std::pair<const char *, Tweak> hidden[] = {
        {"shown", kAsItIs},
        {"hidden", [](WantsWorld &w) { w.window.flags = 0; }},
        {"in a hidden window", [](WantsWorld &w) { w.window.parent = &w.layouts[6]->window, w.layouts[6]->window.flags = 0; }},
    };
    for (const auto &[what, tweak] : hidden) {
        CompareWants(ctx, what, "answer ", [&](WantsWorld &w) { tweak(w), w.lockLimit = 2; }, [](Calls &call) {
            Log("without a window " + N(call.Message(&call.world.window, 0x8fce6d62, kNeighbor)));
            FillPanel(call);
            call.Rva<void>(0x6656d8, false, false);
            const auto send = [&call](uint32_t id, uint32_t param1, uint32_t param2 = 0) {
                Log(X(id));
                Log("answer " + N(call.Message(&call.world.window, id, param1, param2)));
                LogState(call);
            };
            for (Obj *object : {static_cast<Obj *>(call.world.wants[1].get()), &call.world.stranger, static_cast<Obj *>(nullptr)})
                for (uint32_t id : {0x2dd55ce1u, 0x4dc314afu, 0x2dd55ce1u, 0x2ea8b9beu}) send(id, U(object));
            for (uint32_t neighbor : {static_cast<uint32_t>(kNeighbor), 0x1000cu, 3u}) {
                send(0x8fce6d62, neighbor);
                send(0x8fce6d68, neighbor, 1);
                send(0x8fce6d6e, neighbor, 0);
                send(0x8fce6d7b, neighbor);
                send(0x8fce6d74, neighbor);
            }
            send(0x8fce6d63, kNeighbor);
        });
    }
    CompareWants(ctx, "a lower limit", "limit 2, locked 3 100", [](WantsWorld &w) { w.lockLimit = 2; }, [](Calls &call) {
        FillPanel(call);
        call.subject->mLockLimit = 9;
        call.subject->mLockedSlots.assign({0u, 1u, 3u, 100u});
        call.Message(&call.world.window, 0x8fce6d7b, kNeighbor);
        LogState(call);
    });
}

DIFF_TEST(TSPanelWants_SlotCountMessage, 0x663113)
{
    WantsStands stands;
    const auto send = [](Calls &call) {
        Log("answer " + N(call.Message(&call.world.window, 0x8fce6d74, static_cast<uint32_t>(int32_t{call.subject->mNeighborId}))));
        LogState(call);
    };
    for (int32_t wants : {0, 3, 4, 5, 6, 7, 8}) {
        for (int32_t fears : {0, 2, 3, 4, 5}) {
            for (uint32_t layout : {0u, 1u, 2u, 6u}) {
                CompareWants(ctx, N(wants) + "/" + N(fears) + " from " + N(static_cast<int32_t>(layout)), "answer 1", [&](WantsWorld &w) {
                    w.wantCount = wants, w.fearCount = fears;
                    if (wants == 7) w.Remove(w.window, &w.layouts[2]->window);
                }, [&](Calls &call) {
                    FillPanel(call, layout);
                    call.subject->mState = Panel::kFearsClosing;
                    call.subject->mShownLayout = 5;
                    send(call);
                    send(call);
                });
            }
        }
    }
    for (const auto &[what, without] : kNoService) {
        CompareWants(ctx, what, "counts 0/0", kAsItIs, [&](Calls &call) {
            FillPanel(call, 3);
            without(call);
            send(call);
        });
        CompareWants(ctx, std::string(what) + ", no slots before either", "state 10", kAsItIs, [&](Calls &call) {
            FillPanel(call);
            call.subject->mWantCount = call.subject->mFearCount = 0;
            call.subject->mState = Panel::kFearsClosing;
            without(call);
            send(call);
        });
    }
}

DIFF_TEST(TSPanelWants_Animate, 0x665de6)
{
    WantsStands stands;
    const auto step = [](Calls &call, bool canClear, bool canOpen) {
        Log("step " + N(canClear) + N(canOpen));
        call.Face<void>(kFace, 8, canClear, canOpen);
        LogState(call);
    };
    // Every step alone: from each state, with each number of slots, and with one of the pictures running or hidden.
    const std::pair<const char *, Tweak> variants[] = {
        {"nothing runs", kAsItIs},
        {"the wants' runs", [](WantsWorld &w) { w.wantsPicture.isRunning = true; }},
        {"the fifth's runs", [](WantsWorld &w) { w.fifthPicture.isRunning = true; }},
        {"the sixth's runs", [](WantsWorld &w) { w.sixthPicture.isRunning = true; }},
        {"the seventh's runs", [](WantsWorld &w) { w.seventhPicture.isRunning = true; }},
        {"the fears' runs", [](WantsWorld &w) { w.fearsPicture.isRunning = true; }},
        {"all run hidden", [](WantsWorld &w) {
             for (Animation *picture : w.Pictures()) picture->isRunning = true, picture->window.flags = 0;
         }},
        {"no pictures", [](WantsWorld &w) { for (Animation *picture : w.Pictures()) w.Remove(w.window, picture); }},
        {"no layout", [](WantsWorld &w) { for (const auto &layout : w.layouts) w.Remove(w.window, &layout->window); }},
        {"no slots", [](WantsWorld &w) {
             for (const auto &layout : w.layouts) w.Remove(layout->window, &layout->wants), w.Remove(layout->window, &layout->fears);
         }},
    };
    for (const auto &[what, tweak] : variants) {
        for (uint32_t state = 0; state <= 11; ++state) {
            for (uint32_t layout : {0u, 3u, 5u, 6u}) {
                CompareWants(ctx, std::string(what) + ", state " + N(static_cast<int32_t>(state)), "state ", tweak, [&](Calls &call) {
                    for (int flags = 0; flags < 4; ++flags) {
                        FillPanel(call, layout);
                        call.subject->mShownLayout = 2;
                        call.subject->mState = static_cast<Panel::State>(state);
                        step(call, (flags & 1) != 0, (flags & 2) != 0);
                        if (state != 1 && state != 4) break;
                    }
                });
            }
        }
    }
    for (uint32_t state : {2u, 3u, 6u, 9u}) {
        CompareWants(ctx, "the layout is shown already", "state ", kAsItIs, [&](Calls &call) {
            FillPanel(call, 3);
            call.subject->mState = static_cast<Panel::State>(state);
            step(call, false, false);
        });
        CompareWants(ctx, "hidden", "state " + N(static_cast<int32_t>(state)), [](WantsWorld &w) { w.window.flags = 0; }, [&](Calls &call) {
            FillPanel(call, 3);
            call.subject->mShownLayout = 2;
            call.subject->mState = static_cast<Panel::State>(state);
            step(call, true, true);
        });
        CompareWants(ctx, "no window", "state ", kAsItIs, [&](Calls &call) {
            FillPanel(call, 3);
            call.subject->mShownLayout = 2;
            call.subject->mSecond.Assign(nullptr);
            call.subject->mState = static_cast<Panel::State>(state);
            step(call, true, true);
        });
    }
    // The whole change, from the message to the end.
    for (const auto &[wants, fears] : {std::pair{5, 3}, std::pair{4, 4}, std::pair{6, 4}}) {
        CompareWants(ctx, "to " + N(wants) + "/" + N(fears), "fearsPicture.win.Hide", [&](WantsWorld &w) {
            w.wantCount = wants, w.fearCount = fears;
        }, [&](Calls &call) {
            FillPanel(call);
            call.Message(&call.world.window, 0x8fce6d74, kNeighbor);
            LogState(call);
            for (int i = 0; i < 9; ++i) step(call, i > 0, i > 2);
        });
    }
}
