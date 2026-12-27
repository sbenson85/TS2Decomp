// Differential tests for cTSWinProcWantThumbnail (0x38 bytes, vtables 0xde6810 and +8 0xde6878), one want or fear in the
// wants and fears panel (docs/subsystems/ui-game.md, "Motives, wants and rewards panels").
//
// A scenario runs on an object the original's constructor made, on ours, and on ours with the image's tables and the hook
// rows in them (tests/ui_vacation_dialogs_fx.h); functions that are no slots are the original's code or what their hook row
// installs. Only calls with an effect are logged: a getter's answer shows in what is done with it.
#include "ui_winproc_panel_wants_fx.h"

#include "gz/cRZKeyboard.h"
#include "ui/cTSWinProcWantThumbnail.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

using namespace ucpfx;
using Thumbnail = cTSWinProcWantThumbnail;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcWantThumbnail+0", Thumbnail::kOriginalVTable, &Thumbnail::OwnVTable},
    {"cTSWinProcWantThumbnail+8", Thumbnail::kOriginalFaceVTable, &Thumbnail::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const ClassFacts kThumbnail{0x38, 0x662af4, 0x662cef, {{0, 0xde6810, 25}, {8, 0xde6878, 9}}};

} // namespace

namespace vacdlg {
template <> const ClassFacts &FactsOf<Thumbnail>() { return kThumbnail; }
} // namespace vacdlg

namespace {

constexpr uint32_t kFace = 8;

struct ThumbnailWorld : PanelsWorld {
    Win thumb{"thumb", 0xa001}, frame{"frame", 0x1000}, wantBack{"wantBack", 0x2000}, fearBack{"fearBack", 0x3000},
        picture{"picture", 0xa000}, level2Mark{"level2Mark", 0xa}, lockMark{"lockMark", 0xd},
        influenceMark{"influenceMark", 0xf};
    Bitmap primary{"primary", 0xb}, secondary{"secondary", 0xc};
    Button button{"button", 0xe};
    Animation fulfilled{*this, "fulfilled", 0x4000}, replaced{*this, "replaced", 0x5000}, newWant{*this, "newWant", 0x6000},
        newFear{*this, "newFear", 0x7000}, rolledWant{*this, "rolledWant", 0x8000}, rolledFear{*this, "rolledFear", 0x9000};
    FakeWant want{"want"}, fear{"fear"}, old{"old"};
    Obj simulatorOfWants{"wants"}, wantDefinition{"wantDefinition"};
    Obj *service = &simulatorOfWants, *thumbnailService = &thumbnails;
    bool cheats = true, controlDown = false, picturesThere = true, isPrebuilt = false;

