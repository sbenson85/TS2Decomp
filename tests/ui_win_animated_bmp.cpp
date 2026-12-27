// Differential tests for cTSWinAnimatedBMP (0x1e8 bytes, vtables 0xde32cc, +0xf8 0xde3584, +0x11c 0xde35b8), the bitmap
// window that plays its image as an animation. docs/subsystems/ui-game.md, "The animated bitmap window".
//
// Each scenario runs on an object the original built and on ours, each called through its own vtables; the logs hold every
// call with an effect and, after each step, all the window holds. The clock, the sounds and the parents are fakes; the window
// itself, its properties and its string values are real.
//
// Narrowings:
//   - 0x62948c leaves the sound player (+0x158) unset until 0x629a3a writes it, ours clears it: it is compared once the
//     parameters are read.
//   - 0x629970 divides by the frame time (0x629de8), 0x629686 by the frame time (0x62976c), by the number of steps (0x629788)
//     and by one less than that (0x6297ac): rates of more than 1000 frames a second, and fewer than two steps set after the
//     parameters were read, are not tried. The game's scripts have neither, and the original faults on them.
//
// fakes: cIGZBuffer, cIGZWin, cIGZSndSys
#include "ui_winproc_neighborhood_fx.h"

#include "fuzz_helpers.h"
#include "rz/cRZVariant.h"
#include "ui/cTSWinAnimatedBMP.h"
#include "vt_pairs.h"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <random>
#include <string>
#include <vector>

namespace vacdlg {
inline const ClassFacts kAnimatedBMP{0x1e8,
                                     0x62948c,
                                     0x62958f,
                                     {{0, cTSWinAnimatedBMP::kOriginalVTable, 173},
                                      {0xf8, cTSWinAnimatedBMP::kOriginalBitmapVTable, 12},
                                      {0x11c, cTSWinAnimatedBMP::kOriginalAnimationVTable, 25}}};
template <> inline const ClassFacts &FactsOf<cTSWinAnimatedBMP>() { return kAnimatedBMP; }
} // namespace vacdlg

using namespace hoodfx;

