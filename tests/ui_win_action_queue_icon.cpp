// Differential tests for cTSWinActionQueueIcon (0x184 bytes, vtable 0xdff1ac, +0xf8 0xdff464), an icon of the live mode's
// action queue.
//
// The icon is a real cGZWin; what cGZWin does has tests of its own (tests/gz_win*.cpp). Here the slots the icon inherits
// and calls on itself answer from a fake window (IconWorld::icon), on both sides: the object is given a copy of its table
// with those slots replaced. cGZWin's Activate and Teardown, which the overrides call, are stand-ins. The interaction, the
// Sims, the thumbnail service, the timer, the toolbar and the sound system are fakes. The private helpers run through the
// slots that call them, and the private members are compared after each step.
//
// Narrowings:
//   - 0x7ad3c6 leaves the three states, the time, the gap and what the picture shows unset (+0x133..+0x135, +0x170..+0x180;
//     its last store is at 0x7ad592); they are not compared before something sets them.
//   - 0x7ad8bc fills the buffer with a word of the stack (pushed at 0x7ad976) when the buffer has no transparent colour; ours
//     fills it with 0. The colour is not compared then.
//   - 0x7ade06 asks the interaction for its actor twice in a row (0x7ade93, 0x7adeb3), and other functions ask in the same
//     way: how often the interaction and the services are asked, and the references taken meanwhile, are not compared; the
//     references left are.
#include "ui_hud_widgets_fx.h"
#include "ui_inventory_routes.h"
#include "vt_pairs.h"

#include "gz/cGZScriptableControlSet.h"
#include "ui/cTSHoverProxyFilter.h"
#include "ui/cTSWinActionQueueIcon.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <utility>
#include <vector>

using QueueIcon = cTSWinActionQueueIcon;

namespace invfx {

template <> const Facts &FactsFor<QueueIcon>()
{
    static const Facts facts{QueueIcon::kSize, 0x7ad3c6, 0x7ad5a4, false, nullptr,
                             {{0, QueueIcon::kOriginalVTable, 173}, {QueueIcon::kFaceOffset, QueueIcon::kOriginalIconVTable, 13}}};
    return facts;
}

} // namespace invfx

using namespace invfx;
using namespace hudfx;

namespace {
const void *gIcon = nullptr; // the tested icon
Win *gIconWindow = nullptr;  // what it answers as a window
} // namespace