    explicit ThumbnailWorld(difftest::Context &ctx) : PanelsWorld(ctx)
    {
        for (Win *shown : {&thumb, &frame, &wantBack, &fearBack, &picture, &level2Mark, &lockMark, &influenceMark,
                           &primary.window, &secondary.window, &button.window})
            Shown(*shown);
        for (Obj *control : std::initializer_list<Obj *>{&primary, &secondary, &button, &want, &want.target, &fear, &old})
            watched.push_back(control);
        frame.children = {&wantBack, &fearBack};
        picture.children = {&level2Mark, &primary, &secondary, &lockMark, &button, &influenceMark};
        thumb.children = {&frame, &fulfilled, &replaced, &newWant, &newFear, &rolledWant, &rolledFear, &picture};
        thumb.parent = &window;
        primary.window.width = 41, primary.window.height = 42, secondary.window.width = 21, secondary.window.height = 22;
        LogsMessages(window);
        fear.isFear = true;

        uiServices.GetObj<4>(thumbnailService);
        const auto answers = [this](const std::string &picture_, uint32_t iid, uint32_t out) {
            Log(picture_);
            if (!picturesThere) return Put(out, nullptr), 0xabcdef00u;
            return 0xabcdef00u | Make<Buffer>(picture_, 9u, 9u).Query(iid, out);
        };
        thumbnails.On<10, 7>([answers](const uint32_t *a) {
            return answers("portrait(" + NameOf(a[0]) + "," + N(a[1]) + "," + N(a[2]) + "," + N(a[5] & 0xff) + "," +
                           N(a[6] & 0xff) + ")", a[3], a[4]);
        });
        thumbnails.On<29, 8>([this, answers](const uint32_t *a) {
            *reinterpret_cast<uint8_t *>(a[0]) = isPrebuilt ? 1 : 0;
            return answers("object(" + NameOf(a[1]) + "," + N(a[2]) + "," + N(a[3]) + "," + N(a[6] & 0xff) + "," +
                           N(static_cast<int32_t>(a[7])) + ")", a[4], a[5]);
        });
        thumbnails.On<59, 6>([answers](const uint32_t *a) {
            const auto *const key = reinterpret_cast<const uint32_t *>(a[0]);
            return answers("icon(" + X(key[0]) + "/" + X(key[1]) + "/" + X(key[2]) + "/" + X(key[3]) + "," + N(a[1]) + "," +
                           N(a[2]) + "," + N(a[5] & 0xff) + ")", a[3], a[4]);
        });

        globals.GetObj<4>(service);
        globals.On<31, 0>([this](const uint32_t *) { return 0xabcdef00u | (cheats ? 1u : 0u); });
        simulatorOfWants.On<23, 1>([this](const uint32_t *a) { return a[0] == want.guid ? U(&wantDefinition) : 0u; });
        wantDefinition.On<15, 0>([this](const uint32_t *) { return U(&want.simArray); });
        simulatorOfWants.On<32, 2>([](const uint32_t *a) {
            Log("wants.RecordWant(" + N(static_cast<int32_t>(a[0])) + "," + NameOf(a[1]) + ")");
            return 1u;
        });
        sWorld = this;
    }
    ~ThumbnailWorld() { sWorld = nullptr; }
    void Remove(Win &from, const Obj *child) { std::erase(from.children, child); }
    static inline ThumbnailWorld *sWorld = nullptr;
};

bool __cdecl StandAsyncKeyDown(uint32_t key)
{
    if (key != 0x11) std::abort(); // only control is asked for
    return ThumbnailWorld::sWorld->controlDown;
}

struct ThumbnailStands {
    Stands stands;
    shape::StandIn keyboard{0x9d0006, &cRZKeyboard::AsyncKeyDown, &StandAsyncKeyDown};
};

using Calls = PanelCalls<Thumbnail, ThumbnailWorld>;
using Tweak = std::function<void(ThumbnailWorld &)>;
const Tweak kAsItIs = [](ThumbnailWorld &) {};

template <class Scenario>
void CompareThumbnail(difftest::Context &ctx, const std::string &what, const std::string &expected, const Tweak &tweak,
                      Scenario scenario)
{
    ComparePanel<Thumbnail, ThumbnailWorld>(ctx, what, expected, tweak, scenario);
}

void SetWant(Calls &call, FakeWant *want, bool isReplaced, bool isRolled, bool show)
{
    call.Face<void>(kFace, 4, static_cast<void *>(want), isReplaced, isRolled, show);
}

void LogState(Calls &call)
{
    const Thumbnail &thumbnail = *call.subject.get();
    std::string line = "selected " + N(thumbnail.mIsSelected) + ", neighbour " + N(thumbnail.mNeighborId) + ", want " +
                       NameOf(U(thumbnail.mWant.Get())) + ", parts";
    for (const cIGZWin *part : {thumbnail.mWindow.Get(), thumbnail.mFrame.Get(), thumbnail.mPicture.Get()})
        line += " " + NameOf(U(part));
    for (const auto *animation : {&thumbnail.mRolledWant, &thumbnail.mRolledFear, &thumbnail.mFulfilled, &thumbnail.mReplaced,
                                  &thumbnail.mNewWant, &thumbnail.mNewFear})
        line += " " + NameOf(U(animation->Get()));
    Log(line);
}

// What can be missing from the thumbnail's window.
const std::pair<const char *, Tweak> kMissing[] = {
    {"all there", kAsItIs},
    {"no picture", [](ThumbnailWorld &w) { w.Remove(w.thumb, &w.picture); }},
    {"no frame", [](ThumbnailWorld &w) { w.Remove(w.thumb, &w.frame); }},
    {"no rolling", [](ThumbnailWorld &w) { w.Remove(w.thumb, &w.rolledWant), w.Remove(w.thumb, &w.rolledFear); }},
    {"no going", [](ThumbnailWorld &w) { w.Remove(w.thumb, &w.fulfilled), w.Remove(w.thumb, &w.replaced); }},
    {"no coming", [](ThumbnailWorld &w) { w.Remove(w.thumb, &w.newWant), w.Remove(w.thumb, &w.newFear); }},
};

} // namespace