namespace {

using Animated = cTSWinAnimatedBMP;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinAnimatedBMP+0", Animated::kOriginalVTable, &Animated::OwnVTable},
    {"cTSWinAnimatedBMP+f8", Animated::kOriginalBitmapVTable, &Animated::OwnBitmapVTable},
    {"cTSWinAnimatedBMP+11c", Animated::kOriginalAnimationVTable, &Animated::OwnAnimationVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kBitmapFace = 0xf8, kFace = 0x11c;
constexpr uint32_t kSlotActivate = 4, kSlotTeardown = 5, kSlotTick = 164, kSlotDelete = 170;
enum FaceSlot : unsigned {
    kGetWindow = 3,
    kGetBitmapFace,
    kSetFaceFlag,
    kIsFaceFlagSet,
    kSetMode,
    kSetFPS,
    kSetDuration,
    kSetDelayMs,
    kSetFirstFrameHold,
    kSetLastFrameHold,
    kSetStartFrameOffset,
    kSetLoopCount,
    kSetFrameCount,
    kStart,
    kStop,
    kSetStartSound,
    kSetAnimationSound,
    kSetEndSound,
    kIsRunning,
    kGetCurrentFrame,
    kGetFrameCount,
    kGetAnimationDuration,
};
constexpr uint32_t kTableWindow = 0x8d9df6d4;

// ---- the world -------------------------------------------------------------------------------------------------------

struct AnimationWorld;
AnimationWorld *gAnimation = nullptr;

struct AnimationWorld : HoodWorld {
    Buffer image{"image", 400, 30};
    Obj sounds{"sounds"};
    Win owner{"owner", 0x70}, parent{"parent", 0x71}, grandparent{"grandparent", 0x72}, sibling{"sibling", 0x73},
        table{"table", kTableWindow};
    bool haveSounds = true, tableLoads = true;
    uint32_t window = 0; // the one under test: it is the player of its animation sound

    explicit AnimationWorld(difftest::Context &ctx) : HoodWorld(ctx)
    {
        difftest::NotCounted quiet;
        gAnimation = this;
        cells.Set(0x10f51ac, &winMgr);
        const auto note = [](const char *what) {
            return [what](const uint32_t *) { return Log("winMgr." + std::string(what)), Bool(true); };
        };
        winMgr.On<18, 1>(note("RegisterWindow"));
        winMgr.On<19, 1>(note("UnregisterWindow"));
        winMgr.On<20, 1>(note("OnWindowRemoved"));
        winMgr.On<25, 0>([](const uint32_t *) { return 0u; });
        winMgr.On<27, 1>(note("AddTimerWindow"));
        winMgr.On<28, 1>(note("RemoveTimerWindow"));
        winMgr.On<37, 0>([](const uint32_t *) { return 0u; });
        winMgr.On<39, 0>([](const uint32_t *) { return 0u; });
        sounds.On<11, 5>([this](const uint32_t *a) {
            const auto id = [this](uint32_t word) { return word == window ? "this window" : X(word); };
            return Log("PostEvent(" + N(a[0]) + "," + id(a[1]) + "," + id(a[2]) + "," + X(a[3]) + "," + X(a[4]) + ")"),
                   Bool(true);
        });
        for (Win *each : {&owner, &parent, &grandparent, &sibling, &table}) Add(*each), each->flags = 1;
        for (Win *each : {&parent, &grandparent})
            each->On<104, 0>([each](const uint32_t *) { return Log(each->name + ".SetNeedsRedraw"), 0u; });
        parent.parent = &grandparent;
        parent.children.push_back(&sibling);
        for (Obj *object : std::initializer_list<Obj *>{&image, &sounds, &winMgr}) watched.push_back(object);
        gLog.clear();
    }
    ~AnimationWorld() { gAnimation = nullptr; }
    void PlaceTable(Win &where)
    {
        difftest::NotCounted quiet;
        where.children.push_back(&table);
    }
    void SetSounds() { cells.Set(0x10f51b4, haveSounds ? &sounds : nullptr); }
};

bool __fastcall StandLoadTable(cTSUIPropertyTable *table, void *, cIGZWin *window)
{
    StandLoadLayout(table, nullptr, window);
    return gAnimation->tableLoads;
}
struct AnimationStands : HoodStands {
    shape::StandIn table{0x744e65, &cTSUIPropertyTable::LoadFromWindow, &StandLoadTable};
};

void LogAnimation(Animated &window)
{
    std::string line = "mode " + N(window.mMode) + ", flags " + X(window.mAnimationFlags) + " " + X(window.mFlags) + " " +
                       X(window.mBitmapFlags) + ", frame " + N(static_cast<int32_t>(window.mShownFrame)) + ", start " +
                       N(static_cast<int32_t>(window.mStartFrameOffset)) + " " + N(static_cast<int32_t>(window.mStartStep)) +
                       (window.mNeedsRedraw ? ", redraws" : "");
    for (uint32_t number : {window.mFrameTime, window.mStepCount, window.mFPS, window.mDuration, window.mDelay, window.mUnread,
                            window.mLoopCount, window.mFirstFrameHold, window.mLastFrameHold, window.mFirstHold,
                            window.mLastHoldStep, window.mFrameCount})
        line += " " + N(static_cast<int32_t>(number));
    line += ", read " + N(window.mParametersRead) + ", delayed " + N(window.mIsDelayed) + ", watch " + N(window.mWatch.mMode) +
            ":" + N(static_cast<int32_t>(window.mWatch.mStart)) + "+" + N(static_cast<int32_t>(window.mWatch.mAccumulated)) +
            ", sounds '" + window.mStartSound.mString + "' '" + window.mAnimationSound.mString + "' '" +
            window.mEndSound.mString + "', part";
    for (int32_t edge : {window.mImageRect.left, window.mImageRect.top, window.mImageRect.right, window.mImageRect.bottom})
        line += " " + N(edge);
    Log(line + ", tag " + X(window.mTag) + (window.mParametersRead && window.mSoundPlayer != &window ? ", another player" : ""));
}

template <class R, class... A> R OnFace(Subject<Animated> &window, unsigned slot, A... a)
{
    return window.CallFace<R>(kFace, slot, a...);
}
void SetImage(Animated &window, AnimationWorld &world)
{
    ++world.image.refs;
    window.mImage = world.image.As<cIGZLegacyImage>();
}
void AsItIs(AnimationWorld &) {}

template <class Build, class Scenario>
void CompareAnimations(difftest::Context &ctx, const std::string &what, const std::string &expected, Build build,
                       Scenario scenario)
{
    CompareSides<Animated, AnimationWorld>(ctx, what, expected, build, [&](Subject<Animated> &window, AnimationWorld &world) {
        world.window = U(window.get());
        world.SetSounds();
        window.Call<bool>(kSlotActivate); // the destructor lets go of the properties of an activated window only
        window->mParent = world.parent.As<ifaces::cIGZWin>();
        window->mUserData = U(&world.owner);
        window->mID = 0x4242;
        scenario(window, world);
        window->mParent = nullptr;
    });
}
bool Holds(const std::string &part)
{
    return std::any_of(gLog.begin(), gLog.end(), [&](const std::string &l) { return l.find(part) != std::string::npos; });
}

// ---- the parameters of a script --------------------------------------------------------------------------------------

struct Parameter {
    uint32_t property; // 0: only the table has it
    const char *key;   // null: only the window has it
    enum Kind { kNumber, kFlag, kSound, kType } kind;
    std::vector<uint32_t> values;
};
const std::vector<Parameter> &Parameters()
{
    static const std::vector<Parameter> list = {
        {0x3004597, "kType", Parameter::kType, {}},
        {0x300f9a4, "kFrameRate", Parameter::kNumber, {0, 1, 10, 24, 30, 60, 1000}},
        {0x300f9a9, "kDuration", Parameter::kNumber, {0, 100, 777, 5000}},
        {0x300f9ac, "kLoopCount", Parameter::kNumber, {0, 1, 2, 5}},
        {0x3004589, "kDelay", Parameter::kNumber, {0, 1, 60, 500}},
        {0x300458d, "kFirstFrameHold", Parameter::kNumber, {0, 30, 100, 333}},
        {0x3004590, "kLastFrameHold", Parameter::kNumber, {0, 30, 100, 333}},
        {0x3004594, "kStartSound", Parameter::kSound, {}},
        {0x3004595, "kAnimationSound", Parameter::kSound, {}},
        {0x3004596, "kEndSound", Parameter::kSound, {}},
        {0x300459a, "kFrameCount", Parameter::kNumber, {0, 1, 2, 3, 8, 20}},
        {0x300459b, "kStartFrameOffset", Parameter::kNumber, {0, 1, 5, 40}},
        {0x300ec32, "kRandomStartFrame", Parameter::kFlag, {}},
        {0x3004593, "kPingPong", Parameter::kFlag, {}},
        {0x3004598, "kHideWhenDone", Parameter::kFlag, {}},
        {0x3004599, "kReversed", Parameter::kFlag, {}}, // the table's is not read
    };
    return list;
}
constexpr const char *kTypes[] = {"kStrip", "kAlphaFade", "KALPHAFADE", "kPixelStrip", "", "kAlphaFades"};
constexpr const char *kSounds[] = {"", "ui_open", "Magic"};

// `count` in 16 of the parameters set, with random values.
template <class Set> void PickParameters(std::mt19937 &rng, uint32_t count, Set set)
{
    for (const Parameter &parameter : Parameters()) {
        const bool isSet = rng() % 16 < count;
        const uint32_t pick = rng();
        if (!isSet) continue;
        switch (parameter.kind) {
        case Parameter::kNumber: set(parameter, parameter.values[pick % parameter.values.size()], std::string()); break;
        case Parameter::kFlag: set(parameter, pick % 4 != 0, std::string()); break;
        case Parameter::kSound: set(parameter, 0, std::string(kSounds[pick % std::size(kSounds)])); break;
        case Parameter::kType: set(parameter, 0, std::string(kTypes[pick % std::size(kTypes)])); break;
        }
    }
}
void SetWindowProperties(Animated &window, std::mt19937 &rng, uint32_t count)
{
    PickParameters(rng, count, [&](const Parameter &parameter, uint32_t number, const std::string &text) {
        cRZAutoRefCount<cRZVariant> value(new cRZVariant);
        if (parameter.kind == Parameter::kNumber) value->SetValUint32(number);
        else if (parameter.kind == Parameter::kFlag) value->SetValBool(number != 0);
        else value->SetValString(cRZString(text.c_str()));
        window.cGZWin::SetProperty(parameter.property, reinterpret_cast<ifaces::cIGZVariant *>(value.Get()));
    });
}
void SetTableProperties(AnimationWorld &world, std::mt19937 &rng, uint32_t count)
{
    PickParameters(rng, count, [&](const Parameter &parameter, uint32_t number, const std::string &text) {
        world.layoutProperties[parameter.key] = parameter.kind == Parameter::kNumber ? std::to_string(number)
                                                : parameter.kind == Parameter::kFlag ? (number ? "true" : "false")
                                                                                     : text;
    });
}

} // namespace

DIFF_TEST(TSWinAnimatedBMP_Lifetime, 0x62963d) // and 0x62948c, 0x62958f, 0x6295f9, 0x629f5e, 0x629958, 0x62962e
{
    AnimationStands stands;
    std::vector<std::string> original;
    for (Route route : {Route::kOriginal, Route::kOurs}) {
        AnimationWorld world(ctx);
        gLog.clear();
        const auto create = route == Route::kOriginal ? ctx.Original<uint8_t *(__cdecl *)()>(0x62963d)
                                                      : reinterpret_cast<uint8_t *(__cdecl *)()>(&Animated::Create);
        for (int way = 0; way < 4; ++way) {
            difftest::AllocationCounter counter;
            uint8_t *const face = create();
            uint8_t *const object = face - kFace;
            auto &window = *reinterpret_cast<Animated *>(object);
            Log(N(static_cast<int32_t>(_msize(object))) + " bytes");
            LogAnimation(window);
            for (uint8_t *from : {object, object + kBitmapFace, face}) {
                for (uint32_t iid : {1u, 0x22ba0121u, 0xc12cea13u, 0x4d9ccdadu, 0x4d9ccdaeu, 0x999u}) {
                    void *out = nullptr;
                    const bool known = CallSlot<bool>(from, 0, iid, &out);
                    Log(X(iid) + (known ? " is at " + N(static_cast<int32_t>(U(out) - U(object))) : " unknown") + ", refs " +
                        N(static_cast<int32_t>(window.mRefCount)));
                }
                Log("without out " + N(CallSlot<bool>(from, 0, 0x4d9ccdadu, static_cast<void **>(nullptr))));
                Log("one more " + N(static_cast<int32_t>(CallSlot<uint32_t>(from, 1))));
                Log("one less " + N(static_cast<int32_t>(CallSlot<uint32_t>(from, 2))));
            }
            Log("window at " + N(static_cast<int32_t>(CallSlot<uint32_t>(face, kGetWindow) - U(object))) + ", bitmap at " +
                N(static_cast<int32_t>(CallSlot<uint32_t>(face, kGetBitmapFace) - U(object))));
            SetImage(window, world);
            window.mStartSound.FromChar("a start sound that is too long for the string itself");
            window.mAnimationSound.FromChar("an animation sound that is too long for the string itself");
            window.mEndSound.FromChar("an end sound that is too long for the string itself");
            if (way & 1) {
                Log("activated " + N(CallSlot<bool>(object, kSlotActivate)) + ", flags " + X(window.mFlags));
                Log("again " + N(CallSlot<bool>(object, kSlotActivate)));
                if (way == 1) Log("torn down " + N(CallSlot<bool>(object, kSlotTeardown)) + ", flags " + X(window.mFlags));
            }
            gLogReleases = true;
            bool freed;
            {
                difftest::FreeRecorder frees;
                if (way < 2) {
                    window.mRefCount = 1;
                    CallSlot<uint32_t>(face, 2);
                } else {
                    const uint32_t flags = way == 2 ? 0u : 1u;
                    Log("deleted " + N(CallSlot<uint8_t *>(object, kSlotDelete, flags) == object));
                }
                frees.Stop();
                freed = frees.Freed(object);
            }
            gLogReleases = false;
            Log(freed ? "freed" : "kept");
            if (!freed) ::operator delete(object);
            const int64_t blocks = counter.Blocks();
            Expect(ctx, 0, static_cast<uint32_t>(blocks), "blocks left, way " + N(way));
        }
        world.LogReferences();
        if (route == Route::kOriginal) original = gLog;
        else SameLogs(ctx, "animated bitmap lifetime", original, gLog);
    }
}

// The setters and getters one by one, with parameters that were not read and without an image to read them for.
DIFF_TEST(TSWinAnimatedBMP_Values, 0x629fe8) // and 0x629fbf, 0x6298ff, 0x62a180, 0x62a1ef, 0x629fdd, 0x62a175, 0x220010
{
    AnimationStands stands;
    CompareAnimations(ctx, "values", "mode 2", AsItIs, [](Subject<Animated> &window, AnimationWorld &) {
        const auto show = [&] { LogAnimation(*window.get()); };
        for (uint32_t mode : {2u, 0u, 1u, 7u, 0u}) {
            OnFace<void>(window, kSetMode, mode);
            show();
            window->mFlags &= ~(cGZWin::kFlagTinted | cGZWin::kFlagBlended);
            window->mBitmapFlags = mode == 1 ? 0x3f : 0;
        }
        for (uint32_t rate : {24u, 0u, 1u, 7u, 1000u, 0xffffffffu, 30u}) OnFace<void>(window, kSetFPS, rate), show();
        for (uint32_t mask : {1u, 6u, 0xffffffffu}) {
            for (uint32_t on : {Junk(true), Junk(false), Junk(true)}) {
                OnFace<void>(window, kSetFaceFlag, mask, on);
                for (uint32_t asked : {1u, 2u, 0x80000004u, 0u}) Log("is set " + N(OnFace<bool>(window, kIsFaceFlagSet, asked)));
                show();
            }
            OnFace<void>(window, kSetFaceFlag, 3u, Junk(false));
        }
        uint32_t value = 100;
        for (unsigned slot : {kSetDuration, kSetDelayMs, kSetFirstFrameHold, kSetLastFrameHold, kSetStartFrameOffset,
                              kSetLoopCount, kSetFrameCount})
            OnFace<void>(window, slot, ++value), show();
        for (unsigned slot : {kSetStartSound, kSetAnimationSound, kSetEndSound}) {
            for (const char *name : {"one", "a longer name than fits", ""}) {
                const std::string text = name + N(static_cast<int32_t>(slot));
                OnFace<void>(window, slot, text.c_str()), show();
            }
        }
        for (unsigned slot : {kGetCurrentFrame, kGetFrameCount, kGetAnimationDuration})
            Log("is " + N(static_cast<int32_t>(OnFace<uint32_t>(window, slot))));
        window->mShownFrame = 77;
        Log("frame " + N(static_cast<int32_t>(OnFace<uint32_t>(window, kGetCurrentFrame))));
        Log("runs " + N(OnFace<bool>(window, kIsRunning)));
        OnFace<void>(window, kStart), show();
        OnFace<void>(window, kStop), show();
        Log("ticked " + N(window.Call<bool>(kSlotTick, 5u))), show();
    });
}

// Whole animations: the parameters from the window, from a table or from both, then started, ticked, changed and stopped.
DIFF_TEST(TSWinAnimatedBMP_Play, 0x629686) // and 0x629970, 0x629923, 0x62a03a, 0x629e6e, 0x62a1fc, 0x62990c
{
    AnimationStands stands;
    uint64_t started = 0, finished = 0, turned = 0, faded = 0, pingPong = 0, hidden = 0, reversed = 0, delayed = 0, unread = 0,
             tables = 0;
    for (uint32_t seed : fuzz::Seeds(700)) {
        std::mt19937 rng(seed);
        const uint32_t onWindow = rng() % 3 ? rng() % 15 : 0, onTable = rng() % 3 ? rng() % 15 : 0;
        const uint32_t tableAt = rng() % 5; // on the parent, its parent, both, nowhere, in a sibling (where it is not looked for)
        const uint32_t next = rng();
        CompareAnimations(ctx, "animation, seed " + std::to_string(seed), "mode ", [&](AnimationWorld &world) {
            std::mt19937 worldRng(next);
            world.haveSounds = worldRng() % 8 != 0;
            world.tableLoads = worldRng() % 8 != 0;
            world.random = static_cast<int>(worldRng() % 0x8000);
            world.image.width = 40 * (1 + worldRng() % 12);
            if (tableAt == 0 || tableAt == 2) world.PlaceTable(world.parent);
            if (tableAt == 1 || tableAt == 2) world.PlaceTable(world.grandparent);
            if (tableAt == 4) world.PlaceTable(world.sibling);
            SetTableProperties(world, worldRng, onTable);
        }, [&](Subject<Animated> &window, AnimationWorld &world) {
            std::mt19937 steps(next + 1);
            const auto show = [&] { LogAnimation(*window.get()); };
            const bool isWide = steps() % 24 != 0;
            window->mArea[2] = isWide ? 40 : 0, window->mArea[3] = 30;
            if (steps() % 24) SetImage(*window.get(), world);
            SetWindowProperties(*window.get(), steps, onWindow);
            if (steps() % 3 == 0) OnFace<void>(window, kSetFaceFlag, 1u << steps() % 4, Junk(true));
            if (steps() % 3 == 0) OnFace<void>(window, kSetFrameCount, steps() % 12);
            if (steps() % 4 == 0) Log("lasts " + N(static_cast<int32_t>(OnFace<uint32_t>(window, kGetAnimationDuration))));
            show();
            OnFace<void>(window, kStart);
            show();
            for (int step = 0; step < 24; ++step) {
                window->mNeedsRedraw = false;
                switch (steps() % 16) {
                case 0: OnFace<void>(window, kStop); break;
                case 1: OnFace<void>(window, kStart); break;
                case 2:
                    OnFace<void>(window, kSetFaceFlag, 1u << steps() % 4, Junk(steps() % 2 != 0));
                    break;
                case 3: { // someone hides it, or its parent
                    const uint32_t which = steps() % 3;
                    if (which == 0) window->mFlags ^= 1;
                    else (which == 1 ? world.parent : world.grandparent).flags ^= 1;
                    break;
                }
                case 4: {
                    const unsigned slot = kSetDuration + steps() % 6;
                    if (steps() % 3 == 0) OnFace<void>(window, slot, steps() % 4 * 40);
                    break;
                }
                case 5: Log("runs " + N(OnFace<bool>(window, kIsRunning)));
                    Log("lasts " + N(static_cast<int32_t>(OnFace<uint32_t>(window, kGetAnimationDuration))));
                    break;
                default: {
                    const uint32_t frameTime = window->mFrameTime;
                    const uint32_t kWaits[] = {0, 1, frameTime - 1, frameTime, frameTime, 2 * frameTime + 1, 7 * frameTime};
                    world.counter += kWaits[steps() % std::size(kWaits)];
                    Log("ticked " + N(window.Call<bool>(kSlotTick, 0x123u)));
                }
                }
                show();
            }
            const auto told = [](uint32_t message) { return Holds("post to owner: " + N(static_cast<int32_t>(message))); };
            started += told(cITSWinAnimatedBMP::kMsgStarted), finished += told(cITSWinAnimatedBMP::kMsgFinished);
            turned += told(cITSWinAnimatedBMP::kMsgNextFrame);
            unread += !window->mParametersRead, tables += Holds("LoadLayout");
            if (window->mFrameCount > 1) {
                faded += window->mMode == 2, pingPong += (window->mAnimationFlags & 2) != 0;
                reversed += (window->mAnimationFlags & 8) != 0, delayed += window->mDelay != 0;
                hidden += (window->mAnimationFlags & 4) != 0;
            }
        });
    }
    // CompareSides runs each seed twice.
    fuzz::RequireOccurred(ctx, "an animation started", started, 400);
    fuzz::RequireOccurred(ctx, "an animation finished", finished, 200);
    fuzz::RequireOccurred(ctx, "an animation turned around", turned, 100);
    fuzz::RequireOccurred(ctx, "an image faded in", faded, 100);
    fuzz::RequireOccurred(ctx, "an animation was a ping-pong one", pingPong, 200);
    fuzz::RequireOccurred(ctx, "an animation hides when it is done", hidden, 200);
    fuzz::RequireOccurred(ctx, "an animation was reversed", reversed, 100);
    fuzz::RequireOccurred(ctx, "an animation had a delay", delayed, 200);
    fuzz::RequireOccurred(ctx, "there was nothing to animate", unread, 40);
    fuzz::RequireOccurred(ctx, "a table was read", tables, 200);
}