struct cTSWinActionQueueIconTestAccess {
    static std::string SlideText(const cTSCameraSmoothFloat &value)
    {
        return N(value.mSteps) + "/" + std::to_string(value.mMinChange) + "/" + std::to_string(value.mMinChangeSq) + " at " +
               std::to_string(value.mCurrent) + " to " + std::to_string(value.mTarget) + (value.mStarted ? " started" : "");
    }
    static void LogParts(const QueueIcon &icon)
    {
        Log(Names({icon.mInteraction.Get(), icon.mScript.Get(), icon.mTimer.Get(), icon.mQueueShape.Get(), icon.mSubQueueShape.Get(),
                   icon.mFrame.Get(), icon.mPicture.Get(), icon.mPrebuiltBackground.Get(), icon.mCancelledMark.Get(),
                   icon.mCurrentMark.Get(), icon.mHoverMark.Get(), icon.mPlainBorder.Get(), icon.mLinkedBorder.Get()}));
        Log(std::string(icon.mInitialized ? "initialized" : "new") + (icon.mPlaced ? " placed" : "") +
            (icon.mSliding ? " sliding" : "") + (icon.mCancellable ? " cancellable" : "") + " left " + SlideText(icon.mLeft) + " top " +
            SlideText(icon.mTop));
    }
    static void LogState(const QueueIcon &icon)
    {
        LogParts(icon);
        Log(std::string("is") + (icon.mCancelled ? " cancelled" : "") + (icon.mCurrent ? " current" : "") +
            (icon.mHovered ? " hovered" : "") + ", slid at " + N(static_cast<int32_t>(icon.mSlideTime)) + ", gap " +
            N(icon.mSubQueueGap) + ", shows " + N(icon.mPictureObject) + " " + X(icon.mPictureGuid) + " " + X(icon.mPictureState) +
            (gIconWindow->flags & cGZWin::kFlagActivated ? ", activated" : ""));
    }
    static void Fill(QueueIcon &icon, World &world)
    {
        invfx::Fill(world, icon.mInteraction, "interaction"), invfx::Fill(world, icon.mScript, "script");
        invfx::Fill(world, icon.mTimer, "timer"), invfx::Fill(world, icon.mQueueShape, "queueShape");
        invfx::Fill(world, icon.mSubQueueShape, "subQueueShape"), invfx::Fill(world, icon.mFrame, "frame");
        invfx::Fill(world, icon.mPicture, "picture"), invfx::Fill(world, icon.mPrebuiltBackground, "prebuilt");
        invfx::Fill(world, icon.mCancelledMark, "cancelled"), invfx::Fill(world, icon.mCurrentMark, "current");
        invfx::Fill(world, icon.mHoverMark, "hover"), invfx::Fill(world, icon.mPlainBorder, "plain");
        invfx::Fill(world, icon.mLinkedBorder, "linked");
    }
    static bool IsSliding(const QueueIcon &icon) { return icon.mSliding; }
};
using Access = cTSWinActionQueueIconTestAccess;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinActionQueueIcon+0", QueueIcon::kOriginalVTable, &QueueIcon::OwnVTable},
    {"cTSWinActionQueueIcon+248", QueueIcon::kOriginalIconVTable, &QueueIcon::OwnIconVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kFace = QueueIcon::kFaceOffset;
constexpr uint32_t kSoundCell = 0x10f51b4;

std::string IconName(uint32_t object)
{
    if (object == 0) return "null";
    const uint32_t offset = object - U(gIcon);
    return offset < QueueIcon::kSize ? "the icon +" + N(static_cast<int32_t>(offset)) : NameOf(object);
}

// ---- the icon as a window --------------------------------------------------------------------------------------------

template <int S, class I> struct WindowSlot;
template <int S, size_t... I> struct WindowSlot<S, std::index_sequence<I...>> {
    template <size_t> using Word = uint32_t;
    static uint32_t __fastcall F(void *, void *, Word<I>... a) { return CallSlot<uint32_t>(gIconWindow, S, a...); }
};

class WindowTable {
public:
    void PutInto(void *icon)
    {
        const void *const *table;
        std::memcpy(&table, icon, sizeof table);
        std::memcpy(mTable, table - 1, sizeof mTable); // with the type information before it
        Set<11, 0>(), Set<28, 0>(), Set<38, 1>(), Set<39, 1>(), Set<43, 3>(), Set<49, 0>(), Set<50, 0>(), Set<51, 0>(), Set<52, 0>();
        Set<53, 0>(), Set<54, 0>(), Set<62, 2>(), Set<66, 2>(), Set<82, 1>(), Set<83, 2>(), Set<84, 1>(), Set<85, 0>(), Set<86, 0>();
        Set<90, 1>(), Set<105, 0>(), Set<114, 0>(), Set<129, 1>();
        const void *const *const own = mTable + 1;
        std::memcpy(icon, &own, sizeof own);
    }

private:
    template <int S, int Arity> void Set()
    {
        mTable[S + 1] = reinterpret_cast<const void *>(&WindowSlot<S, std::make_index_sequence<Arity>>::F);
    }
    const void *mTable[174];
};

// Whether a window is activated is one of the flags it answers for (cGZWin::IsActivated asks slot 82).
bool gActivates = true;
bool __fastcall StandActivate(cGZWin *, void *)
{
    Log("cGZWin::Activate");
    if (gActivates) gIconWindow->flags |= cGZWin::kFlagActivated;
    return gActivates;
}
bool __fastcall StandTeardown(cGZWin *, void *)
{
    if (gIconWindow->flags & cGZWin::kFlagActivated) Log("cGZWin::Teardown");
    gIconWindow->flags &= ~cGZWin::kFlagActivated;
    return true;
}
bool __fastcall StandLoadFromChild(cTSUIPropertyTable *table, void *, cIGZWin *window, uint32_t id)
{
    Log("properties " + X(id) + " of " + IconName(U(window)));
    if (!gWorld->haveProperties) return false;
    for (const auto &property : gWorld->properties)
        CallSlot<void>(table, 1, property.first.c_str(), property.second.c_str());
    return true;
}

struct IconStands : InventoryStands {
    shape::StandIn activate{0x9317d9, shape::OurVirtualBody<cGZWin>(&cGZWin::Activate), &StandActivate};
    shape::StandIn teardown{0x9330c1, shape::OurVirtualBody<cGZWin>(&cGZWin::Teardown), &StandTeardown};
    shape::StandIn ofChild{0x744e87, &cTSUIPropertyTable::LoadFromChild, &StandLoadFromChild};
};

// ---- what the icon shows ---------------------------------------------------------------------------------------------

struct Actor : Obj {
    Obj *current = nullptr, *selected = nullptr;
    bool cancels = true, canCancel = true;
    explicit Actor(const std::string &label) : Obj(label)
    {
        On<124, 1>([this](const uint32_t *a) { return Log(name + ".TryCancelInteraction(" + X(a[0]) + ")"), cancels; });
        On<125, 1>([this](const uint32_t *a) {
            if (a[0] != serial) Log(name + ".CanCancelInteraction(" + X(a[0]) + ")");
            serial = a[0];
            return canCancel;
        });
        GetObj<132>(current);
        GetObj<133>(selected);
    }
    uint32_t serial = 0; // the last asked for
};

struct WorldObject : Obj {
    uint32_t id;
    WorldObject(const std::string &label, uint32_t itsId) : Obj(label), id(itsId)
    {
        On<47, 0>([this](const uint32_t *) { return Low16(id); });
    }
};

struct Interaction : Obj {
    Obj *actor, *object;
    uint32_t serial, subQueue = 0, guid = 0, state = 0;
    bool isNameSet = false, isCancelled = false;
    cRZString text;
    Interaction(const std::string &label, uint32_t itsSerial, Obj *itsActor, Obj *itsObject)
        : Obj(label), actor(itsActor), object(itsObject), serial(itsSerial), text("the name of " + label)
    {
        GetObj<17>(actor);
        On<20, 0>([this](const uint32_t *) { return Low16(subQueue); });
        On<25, 0>([this](const uint32_t *) { return U(&text); });
        Get<30>(serial);
        Get<51>(isNameSet);
        Get<53>(isCancelled);
        GetObj<63>(object);
        On<73, 2>([this](const uint32_t *a) {
            *reinterpret_cast<uint32_t *>(a[0]) = guid;
            *reinterpret_cast<uint32_t *>(a[1]) = state;
            return 0u;
        });
    }
};

struct Kind : Obj {
    bool isPerson = false;
    explicit Kind(const std::string &label) : Obj(label) { Get<38>(isPerson); }
};

// One of the two frames of the icon's script.
struct Frame {
    Win window, plain, linked, cancelled, current, hover, prebuilt;
    Bitmap picture;
    Buffer shape;
    Frame(const std::string &label, uint32_t id, uint32_t width, uint32_t height)
        : window(label, id), plain(label + ".plain", 1), linked(label + ".linked", 2), cancelled(label + ".cancelled", 4),
          current(label + ".current", 5), hover(label + ".hover", 6), prebuilt(label + ".prebuilt", 7), picture(label + ".picture", 3),
          shape(label + ".shape", width, height)
    {
        window.children = {&plain, &linked, &cancelled, &current, &hover, &prebuilt, &picture};
        picture.image = &shape;
    }
};

struct IconWorld {
    Win icon{"icon", 0x99}, parent{"parent", 0x98};
    Frame queue{"queue", 0x100, 30, 28}, subQueue{"subQueue", 0x200, 26, 24};
    Obj buffer{"buffer"}, timer{"timer"}, sounds{"sounds"};
    Obj *bufferObj = &buffer;
    uint32_t transparent = 0xff00ff;
    bool hasTransparent = true;
    Actor actor{"actor"}, nobody{"nobody"};
    WorldObject lamp{"lamp", 101}, chair{"chair", 0xfff9};
    Interaction first{"first", 7, &actor, &lamp}, second{"second", 9, &actor, &chair};
    Kind kind{"kind"}, person{"person"};
    bool hasPictures = true, arePrebuilt = false;
    int pictures = 0;

    explicit IconWorld(InventoryWorld &world)
    {
        gIconWindow = &icon;
        icon.children = {&queue.window, &subQueue.window};
        for (Win *each : {&icon, &parent}) world.AddWindow(*each);
        for (Frame *frame : {&queue, &subQueue}) {
            for (Win *each : {&frame->window, &frame->plain, &frame->linked, &frame->cancelled, &frame->current, &frame->hover,
                              &frame->prebuilt})
                world.AddWindow(*each);
            world.AddControl(frame->picture);
            world.watched.push_back(&frame->shape);
            KeepsShown(frame->window);
        }
        for (const Obj *each : std::initializer_list<const Obj *>{&buffer, &timer, &sounds, &actor, &nobody, &lamp, &chair, &first, &second,
                                                                  &kind, &person})
            world.watched.push_back(each);
        KeepsShown(icon);
        subQueue.window.top = 70, subQueue.window.width = 33, subQueue.window.height = 31;
        icon.left = 200, icon.top = 300;
        icon.On<62, 2>([](const uint32_t *a) {
            return Log("icon.SetSize(" + N(static_cast<int32_t>(a[0])) + "," + N(static_cast<int32_t>(a[1])) + ")"), 0u;
        });
        icon.GetObj<114>(bufferObj);
        icon.On<129, 1>([](const uint32_t *a) {
            // The window holds its hooks; this one lets go of it at once.
            const uint32_t references = CallSlot<uint32_t>(reinterpret_cast<void *>(a[0]), 1);
            uint32_t watched;
            std::memcpy(&watched, reinterpret_cast<const uint8_t *>(a[0]) + 4, sizeof watched);
            Log("icon.AddMessageHook(a filter of " + IconName(watched) + " with " + N(static_cast<int32_t>(references)) + " references)");
            CallSlot<uint32_t>(reinterpret_cast<void *>(a[0]), 2);
            return true;
        });
        buffer.On<26, 1>([this](const uint32_t *a) {
            if (hasTransparent) Put(a[0], reinterpret_cast<const void *>(transparent));
            return hasTransparent;
        });
        buffer.On<18, 2>([this](const uint32_t *a) {
            return Log("buffer.Fill(" + (hasTransparent ? X(a[0]) : "a colour") + "," + (a[1] ? "a rectangle" : "all") + ")"), true;
        });
        for (Win *each : {&parent, &world.main}) {
            each->On<19, 1>([this, each](const uint32_t *a) {
                icon.parent = each;
                return Log(each->name + ".InsertChild(" + IconName(a[0]) + ")"), true;
            });
            each->On<20, 1>([this, each](const uint32_t *a) {
                icon.parent = nullptr;
                return Log(each->name + ".RemoveChild(" + IconName(a[0]) + ")"), true;
            });
        }
        world.winMgr.On<18, 1>([](const uint32_t *) { return true; }); // a window is there, or gone
        world.winMgr.On<19, 1>([](const uint32_t *) { return true; });
        world.winMgr.On<20, 1>([](const uint32_t *) { return 0u; });
        world.toolbar.On<4, 0>([](const uint32_t *) { return Log("toolbar.MarkModified"), 0u; });
        sounds.On<11, 5>([](const uint32_t *a) {
            return Log("sounds.PostEvent(" + X(a[0]) + "," + X(a[1]) + "," + X(a[2]) + "," + X(a[3]) + "," + X(a[4]) + ")"), true;
        });
        world.cells.Set(kSoundCell, &sounds);
        world.services[{0x68e9565a, 0x48e9562e}] = &timer;
        timer.Get<3>(gNow);
        world.properties.clear();

        person.isPerson = true;
        world.records[0x500] = &kind;
        world.records[0x600] = &person;
        world.thumbnails.On<10, 7>([this](const uint32_t *a) {
            Log("Sim picture(" + NameOf(a[0]) + "," + N(a[1]) + "," + N(a[2]) + "," + N(a[5] & 0xff) + "," + N(a[6] & 0xff) + ")");
            return Picture("Sim", a[1], a[2], a[3], a[4]);
        });
        world.thumbnails.On<29, 8>([this](const uint32_t *a) {
            Log("kind picture(" + NameOf(a[1]) + "," + N(a[2]) + "," + N(a[3]) + "," + N(a[6] & 0xff) + "," + X(a[7]) + ")");
            *reinterpret_cast<uint8_t *>(a[0]) = arePrebuilt;
            return Picture("kind", a[2], a[3], a[4], a[5]);
        });
        world.thumbnails.On<33, 8>([this](const uint32_t *a) {
            Log("object picture(" + NameOf(a[1]) + "," + N(a[2]) + "," + N(a[3]) + "," + N(a[6] & 0xff) + "," + X(a[7]) + ")");
            *reinterpret_cast<uint8_t *>(a[0]) = arePrebuilt;
            return Picture("object", a[2], a[3], a[4], a[5]);
        });
    }
    bool Picture(const std::string &label, uint32_t width, uint32_t height, uint32_t iid, uint32_t out)
    {
        if (!hasPictures) return Put(out, nullptr), false;
        return gWorld->Make<Buffer>(label + " picture " + N(++pictures), width, height).Query(iid, out);
    }
    // A window that remembers whether it is shown.
    static void KeepsShown(Win &window)
    {
        window.On<84, 1>([&window](const uint32_t *a) {
            window.flags = (a[0] & 0xff) != 0 ? window.flags | 1 : window.flags & ~1u;
            return Log(window.name + ".SetVisible(" + N(a[0] & 0xff) + ")"), 0u;
        });
        window.On<85, 0>([&window](const uint32_t *) {
            window.flags &= ~1u;
            return Log(window.name + ".Hide"), 0u;
        });
    }
};

using IconScenario = std::function<void(Tested<QueueIcon> &, IconWorld &)>;
using IconTweak = std::function<void(IconWorld &, InventoryWorld &)>;
const IconTweak kPlain = [](IconWorld &, InventoryWorld &) {};

void CompareIcons(difftest::Context &ctx, const std::string &what, const std::string &expected, const IconTweak &tweak,
                  const IconScenario &scenario)
{
    std::unique_ptr<IconWorld> icons;
    WindowTable table;
    CompareRoutes<QueueIcon>(
        ctx, what, expected,
        [&](InventoryWorld &world) {
            difftest::NotCounted quiet;
            gNow = 1000;
            gActivates = true;
            icons = std::make_unique<IconWorld>(world);
            tweak(*icons, world);
        },
        [&](Tested<QueueIcon> &icon, InventoryWorld &) {
            gIcon = icon.get();
            table.PutInto(icon.get());
            scenario(icon, *icons);
            Access::LogState(*icon.get());
        });
}

void Init(Tested<QueueIcon> &icon)
{
    Log("Init " + N(icon.CallFace<bool>(kFace, 4)));
    Access::LogState(*icon.get());
}
void SetInteraction(Tested<QueueIcon> &icon, Interaction *interaction)
{
    Log("SetInteraction " + (interaction ? interaction->name : std::string("null")) + " " +
        N(icon.CallFace<bool>(kFace, 7, static_cast<void *>(interaction))));
    Access::LogState(*icon.get());
}
void Tick(Tested<QueueIcon> &icon, uint32_t passed)
{
    gNow += passed;
    Log("tick " + N(static_cast<int32_t>(gNow)) + " " + N(icon.Call<bool>(164, 0x1234u)));
    Access::LogState(*icon.get());
}
void SlideTo(Tested<QueueIcon> &icon, int32_t x, int32_t y)
{
    Log("SlideTo " + N(x) + "," + N(y));
    icon.CallFace<void>(kFace, 8, x, y);
    Access::LogState(*icon.get());
}
// A slot of the mouse's: 155 and 156 (pressed), 162 (enters), 163 (leaves).
void Mouse(Tested<QueueIcon> &icon, unsigned slot)
{
    const bool result = slot < 160 ? icon.Call<bool>(slot, 5, 6, 7u) : icon.Call<bool>(slot, 7u);
    Log("mouse " + N(static_cast<int32_t>(slot)) + " " + N(result));
    Access::LogState(*icon.get());
}

// ---- the object ------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSWinActionQueueIcon_Object, 0x7ad3c6) // and 0x7ad5a4, 0x7ad6f5, 0x7addbb
{
    IconStands stands;
    CompareIcons(ctx, "interfaces", "known 1", kPlain, [](Tested<QueueIcon> &icon, IconWorld &) {
        for (uint32_t face : {0u, kFace}) {
            for (uint32_t iid : {cITSWinActionQueueIcon::kIid, cIGZWin::kIid, 1u, 0x999u, 0u}) {
                void *out = reinterpret_cast<void *>(0x5a5a5a5a);
                const bool known = icon.CallFace<bool>(face, 0, iid, &out);
                Log("+" + X(face) + " " + X(iid) + " known " + N(known) + (known ? " at " + IconName(U(out)) : ""));
            }
            Log("without out " + N(icon.CallFace<bool>(face, 0, cITSWinActionQueueIcon::kIid, static_cast<void **>(nullptr))));
            Log("references " + N(static_cast<int32_t>(icon.CallFace<uint32_t>(face, 1))));
            Log("references " + N(static_cast<int32_t>(icon.CallFace<uint32_t>(face, 2))));
        }
        Log("window " + IconName(icon.CallFace<uint32_t>(kFace, 3)));
        Access::LogParts(*icon.get());
    });

    // Either side's constructor with either side's destructor, and the deleting destructors: what is let go, in which order.
    std::vector<std::string> expected[4];
    for (int way = 0; way < 4; ++way) {
        for (uint32_t flags : {4u, 0u, 1u, 3u}) { // 4: the destructor itself
            const bool isOriginal = (way & 1) == 0;
            if (flags != 4 && way > 1) continue;
            InventoryWorld world(ctx);
            IconWorld icons(world);
            gLog.clear();
            gLog.reserve(kLogLines);
            difftest::AllocationCounter counter;
            auto *const memory = static_cast<uint8_t *>(::operator new(QueueIcon::kSize));
            std::memset(memory, 0xcd, QueueIcon::kSize);
            Make<QueueIcon>(ctx, isOriginal, memory, 0);
            Access::LogParts(*reinterpret_cast<QueueIcon *>(memory));
            Access::Fill(*reinterpret_cast<QueueIcon *>(memory), world);
            gLogReleases = true;
            bool freed = false;
            if (flags == 4) {
                End<QueueIcon>(ctx, (way & 2) == 0, memory);
            } else {
                difftest::FreeRecorder frees;
                Log(CallSlot<void *>(memory, 170, flags) == memory ? "itself" : "another");
                frees.Stop();
                freed = frees.Freed(memory);
            }
            gLogReleases = false;
            Log(freed ? "freed" : "kept");
            if (!freed) ::operator delete(memory);
            const int64_t blocks = counter.Blocks();
            Expect(ctx, 0, static_cast<uint32_t>(blocks), "destroyed: blocks left, way " + N(way));
            world.LogReferences();
            const size_t at = flags == 4 ? 0 : flags == 0 ? 1 : flags == 1 ? 2 : 3;
            if (way == 0) expected[at] = gLog;
            else SameLogs(ctx, "destroyed, way " + N(way) + " flags " + X(flags), expected[at], gLog);
        }
    }
}

// ---- the window ------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSWinActionQueueIcon_Window, 0x7ad8bc) // and 0x7ae5a3, 0x7ae50c, 0x7ad88b
{
    IconStands stands;
    const std::pair<const char *, IconTweak> variants[] = {
        {"as it is", kPlain},
        {"no buffer", [](IconWorld &w, InventoryWorld &) { w.bufferObj = nullptr; }},
        {"no transparent colour", [](IconWorld &w, InventoryWorld &) { w.hasTransparent = false; }},
        {"not activated", [](IconWorld &, InventoryWorld &) { gActivates = false; }},
    };
    for (const auto &[what, tweak] : variants) {
        CompareIcons(ctx, std::string("activate, ") + what, std::strcmp(what, "not activated") == 0 ? "cGZWin::Activate" : "cGZWin::Teardown", tweak, [](Tested<QueueIcon> &icon, IconWorld &w) {
            Log("torn down " + N(icon.Call<bool>(5))); // not yet activated
            for (int i = 0; i < 2; ++i) Log("activated " + N(icon.Call<bool>(4)));
            Init(icon);
            SetInteraction(icon, &w.first);
            SlideTo(icon, 5, 6);
            SlideTo(icon, 50, 60);
            for (int i = 0; i < 2; ++i) {
                Log("torn down " + N(icon.Call<bool>(5)));
                Access::LogState(*icon.get());
            }
            Log("activated " + N(icon.Call<bool>(4)));
            Init(icon);
        });
    }
    const std::pair<const char *, IconTweak> places[] = {
        {"no parent", kPlain},
        {"a parent", [](IconWorld &w, InventoryWorld &) { w.icon.parent = &w.parent; }},
        {"shown", [](IconWorld &w, InventoryWorld &) { w.icon.parent = &w.parent, w.icon.flags = 1; }},
        {"shown without a parent", [](IconWorld &w, InventoryWorld &) { w.icon.flags = 1; }},
        {"no main window", [](IconWorld &, InventoryWorld &world) { world.mainWindow = nullptr; }},
    };
    for (const auto &[what, tweak] : places) {
        CompareIcons(ctx, std::string("show, ") + what, "shown ", tweak, [](Tested<QueueIcon> &icon, IconWorld &) {
            for (int i = 0; i < 2; ++i) Log("shown " + N(icon.CallFace<bool>(kFace, 5)));
            for (int i = 0; i < 2; ++i) Log("removed " + N(icon.CallFace<bool>(kFace, 6)));
            Log("shown " + N(icon.CallFace<bool>(kFace, 5)));
        });
    }
    CompareIcons(ctx, "no window manager", "shown 0", kPlain, [](Tested<QueueIcon> &icon, IconWorld &) {
        InventoryWorld &world = Here();
        Obj *const manager = std::exchange(world.services[{0xa417445e, 0x5a4}], nullptr);
        world.cells.Set(0x10f51ac, nullptr);
        Log("shown " + N(icon.CallFace<bool>(kFace, 5)));
        world.services[{0xa417445e, 0x5a4}] = manager;
        world.cells.Set(0x10f51ac, &world.winMgr);
    });
}

DIFF_TEST(cTSWinActionQueueIcon_Init, 0x7ad9e3)
{
    IconStands stands;
    const auto gone = [](Obj &child) {
        return [&child](Obj *other) { return other == &child; };
    };
    const std::pair<const char *, IconTweak> variants[] = {
        {"as it is", kPlain},
        {"no script", [](IconWorld &, InventoryWorld &world) { world.scriptsLoad = false; }},
        {"no properties", [](IconWorld &, InventoryWorld &world) { world.haveProperties = false; }},
        {"steps", [](IconWorld &, InventoryWorld &world) { world.properties["kAnimationSteps"] = "9"; }},
        {"delta", [](IconWorld &, InventoryWorld &world) { world.properties["kAnimationDelta"] = "3"; }},
        {"both", [](IconWorld &, InventoryWorld &world) {
             world.properties["kAnimationDelta"] = "4", world.properties["kAnimationSteps"] = "1";
         }},
        {"no queue frame", [&](IconWorld &w, InventoryWorld &) { std::erase_if(w.icon.children, gone(w.queue.window)); }},
        {"no sub queue frame", [&](IconWorld &w, InventoryWorld &) { std::erase_if(w.icon.children, gone(w.subQueue.window)); }},
        {"no frames", [](IconWorld &w, InventoryWorld &) { w.icon.children.clear(); }},
        {"no pictures", [](IconWorld &w, InventoryWorld &) { w.queue.window.children.clear(), w.subQueue.window.children.clear(); }},
        {"no shapes", [](IconWorld &w, InventoryWorld &) { w.queue.picture.image = w.subQueue.picture.image = nullptr; }},
        {"no timer", [](IconWorld &, InventoryWorld &world) { world.services.erase({0x68e9565a, 0x48e9562e}); }},
    };
    for (const auto &[what, tweak] : variants) {
        CompareIcons(ctx, what, "Init ", tweak, [](Tested<QueueIcon> &icon, IconWorld &w) {
            SetInteraction(icon, &w.first); // too early
            for (int i = 0; i < 2; ++i) Init(icon);
            Log("gap " + N(icon.CallFace<int32_t>(kFace, 11)));
            SetInteraction(icon, &w.first);
            w.first.subQueue = 3;
            SetInteraction(icon, &w.first);
            SlideTo(icon, 40, 41);
            SlideTo(icon, 60, 21);
            Tick(icon, 40);
        });
    }
}

// ---- the interaction -------------------------------------------------------------------------------------------------

DIFF_TEST(cTSWinActionQueueIcon_Interaction, 0x7ae28e) // and 0x7adc5a, 0x7adc87, 0x7ae492, 0x7ade06
{
    IconStands stands;
    CompareIcons(ctx, "interactions", "SetInteraction second 1", kPlain, [](Tested<QueueIcon> &icon, IconWorld &w) {
        const auto ask = [&] {
            Log("sub queued " + N(icon.CallFace<bool>(kFace, 10)));
            for (Interaction *each : {&w.first, &w.second, static_cast<Interaction *>(nullptr)})
                Log("shows it " + N(icon.CallFace<bool>(kFace, 9, static_cast<void *>(each))));
        };
        for (bool linked : {true, false}) icon.CallFace<void>(kFace, 12, fuzz::DirtyBool(linked, 1)); // no frame yet
        ask();
        Init(icon);
        for (uint32_t subQueue : {0u, 1u, 0xff00u}) {
            for (Interaction *each : {&w.first, &w.second}) {
                each->subQueue = subQueue;
                SetInteraction(icon, each);
                ask();
                for (bool linked : {true, false}) icon.CallFace<void>(kFace, 12, fuzz::DirtyBool(linked, 1));
                Access::LogState(*icon.get());
            }
        }
        w.second.serial = w.first.serial; // another of the same serial
        ask();
        SetInteraction(icon, nullptr);
        ask();
        w.icon.flags = 1;
        Tick(icon, 1);
        Mouse(icon, 155);
    });
    // A frame that lacks something.
    for (int missing = 0; missing <= 8; ++missing) {
        CompareIcons(ctx, "without child " + N(missing), "SetInteraction", kPlain, [missing](Tested<QueueIcon> &icon, IconWorld &w) {
            Init(icon);
            if (missing < 7) {
                w.queue.window.children.erase(w.queue.window.children.begin() + missing);
            } else if (missing == 7) {
                w.queue.window.children.clear();
            } else {
                w.icon.children = {&w.subQueue.window};
            }
            SetInteraction(icon, &w.first);
            w.icon.flags = 1;
            w.first.isCancelled = true;
            w.actor.current = &w.first;
            Tick(icon, 10);
            Mouse(icon, 162), Mouse(icon, 163);
            for (bool linked : {true, false}) icon.CallFace<void>(kFace, 12, fuzz::DirtyBool(linked, 1));
        });
    }
}

DIFF_TEST(cTSWinActionQueueIcon_Update, 0x7ade06) // and 0x7ad7cb
{
    IconStands stands;
    const std::pair<const char *, IconTweak> variants[] = {
        {"an object", kPlain},
        {"an object's kind", [](IconWorld &w, InventoryWorld &) { w.first.guid = 0x500, w.first.state = 4; }},
        {"a prebuilt picture", [](IconWorld &w, InventoryWorld &) { w.first.guid = 0x500, w.arePrebuilt = true; }},
        {"a prebuilt picture of an object", [](IconWorld &w, InventoryWorld &) { w.arePrebuilt = true, w.first.state = 0xffffffff; }},
        {"a Sim", [](IconWorld &w, InventoryWorld &) { w.first.guid = 0x600, w.arePrebuilt = true; }},
        {"an unknown kind", [](IconWorld &w, InventoryWorld &) { w.first.guid = 0x700; }},
        {"no kind", [](IconWorld &w, InventoryWorld &) { w.first.guid = 0xffffffff; }},
        {"nothing", [](IconWorld &w, InventoryWorld &) { w.first.object = nullptr; }},
        {"a kind without an object", [](IconWorld &w, InventoryWorld &) { w.first.object = nullptr, w.first.guid = 0x500; }},
        {"an unknown kind without an object", [](IconWorld &w, InventoryWorld &) { w.first.object = nullptr, w.first.guid = 0x700; }},
        {"no picture", [](IconWorld &w, InventoryWorld &) { w.hasPictures = false; }},
        {"no definitions", [](IconWorld &w, InventoryWorld &world) { world.definitionsObj = nullptr, w.first.guid = 0x500; }},
        {"no globals", [](IconWorld &w, InventoryWorld &world) { world.cells.Set(0x10cc288, nullptr), w.first.guid = 0x500; }},
        {"no thumbnails", [](IconWorld &, InventoryWorld &world) { world.havePictureService = false; }},
        {"no services", [](IconWorld &, InventoryWorld &world) { world.cells.Set(0x10cc2a0, nullptr); }},
        {"no actor", [](IconWorld &w, InventoryWorld &) { w.first.actor = nullptr; }},
        {"not cancellable", [](IconWorld &w, InventoryWorld &) { w.actor.canCancel = false; }},
        {"the current one", [](IconWorld &w, InventoryWorld &) { w.actor.current = &w.first, w.actor.selected = &w.second; }},
        {"the selected one", [](IconWorld &w, InventoryWorld &) { w.actor.selected = &w.first, w.actor.current = &w.second; }},
        {"cancelled", [](IconWorld &w, InventoryWorld &) { w.first.isCancelled = true; }},
        {"no shape", [](IconWorld &w, InventoryWorld &) { w.queue.picture.image = w.subQueue.picture.image = nullptr; }},
    };
    for (const auto &[what, tweak] : variants) {
        for (uint32_t subQueue : {0u, 1u}) {
            CompareIcons(ctx, std::string("update, ") + what, "icon.SetCaption(the name of first)", tweak,
                         [subQueue](Tested<QueueIcon> &icon, IconWorld &w) {
                             Init(icon);
                             w.first.subQueue = subQueue;
                             SetInteraction(icon, &w.first);
                             Tick(icon, 10); // hidden: nothing
                             w.icon.flags = 1;
                             Tick(icon, 10);
                             w.first.isNameSet = true;
                             Tick(icon, 10);
                             w.actor.canCancel = !w.actor.canCancel; // the picture is left out
                             Tick(icon, 10);
                             Tick(icon, 10);
                             w.first.state ^= 1;
                             Tick(icon, 10);
                             w.first.object = w.first.object ? &w.chair : nullptr;
                             Tick(icon, 10);
                             w.first.guid = w.first.guid == 0x500 ? 0x600 : 0x500;
                             Tick(icon, 10);
                             w.arePrebuilt = !w.arePrebuilt;
                             SetInteraction(icon, &w.first);
                             Mouse(icon, 162);
                             std::swap(w.actor.current, w.actor.selected);
                             w.first.isCancelled = !w.first.isCancelled;
                             Tick(icon, 10);
                             Mouse(icon, 163);
                             Tick(icon, 10);
                         });
        }
    }
}

// ---- the mouse -------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSWinActionQueueIcon_Mouse, 0x7ad717) // and 0x7ad7a9, 0x7ad7b3, 0x7ad7bf, 0x7ae4df
{
    IconStands stands;
    const std::pair<const char *, IconTweak> variants[] = {
        {"as it is", kPlain},
        {"cancelled already", [](IconWorld &w, InventoryWorld &) { w.first.isCancelled = true; }},
        {"refused", [](IconWorld &w, InventoryWorld &) { w.actor.cancels = false; }},
        {"no actor", [](IconWorld &w, InventoryWorld &) { w.first.actor = nullptr; }},
        {"no toolbar", [](IconWorld &, InventoryWorld &world) { world.toolbarObj = nullptr, world.cells.Set(0x10cc28c, nullptr); }},
        {"no sound", [](IconWorld &, InventoryWorld &world) { world.cells.Set(kSoundCell, nullptr); }},
    };
    for (const auto &[what, tweak] : variants) {
        CompareIcons(ctx, std::string("mouse, ") + what, "mouse 162", tweak, [](Tested<QueueIcon> &icon, IconWorld &w) {
            for (unsigned slot : {155u, 156u, 162u, 163u}) Mouse(icon, slot); // nothing shown yet
            Init(icon);
            for (unsigned slot : {155u, 156u}) {
                SetInteraction(icon, &w.first);
                for (unsigned each : {162u, 163u, 162u, slot, slot, 163u}) Mouse(icon, each);
            }
        });
    }
}

// ---- the place -------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSWinActionQueueIcon_Slide, 0x7adc9d) // and 0x7ad7cb
{
    IconStands stands;
    for (bool hasTimer : {true, false}) {
        CompareIcons(ctx, "slide, timer " + N(hasTimer), "icon.MoveTo(40,50)",
                     [&](IconWorld &, InventoryWorld &world) {
                         if (!hasTimer) world.services.erase({0x68e9565a, 0x48e9562e});
                     },
                     [](Tested<QueueIcon> &icon, IconWorld &w) {
                         Init(icon);
                         SetInteraction(icon, &w.first);
                         w.icon.flags = 1;
                         SlideTo(icon, 40, 50); // there at once
                         SlideTo(icon, 40, 50);
                         SlideTo(icon, 40, 90);
                         Tick(icon, 20);
                         SlideTo(icon, 40, 90); // on its way there
                         SlideTo(icon, 41, 90);
                         SlideTo(icon, 41, 91);
                         for (int i = 0; i < 60; ++i) Tick(icon, 16);
                         SlideTo(icon, -30, 91);
                         w.icon.flags = 0;
                         Tick(icon, 50); // hidden, it stays where it is
                         w.icon.flags = 1;
                         Tick(icon, 50);
                         Tick(icon, 0);
                         Tick(icon, 5000);
                         Tick(icon, 5);
                         SetInteraction(icon, &w.second); // placed anew
                         SlideTo(icon, 7, 8);
                     });
    }

    uint64_t slides = 0, arrivals = 0, turns = 0;
    for (uint32_t seed : fuzz::Seeds(200)) {
        const uint32_t steps = 1 + seed % 11, delta = 1 + seed % 5;
        CompareIcons(ctx, "random " + N(static_cast<int32_t>(seed)), "SlideTo",
                     [&](IconWorld &w, InventoryWorld &world) {
                         world.properties["kAnimationSteps"] = N(steps);
                         world.properties["kAnimationDelta"] = N(delta);
                         w.icon.flags = 1;
                     },
                     [&](Tested<QueueIcon> &icon, IconWorld &w) {
                         std::mt19937 rng(seed);
                         const auto pick = [&rng](int32_t from, int32_t to) {
                             return from + static_cast<int32_t>(rng() % static_cast<uint32_t>(to - from + 1));
                         };
                         Init(icon);
                         w.icon.flags = 1;
                         SetInteraction(icon, &w.first);
                         for (int i = 0; i < 60; ++i) {
                             const bool wasSliding = Access::IsSliding(*icon.get());
                             switch (pick(0, 11)) {
                             case 0: case 1:
                                 SlideTo(icon, pick(-200, 200), pick(-200, 200));
                                 turns += wasSliding;
                                 break;
                             case 2: SlideTo(icon, w.icon.left + pick(-2, 2), w.icon.top + pick(-2, 2)); break;
                             case 3: SetInteraction(icon, pick(0, 1) ? &w.first : &w.second); break;
                             case 4: w.actor.canCancel = pick(0, 1) != 0; break;
                             case 5: w.first.state = static_cast<uint32_t>(pick(0, 2)); break;
                             case 6: Mouse(icon, pick(0, 1) ? 162 : 163); break;
                             default:
                                 Tick(icon, static_cast<uint32_t>(pick(0, 60)));
                                 arrivals += wasSliding && !Access::IsSliding(*icon.get());
                                 break;
                             }
                             slides += Access::IsSliding(*icon.get());
                         }
                     });
    }
    fuzz::RequireOccurred(ctx, "an icon slid", slides, 100);
    fuzz::RequireOccurred(ctx, "an icon arrived", arrivals, 100);
    fuzz::RequireOccurred(ctx, "an icon was sent elsewhere on its way", turns, 100);
}

} // namespace