// And the deleting destructor, 0x662e58.
DIFF_TEST(TSWantThumbnail_Construct, 0x662af4)
{
    ThumbnailStands stands;
    CheckConstructor<Thumbnail>(ctx, 0x662af4, 0x662cef, {});
    CheckDeleting<Thumbnail>(ctx, 5);
    CompareThumbnail(ctx, "the destructor lets go", "released", kAsItIs, [](Calls &call) {
        call.Attach(&call.world.thumb);
        SetWant(call, &call.world.want, false, false, true);
        gLogReleases = true;
    });
}

DIFF_TEST(TSWantThumbnail_QueryInterface, 0x6646f3)
{
    ThumbnailStands stands;
    CompareThumbnail(ctx, "interfaces", "+0x8", kAsItIs, [](Calls &call) {
        call.Interfaces({0u, kFace}, {0x4d925c60u, 1u, 0x22e85d8eu, 0x8810u, 0u});
    });
}

// And detaching, OnGenMessage6 0x6673b3.
DIFF_TEST(TSWantThumbnail_Attach, 0x666ff5)
{
    ThumbnailStands stands;
    for (const auto &[what, tweak] : kMissing) {
        CompareThumbnail(ctx, what, "attached 1", tweak, [](Calls &call) {
            Log("attached " + N(call.Attach(&call.world.thumb)));
            LogState(call);
            SetWant(call, &call.world.want, false, false, true);
            gLogReleases = true;
            Log("detached " + N(call.Detach(&call.world.thumb)));
            LogState(call);
        });
    }
    CompareThumbnail(ctx, "no window", "attached 0", kAsItIs, [](Calls &call) {
        Log("attached " + N(call.Attach(nullptr)));
        LogState(call);
    });
}

DIFF_TEST(TSWantThumbnail_SetWant, 0x664bb9)
{
    ThumbnailStands stands;
    for (const auto &[what, tweak] : kMissing) {
        for (int next : {0, 1, 2, 3, 4}) {
            for (int before : {0, 1, 2}) {
                CompareThumbnail(ctx, std::string(what) + ", next " + N(next) + ", before " + N(before), "want ",
                                 [&](ThumbnailWorld &w) {
                    tweak(w);
                    w.want.isLocked = next == 2, w.fear.isLocked = next == 4;
                    w.old.isFulfilled = before == 2;
                }, [&](Calls &call) {
                    call.Attach(&call.world.thumb);
                    FakeWant *const want = next == 0 ? nullptr : next <= 2 ? &call.world.want : &call.world.fear;
                    for (int flags = 0; flags < 8; ++flags) {
                        SetWant(call, before ? &call.world.old : nullptr, false, false, true);
                        call.Face<void>(kFace, 7, true);
                        Log("flags " + N(flags));
                        SetWant(call, want, (flags & 1) != 0, (flags & 2) != 0, (flags & 4) != 0);
                        LogState(call);
                    }
                });
            }
        }
    }
    CompareThumbnail(ctx, "no window", "want null", kAsItIs, [](Calls &call) {
        SetWant(call, &call.world.want, true, true, true);
        LogState(call);
    });
}

DIFF_TEST(TSWantThumbnail_ShowPicture, 0x664cf7)
{
    ThumbnailStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"its own icon", kAsItIs},
        {"an object", [](ThumbnailWorld &w) { w.want.targetObj = &w.want.target; }},
        {"an object with its shipped picture", [](ThumbnailWorld &w) {
             w.want.targetObj = &w.want.target, w.isPrebuilt = true;
         }},
        {"a Sim", [](ThumbnailWorld &w) { w.want.targetObj = &w.want.target, w.want.isPortal = w.isPrebuilt = true; }},
        {"no icons", [](ThumbnailWorld &w) { w.picturesThere = false; }},
        {"an object without a picture", [](ThumbnailWorld &w) {
             w.want.targetObj = &w.want.target, w.picturesThere = false, w.isPrebuilt = true;
         }},
        {"no thumbnail service", [](ThumbnailWorld &w) { w.thumbnailService = nullptr; }},
        {"level 2", [](ThumbnailWorld &w) { w.want.level = 2; }},
        {"level 3", [](ThumbnailWorld &w) { w.want.level = 3; }},
        {"influence", [](ThumbnailWorld &w) { w.want.influence = 500; }},
        {"negative influence", [](ThumbnailWorld &w) { w.want.influence = static_cast<uint32_t>(-1); }},
        {"locked", [](ThumbnailWorld &w) { w.want.isLocked = true; }},
        {"no button", [](ThumbnailWorld &w) { w.Remove(w.picture, &w.button); }},
        {"no primary icon", [](ThumbnailWorld &w) { w.Remove(w.picture, &w.primary); }},
        {"no secondary icon", [](ThumbnailWorld &w) { w.Remove(w.picture, &w.secondary); }},
        {"no marks", [](ThumbnailWorld &w) {
             w.Remove(w.picture, &w.level2Mark), w.Remove(w.picture, &w.lockMark), w.Remove(w.picture, &w.influenceMark);
         }},
    };
    for (bool shown : {true, false}) {
        for (const auto &[what, tweak] : variants) {
            CompareThumbnail(ctx, what, "thumb.Invalidate", [&](ThumbnailWorld &w) {
                tweak(w);
                if (shown) return;
                for (Win *part : {&w.level2Mark, &w.lockMark, &w.influenceMark, &w.button.window}) part->flags = 0;
            }, [](Calls &call) {
                call.Attach(&call.world.thumb);
                call.Rva<void>(0x664cf7, static_cast<void *>(&call.world.want));
                call.Rva<void>(0x664cf7, static_cast<void *>(nullptr));
            });
        }
    }
    CompareThumbnail(ctx, "no picture window", "answer", [](ThumbnailWorld &w) { w.Remove(w.thumb, &w.picture); },
                     [](Calls &call) {
        call.Attach(&call.world.thumb);
        call.Rva<void>(0x664cf7, static_cast<void *>(&call.world.want));
        Log("answer");
    });
    CompareThumbnail(ctx, "no window of its own", "picture.Hide", kAsItIs, [](Calls &call) {
        call.subject->mPicture = reinterpret_cast<cIGZWin *>(&call.world.picture);
        call.Rva<void>(0x664cf7, static_cast<void *>(nullptr));
    });
}

// Face +8: 6 SetSelected 0x664b4c, 7 SetLocked and 8 IsSelected, and the parts shown.
DIFF_TEST(TSWantThumbnail_Parts, 0x664aeb)
{
    ThumbnailStands stands;
    for (const auto &[what, tweak] : kMissing) {
        for (bool attached : {true, false}) {
            CompareThumbnail(ctx, std::string(what) + (attached ? "" : ", not attached"), "want.SetLocked(1)",
                             [&](ThumbnailWorld &w) { tweak(w); }, [&](Calls &call) {
                call.Face<void>(kFace, 6, true); // no want yet
                if (attached) call.Attach(&call.world.thumb);
                call.Face<void>(kFace, 3, static_cast<int16_t>(-7));
                call.subject->mWant = reinterpret_cast<cITSWantInstance *>(&call.world.want);
                for (bool on : {true, true, false}) {
                    call.Face<void>(kFace, 6, on);
                    call.Face<void>(kFace, 7, on);
                    Log("selected " + N(call.Face<bool>(kFace, 8)) + ", want " + NameOf(U(call.Face<void *>(kFace, 5))));
                    LogState(call);
                }
                for (uint32_t shown : {0u, 1u, 1u, 0u}) call.Rva<void>(0x663507, shown);
                call.Rva<void>(0x664796);
                call.Rva<void>(0x665553);
            });
        }
    }
}

DIFF_TEST(TSWantThumbnail_Messages, 0x663462)
{
    ThumbnailStands stands;
    const std::pair<const char *, Tweak> hidden[] = {
        {"", kAsItIs},
        {", hidden", [](ThumbnailWorld &w) { w.thumb.flags = 0; }},
        {", in a hidden window", [](ThumbnailWorld &w) { w.window.flags = 0; }},
    };
    for (const auto &[what, tweak] : kMissing) {
        for (const auto &[other, more] : hidden) {
            for (bool isFear : {false, true}) {
                CompareThumbnail(ctx, std::string(what) + other + (isFear ? ", fear" : ", want"), "answer ",
                                 [&](ThumbnailWorld &w) { tweak(w), more(w); }, [&](Calls &call) {
                    call.Attach(&call.world.thumb);
                    call.subject->mWant = reinterpret_cast<cITSWantInstance *>(isFear ? &call.world.fear : &call.world.want);
                    for (uint32_t child : {0x4000u, 0x5000u, 0x6000u, 0x7000u, 0x8000u, 0x9000u, 0xa000u, 0x3000u}) {
                        Log(X(child));
                        Log("answer " + N(call.Message(&call.world.thumb, 0xad9ddd08, child)));
                    }
                    Log("answer to another " + N(call.Message(&call.world.thumb, 0xad9ddd09, 0x4000)));
                });
            }
        }
    }
}

DIFF_TEST(TSWantThumbnail_Button, 0x667162)
{
    ThumbnailStands stands;
    const auto subject = [](ThumbnailWorld &w, int32_t value) {
        w.controlDown = true;
        w.want.param.value = static_cast<uint32_t>(value);
        w.AddNeighbor(33, 1, "a", "b");
    };
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"locked", [](ThumbnailWorld &w) { w.want.isLocked = true; }},
        {"no parent", [](ThumbnailWorld &w) { w.thumb.parent = nullptr; }},
        {"locked without a parent", [](ThumbnailWorld &w) { w.thumb.parent = nullptr, w.want.isLocked = true; }},
        {"control", [](ThumbnailWorld &w) { w.controlDown = true; }},
        {"control without the cheats", [](ThumbnailWorld &w) { w.controlDown = true, w.cheats = false; }},
        {"control without the simulator", [](ThumbnailWorld &w) { w.controlDown = true, w.service = nullptr; }},
        {"control, about a Sim", [&](ThumbnailWorld &w) { subject(w, 0x50021), w.want.simArray.mString = "sims"; }},
        {"control, about a Sim that is not there", [&](ThumbnailWorld &w) { subject(w, 34), w.want.simArray.mString = "s"; }},
        {"control, about nobody", [&](ThumbnailWorld &w) { subject(w, 33); }},
    };
    for (const auto &[what, tweak] : variants) {
        for (int16_t neighbor : {int16_t{5}, int16_t{0}, int16_t{-3}, int16_t{1}}) {
            CompareThumbnail(ctx, std::string(what) + ", neighbour " + N(neighbor), "answer 1", tweak, [&](Calls &call) {
                const auto press = [&] {
                    for (uint32_t command : {0x287259f6u, 0x287259f0u, 0x287259f1u}) {
                        WindowMessage message{};
                        message.param1 = static_cast<int32_t>(command);
                        message.param2 = 0xe;
                        Log("answer " + N(call.Slot<bool>(13, static_cast<void *>(&call.world.thumb), &message)));
                    }
                };
                call.Attach(&call.world.thumb);
                call.Face<void>(kFace, 3, neighbor);
                press(); // no want
                call.subject->mWant = reinterpret_cast<cITSWantInstance *>(&call.world.want);
                press();
                call.subject->mWindow = nullptr;
                press();
            });
        }
    }
}
