// Differential tests for cTSUIActionQueue (0x30 bytes, vtable 0xdecd6c, +8 0xdecd8c), the live mode's action queue.
//
// The queue's icons (cTSWinActionQueueIcon) have tests of their own (tests/ui_win_action_queue_icon.cpp). Here a stand-in for
// their constructor (0x7ad3c6) puts a fake into the block the queue allocates, on both sides. The Sim, its interactions, the
// game state controller, the window manager, the sound system and the property script are fakes too. The private helpers run
// through the slots that call them and, for the arguments no slot gives them, by themselves.
//
// Narrowings:
//   - 0x6c8723 leaves the four places unset (+0x20..+0x2f; its last store is at 0x6c876a); a new object starts from a zeroed
//     block where they are compared.
//   - 0x6c8893, 0x6c8972, 0x6c91e1, 0x6c9284 and 0x6c8c6a skip a null icon in their lists (0x6c88c1, 0x6c899b, 0x6c920c,
//     0x6c92ac, 0x6c8ff4, 0x6c910a). There is none: 0x6c8830, 0x6c8c2c, 0x6c922d, 0x6c8f82 and 0x6c90a5 put only icons
//     they have just called into them. Ours doesn't ask.
//   - 0x6c8c6a asks some of the services and the Sim twice in a row (0x6c8d17, 0x6c8d25): how often a getter is asked, and
//     the references taken meanwhile, are not compared; the references left are.
#include "ui_inventory_routes.h"
#include "vt_pairs.h"

#include "ui/cTSUIActionQueue.h"
#include "ui/cTSUINotificationQueue.h" // LoadUIPropertyTable
#include "ui/cTSWinActionQueueIcon.h"

#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>
#include <random>
#include <string>
#include <utility>
#include <vector>

using Queue = cTSUIActionQueue;
using Icon = cITSWinActionQueueIcon;

namespace invfx {

template <> const Facts &FactsFor<Queue>()
{
    static const Facts facts{Queue::kSize, 0x6c8723, 0x6c877a, false, nullptr,
                             {{0, Queue::kOriginalVTable, 7}, {Queue::kFaceOffset, Queue::kOriginalQueueVTable, 7}}};
    return facts;
}

} // namespace invfx

using namespace invfx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSUIActionQueue+0", Queue::kOriginalVTable, &Queue::OwnVTable},
    {"cTSUIActionQueue+8", Queue::kOriginalQueueVTable, &Queue::OwnQueueVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kFace = Queue::kFaceOffset;
constexpr uint32_t kIconSize = cTSWinActionQueueIcon::kSize, kIconFace = cTSWinActionQueueIcon::kFaceOffset;
constexpr uint32_t kLotMode = 0x0bea28c2;

// ---- the world -------------------------------------------------------------------------------------------------------

struct Interaction : Obj {
    int32_t serial;
    bool isSubQueued = false, hasGroup = true;
    Interaction(const std::string &label, int32_t itsSerial) : Obj(label), serial(itsSerial) { Get<78>(hasGroup); }
};

struct Person : Obj {
    Obj *current = nullptr, *selected = nullptr;
    std::vector<Obj *> pending, actions;
    explicit Person(const std::string &label) : Obj(label)
    {
        GetObj<132>(current);
        GetObj<133>(selected);
        On<126, 0>([this](const uint32_t *) { return Low16(static_cast<uint32_t>(pending.size())); });
        On<127, 0>([this](const uint32_t *) { return Low16(static_cast<uint32_t>(actions.size())); });
        On<129, 1>([this](const uint32_t *a) { return U(pending.at(a[0])); });
        On<130, 1>([this](const uint32_t *a) { return U(actions.at(a[0])); });
    }
};

struct Counts {
    uint64_t inColumn = 0, joined = 0, found = 0, reused = 0, failed = 0; // joined: a row's icon with a column under it
};

struct QueueWorld {
    Obj state{"state"}, sounds{"sounds"};
    Obj *stateObj = &state;
    uint32_t mode = kLotMode;
    bool isBuildModeOnly = false;
    Person sim{"sim"}, otherSim{"otherSim"};
    Obj *person = &sim;
    std::vector<std::unique_ptr<Interaction>> interactions;
    int32_t cursorX = 311, cursorY = -42;
    int icons = 0;                // made so far
    uint32_t failingInits = 0;    // by the icon's number, modulo 32
    int32_t refusedSerial = -1;   // no icon shows this one
    int32_t gap = 9;
    Counts counts;

    explicit QueueWorld(InventoryWorld &world);
    Interaction &operator[](size_t index) { return *interactions[index]; }
};
QueueWorld *gQueue = nullptr;

// What the queue's `new cTSWinActionQueueIcon` makes: the icon's +0xf8 face in a block of the icon's size.
class FakeIcon : public Icon {
public:
    explicit FakeIcon(int number)
        : mNumber(number), mWindow(&gWorld->Make<Win>(Name() + ".window", static_cast<uint32_t>(number)))
    {
        mWindow->width = 20 + number * 3 % 17;
        mWindow->height = 15 + number * 5 % 13;
        Log("new " + Name());
    }
    std::string Name() const { return "icon" + N(mNumber); }
    static std::string NameOfIcon(const void *icon)
    {
        return icon ? static_cast<const FakeIcon *>(static_cast<const Icon *>(icon))->Name() : "null";
    }

    bool QueryInterface(uint32_t riid, void **ppv) override
    {
        const bool known = riid == Icon::kIid;
        if (!known) Log(Name() + ".QueryInterface(" + X(riid) + ")");
        *ppv = known ? static_cast<Icon *>(this) : nullptr;
        if (known) ++mReferences;
        return known;
    }
    uint32_t AddRef() override { return ++mReferences; }
    uint32_t Release() override
    {
        if (--mReferences) return mReferences;
        Log(Name() + " is gone");
        ::operator delete(reinterpret_cast<uint8_t *>(this) - kIconFace);
        return 0;
    }
    cIGZWin *AsIGZWin() override { return mWindow->As<cIGZWin>(); }
    bool Init() override
    {
        const bool works = !(gQueue->failingInits >> (mNumber % 32) & 1);
        if (!works) Log(Name() + ".Init fails"), ++gQueue->counts.failed;
        return works;
    }
    bool Show() override { return Log(Name() + ".Show"), true; }
    bool Remove() override { return Log(Name() + ".Remove"), true; }
    bool SetInteraction(cITSInteraction *interaction) override
    {
        if (mInteraction) ++gQueue->counts.reused;
        mInteraction = reinterpret_cast<Interaction *>(interaction);
        Log(Name() + ".SetInteraction(" + NameOf(U(interaction)) + ")");
        return mInteraction->serial != gQueue->refusedSerial;
    }
    void SlideTo(int32_t x, int32_t y) override { Log(Name() + ".SlideTo(" + N(x) + "," + N(y) + ")"); }
    bool ShowsInteraction(cITSInteraction *interaction) override
    {
        const bool shows = mInteraction && mInteraction->serial == reinterpret_cast<Interaction *>(interaction)->serial;
        gQueue->counts.found += shows;
        return shows;
    }
    bool IsSubQueued() override { return mInteraction && mInteraction->isSubQueued; }
    int32_t GetSubQueueGap() override { return gQueue->gap + mNumber; }
    void SetLinked(bool linked) override
    {
        Log(Name() + ".SetLinked(" + N(linked) + ")");
        gQueue->counts.inColumn += IsSubQueued();
        gQueue->counts.joined += linked && !IsSubQueued();
    }

private:
    int mNumber;
    uint32_t mReferences = 0;
    Win *mWindow;
    Interaction *mInteraction = nullptr;
};
static_assert(sizeof(FakeIcon) <= kIconSize - kIconFace);

QueueWorld::QueueWorld(InventoryWorld &world)
{
    gQueue = this;
    for (int32_t i = 0; i < 10; ++i) interactions.push_back(std::make_unique<Interaction>("interaction" + N(i), 100 + i));
    for (const auto &each : interactions) world.watched.push_back(each.get());
    for (const Obj *each : std::initializer_list<const Obj *>{&state, &sounds, &sim, &otherSim}) world.watched.push_back(each);
    world.globals.GetObj<23>(stateObj);
    state.Get<5>(mode);
    state.Get<19>(isBuildModeOnly);
    world.objects.GetObj<39>(person);
    world.winMgr.On<21, 1>([](const uint32_t *a) { return Log("winMgr.DestroyWindow(" + NameOf(a[0]) + ")"), true; });
    world.winMgr.On<34, 2>([this](const uint32_t *a) {
        *reinterpret_cast<int32_t *>(a[0]) = cursorX;
        *reinterpret_cast<int32_t *>(a[1]) = cursorY;
        return 0u;
    });
    sounds.On<11, 5>([](const uint32_t *a) {
        return Log("sounds.PostEvent(" + X(a[0]) + "," + X(a[1]) + "," + X(a[2]) + "," + X(a[3]) + "," + X(a[4]) + ")"), true;
    });
    world.cells.Set(0x10f51b4, &sounds);
    world.cells.Set(0x10de538, reinterpret_cast<void *>(0xff123456));
    world.properties = {{"kLocationX", "71"}, {"kLocationY", "13"}, {"kIconMarginX", "4"}};
}

void *__fastcall StandMakeIcon(void *block, void *)
{
    ::new (static_cast<uint8_t *>(block) + kIconFace) FakeIcon(++gQueue->icons);
    return block;
}
bool __cdecl StandLoadTable(cTSUIPropertyTable *table, uint32_t script, uint32_t child)
{
    Log("LoadUIPropertyTable(" + X(script) + "," + X(child) + ")");
    if (!gWorld->haveProperties) return false;
    for (const auto &property : gWorld->properties)
        CallSlot<void>(table, 1, property.first.c_str(), property.second.c_str());
    return true;
}

struct QueueStands : InventoryStands {
    shape::StandIn makeIcon{0x7ad3c6, const_cast<uint8_t *>(&cTSWinActionQueueIcon_Constructor), &StandMakeIcon};
    shape::StandIn loadTable{0x74392d, &LoadUIPropertyTable, &StandLoadTable};
};

} // namespace

struct cTSUIActionQueueTestAccess {
    static constexpr auto kMakeIcon = &Queue::MakeIcon;
    static constexpr auto kFindIcon = &Queue::FindIcon;

    static void LogFlags(const Queue &queue)
    {
        Log(std::string(queue.mPrepared ? "prepared" : "new") + (queue.mVisible ? " visible" : "") + ", icons " +
            Count(queue.mIcons.size()) + ", pool " + Count(queue.mPool.size()) + ", references " + N(queue.mRefCount));
    }
    static void LogState(const Queue &queue)
    {
        LogFlags(queue);
        std::string line = "at " + N(queue.mScriptLeft) + " " + N(queue.mLeft) + " " + N(queue.mTop) + " " + N(queue.mSpacing) + ":";
        for (const auto &icon : queue.mIcons) line += " " + FakeIcon::NameOfIcon(icon.Get());
        line += ", pool:";
        for (const auto &icon : queue.mPool) line += " " + FakeIcon::NameOfIcon(icon.Get());
        Log(line);
    }
    static void Fill(Queue &queue, World &world)
    {
        for (const char *name : {"first", "second"}) queue.mIcons.emplace_back(world.Make<Obj>(name).As<Icon>());
        for (const char *name : {"pooled", "pooled too"}) queue.mPool.emplace_back(world.Make<Obj>(name).As<Icon>());
    }
    static size_t IconCount(const Queue &queue) { return queue.mIcons.size(); }
};
using Access = cTSUIActionQueueTestAccess;

namespace {

using QueueScenario = std::function<void(Tested<Queue> &, QueueWorld &)>;
using QueueTweak = std::function<void(QueueWorld &, InventoryWorld &)>;
const QueueTweak kPlain = [](QueueWorld &, InventoryWorld &) {};

void CompareQueues(difftest::Context &ctx, const std::string &what, const std::string &expected, const QueueTweak &tweak,
                   const QueueScenario &scenario, Counts *counts = nullptr)
{
    std::unique_ptr<QueueWorld> queueWorld;
    CompareRoutes<Queue>(
        ctx, what, expected,
        [&](InventoryWorld &world) {
            difftest::NotCounted quiet;
            queueWorld = std::make_unique<QueueWorld>(world);
            tweak(*queueWorld, world);
        },
        [&](Tested<Queue> &queue, InventoryWorld &) {
            scenario(queue, *queueWorld);
            Access::LogState(*queue.get());
            if (!counts || queue.route != Route::kOriginal) return;
            const Counts &seen = queueWorld->counts;
            counts->inColumn += seen.inColumn, counts->joined += seen.joined;
            counts->found += seen.found, counts->reused += seen.reused, counts->failed += seen.failed;
        });
}

void Tick(Tested<Queue> &queue)
{
    Log("tick " + N(queue.Call<bool>(5, 0x1234u)));
    Access::LogState(*queue.get());
}
void Add(Tested<Queue> &queue, Interaction *interaction)
{
    Log("Add(" + (interaction ? interaction->name : "null") + ") " + N(queue.CallFace<bool>(kFace, 3, static_cast<void *>(interaction))));
    Access::LogState(*queue.get());
}
void SetVisible(Tested<Queue> &queue, bool visible)
{
    queue.CallFace<void>(kFace, 4, fuzz::DirtyBool(visible, 1));
    Log("SetVisible(" + N(visible) + "), is " + N(queue.CallFace<bool>(kFace, 5)));
    Access::LogState(*queue.get());
}
void KeepRightOf(Tested<Queue> &queue, int32_t x)
{
    queue.CallFace<void>(kFace, 6, x);
    Log("KeepRightOf(" + N(x) + ")");
    Access::LogState(*queue.get());
}
void Shutdown(Tested<Queue> &queue)
{
    Log("Shutdown " + N(queue.Call<bool>(4)));
    Access::LogState(*queue.get());
}

// ---- the object ------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSUIActionQueue_Object, 0x6c8723) // and 0x6c877a, 0x6c87a2, 0x6c919c
{
    QueueStands stands;
    CompareQueues(ctx, "interfaces", "known 1", kPlain, [](Tested<Queue> &queue, QueueWorld &) {
        for (uint32_t face : {0u, kFace}) {
            for (uint32_t iid : {cITSUIActionQueue::kIid, cITSUIService::kIid, 1u, 0x999u, 0u}) {
                void *out = reinterpret_cast<void *>(0x5a5a5a5a);
                const bool known = queue.CallFace<bool>(face, 0, iid, &out);
                Log("+" + X(face) + " " + X(iid) + " known " + N(known) + (known ? " at +" + X(U(out) - U(queue.get())) : ""));
            }
            Log("without out " + N(queue.CallFace<bool>(face, 0, cITSUIActionQueue::kIid, static_cast<void **>(nullptr))));
            Log("references " + N(static_cast<int32_t>(queue.CallFace<uint32_t>(face, 1))));
            Log("references " + N(static_cast<int32_t>(queue.CallFace<uint32_t>(face, 2))));
        }
        Log("Init " + N(queue.Call<bool>(3)));
    });

    // Either side's constructor with either side's destructor, and the deleting destructors: what is let go, in which order.
    std::vector<std::string> expected[4];
    for (int way = 0; way < 4; ++way) {
        for (uint32_t flags : {4u, 0u, 1u, 3u}) { // 4: the destructor itself
            if (flags != 4 && way > 1) continue;
            InventoryWorld world(ctx);
            gLog.clear();
            gLog.reserve(kLogLines);
            difftest::AllocationCounter counter;
            auto *const memory = static_cast<uint8_t *>(::operator new(Queue::kSize));
            std::memset(memory, 0xcd, Queue::kSize);
            Make<Queue>(ctx, (way & 1) == 0, memory, 0);
            Access::LogFlags(*reinterpret_cast<Queue *>(memory));
            Access::Fill(*reinterpret_cast<Queue *>(memory), world);
            gLogReleases = true;
            bool freed = false;
            if (flags == 4) {
                End<Queue>(ctx, (way & 2) == 0, memory);
            } else {
                difftest::FreeRecorder frees;
                Log(CallSlot<void *>(memory, 6, flags) == memory ? "itself" : "another");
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

DIFF_TEST(cTSUIActionQueue_Create, 0x6c892f)
{
    QueueStands stands;
    InventoryWorld world(ctx);
    uint32_t tables[2][2];
    std::vector<std::string> original;
    for (int side = 0; side < 2; ++side) {
        gLog.clear();
        gLog.reserve(kLogLines);
        difftest::AllocationCounter counter;
        cITSUIActionQueue *const face = side == 0 ? ctx.Original<cITSUIActionQueue *(__cdecl *)()>(0x6c892f)() : Queue::Create();
        auto *const object = reinterpret_cast<uint8_t *>(face) - kFace;
        for (int i = 0; i < 2; ++i) std::memcpy(&tables[side][i], object + (i ? kFace : 0), sizeof(uint32_t));
        Access::LogFlags(*reinterpret_cast<Queue *>(object));
        Log("references " + N(static_cast<int32_t>(CallSlot<uint32_t>(face, 1))));
        difftest::FreeRecorder frees;
        Log("references " + N(static_cast<int32_t>(CallSlot<uint32_t>(face, 2))));
        frees.Stop();
        Log(frees.Freed(object) ? "freed" : "kept");
        const int64_t blocks = counter.Blocks();
        Expect(ctx, 0, static_cast<uint32_t>(blocks), "Create: blocks left");
        if (side == 0) original = gLog;
        else SameLogs(ctx, "Create", original, gLog);
    }
    for (int i = 0; i < 2; ++i) {
        ++ctx.cases;
        if (!vtpair::Same(tables[0][i], tables[1][i])) ctx.Fail("Create: table %d: original %x, ours %x", i, tables[0][i], tables[1][i]);
    }
}

// ---- the queue -------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSUIActionQueue_Prepare, 0x6c8b17) // and 0x6c92ff, 0x6c8893, 0x6c926d
{
    QueueStands stands;
    const std::pair<const char *, QueueTweak> variants[] = {
        {"as it is", kPlain},
        {"no script", [](QueueWorld &, InventoryWorld &world) { world.haveProperties = false; }},
        {"no properties", [](QueueWorld &, InventoryWorld &world) { world.properties.clear(); }},
        {"no left", [](QueueWorld &, InventoryWorld &world) { world.properties.erase("kLocationX"); }},
        {"no top", [](QueueWorld &, InventoryWorld &world) { world.properties.erase("kLocationY"); }},
        {"no margin", [](QueueWorld &, InventoryWorld &world) { world.properties.erase("kIconMarginX"); }},
        {"some icons fail", [](QueueWorld &w, InventoryWorld &) { w.failingInits = 0x0000a512; }},
        {"all icons fail", [](QueueWorld &w, InventoryWorld &) { w.failingInits = 0xffffffff; }},
        {"no window manager", [](QueueWorld &, InventoryWorld &world) {
             world.services[{0xa417445e, 0x5a4}] = nullptr, world.cells.Set(0x10f51ac, nullptr);
         }},
    };
    for (const auto &[what, tweak] : variants) {
        CompareQueues(ctx, std::string("prepare, ") + what, "LoadUIPropertyTable(0xccd02691,0x0)", tweak,
                      [](Tested<Queue> &queue, QueueWorld &w) {
                          for (int32_t x : {200, 0}) KeepRightOf(queue, x); // the script isn't read yet
                          w.sim.current = &w[0], w.sim.actions = {&w[1], &w[2]};
                          w[2].isSubQueued = true;
                          for (int round = 0; round < 2; ++round) {
                              for (int i = 0; i < 2; ++i) Tick(queue);
                              for (int32_t x : {200, 63, 62, 64, -300}) {
                                  KeepRightOf(queue, x);
                                  Tick(queue);
                              }
                              Shutdown(queue);
                          }
                          Shutdown(queue);
                      });
    }
}

DIFF_TEST(cTSUIActionQueue_Tick, 0x6c8c6a) // and 0x6c91e1
{
    QueueStands stands;
    const std::pair<const char *, QueueTweak> variants[] = {
        {"as it is", kPlain},
        {"no globals", [](QueueWorld &, InventoryWorld &world) { world.cells.Set(0x10cc288, nullptr); }},
        {"no controller", [](QueueWorld &w, InventoryWorld &) { w.stateObj = nullptr; }},
        {"the neighbourhood", [](QueueWorld &w, InventoryWorld &) { w.mode = 0xabea28c7; }},
        {"build mode only", [](QueueWorld &w, InventoryWorld &) { w.isBuildModeOnly = true; }},
        {"no objects", [](QueueWorld &, InventoryWorld &world) { world.objectsObj = nullptr; }},
        {"nobody selected", [](QueueWorld &w, InventoryWorld &) { w.person = nullptr; }},
    };
    for (const auto &[what, tweak] : variants) {
        // The variant holds from the second tick on, so that there is a queue to take off the screen.
        CompareQueues(ctx, std::string("tick, ") + what, "icon1.SlideTo", kPlain, [&tweak = tweak](Tested<Queue> &queue, QueueWorld &w) {
            w.sim.current = &w[0], w.sim.selected = &w[3], w.sim.pending = {&w[1], nullptr, &w[4]}, w.sim.actions = {&w[2], &w[5]};
            for (size_t i : {2, 3, 5}) w[i].isSubQueued = true;
            SetVisible(queue, true);
            Tick(queue);
            tweak(w, Here());
            for (int i = 0; i < 2; ++i) Tick(queue);
        });
        CompareQueues(ctx, std::string("first tick, ") + what, "tick 1", tweak, [](Tested<Queue> &queue, QueueWorld &w) {
            w.sim.current = &w[0];
            Tick(queue);
        });
    }

    // Which of the interactions are there: a row, a column, both or none, of several lengths.
    for (int row = 0; row <= 3; ++row) {
        for (int column = 0; column <= 3; ++column) {
            for (bool columnFirst : {false, true}) {
                CompareQueues(ctx, "row " + N(row) + ", column " + N(column), "tick 1", kPlain, [&](Tested<Queue> &queue, QueueWorld &w) {
                    for (int i = 0; i < row + column; ++i) {
                        w[i].isSubQueued = columnFirst ? i < column : i >= row;
                        w.sim.pending.push_back(&w[i]);
                    }
                    Tick(queue);
                    SetVisible(queue, true);
                    Tick(queue);
                    if (!w.sim.pending.empty()) w.sim.pending.erase(w.sim.pending.begin());
                    Tick(queue);
                });
            }
        }
    }
}

DIFF_TEST(cTSUIActionQueue_Add, 0x6c87c1) // and 0x6c8a1e, 0x6c9284
{
    QueueStands stands;
    const std::pair<const char *, QueueTweak> variants[] = {
        {"as it is", kPlain},
        {"no window manager", [](QueueWorld &, InventoryWorld &world) {
             world.services[{0xa417445e, 0x5a4}] = nullptr, world.cells.Set(0x10f51ac, nullptr);
         }},
        {"no sound", [](QueueWorld &, InventoryWorld &world) { world.cells.Set(0x10f51b4, nullptr); }},
        {"icons fail", [](QueueWorld &w, InventoryWorld &) { w.failingInits = 0xfffffffe; }},
        {"refused", [](QueueWorld &w, InventoryWorld &) { w.refusedSerial = 100; }},
    };
    for (const auto &[what, tweak] : variants) {
        CompareQueues(ctx, std::string("add, ") + what, "Add(interaction1) ", tweak, [](Tested<Queue> &queue, QueueWorld &w) {
            Add(queue, nullptr);
            for (size_t i : {0, 1}) Add(queue, &w[i]); // each makes an icon: there is no pool yet
            for (bool visible : {true, true, false, false}) SetVisible(queue, visible);
            w.sim.pending = {&w[1], &w[0], &w[2]};
            Tick(queue);
            Add(queue, &w[3]);
            Tick(queue); // it was not queued
        });
    }
}

// The helpers with what no slot gives them: an icon that stays in the queue, another interface, no interaction.
DIFF_TEST(cTSUIActionQueue_Icons, 0x6c8972) // and 0x6c8a1e
{
    QueueStands stands;
    CompareQueues(ctx, "icons", "find interaction1 1", kPlain, [](Tested<Queue> &queue, QueueWorld &w) {
        const auto show = [&](const std::string &what, const Interaction *interaction, bool result, void *out) {
            Log(what + " " + (interaction ? interaction->name : "null") + " " + N(result) + " " + (result ? FakeIcon::NameOfIcon(out) : ""));
            if (result) static_cast<Icon *>(out)->Release();
            Access::LogState(*queue.get());
        };
        for (size_t i : {0, 1, 2}) Add(queue, &w[i]);
        for (bool remove : {false, true}) {
            for (uint32_t iid : {Icon::kIid, 0x999u}) {
                for (Interaction *each : {static_cast<Interaction *>(nullptr), &w[1], &w[5], &w[0], &w[1]}) {
                    void *out = nullptr;
                    const bool result = queue.Member(0x6c8972, Access::kFindIcon, reinterpret_cast<cITSInteraction *>(each), iid, &out, remove);
                    show("find", each, result, out);
                }
            }
        }
        Tick(queue); // the pool is full now
        for (uint32_t iid : {0x999u, Icon::kIid}) {
            for (Interaction *each : {static_cast<Interaction *>(nullptr), &w[1]}) {
                void *out = nullptr;
                const bool result = queue.Member(0x6c8a1e, Access::kMakeIcon, reinterpret_cast<cITSInteraction *>(each), iid, &out);
                show("make", each, result, out);
            }
        }
    });
}

DIFF_TEST(cTSUIActionQueue_Random, 0x6c8c6a)
{
    QueueStands stands;
    Counts counts;
    for (uint32_t seed : fuzz::Seeds(150)) {
        CompareQueues(
            ctx, "random " + N(static_cast<int32_t>(seed)), "tick 1",
            [&](QueueWorld &w, InventoryWorld &world) {
                std::mt19937 rng(seed);
                world.properties["kLocationX"] = N(static_cast<int32_t>(rng() % 200));
                world.properties["kLocationY"] = N(static_cast<int32_t>(rng() % 200) - 50);
                world.properties["kIconMarginX"] = N(static_cast<int32_t>(rng() % 9) - 2);
                w.failingInits = rng() % 3 ? 0 : rng() & rng() & rng();
                w.gap = static_cast<int32_t>(rng() % 30) - 10;
                for (const auto &each : w.interactions) each->isSubQueued = rng() % 3 == 0;
            },
            [&](Tested<Queue> &queue, QueueWorld &w) {
                std::mt19937 rng(seed + 0x1000);
                const auto below = [&rng](uint32_t limit) { return rng() % limit; };
                const auto any = [&]() -> Interaction * { return below(8) ? &w[below(10)] : nullptr; };
                for (int step = 0; step < 40; ++step) {
                    switch (below(16)) {
                    case 0: SetVisible(queue, below(2) != 0); break;
                    case 1: KeepRightOf(queue, static_cast<int32_t>(below(400)) - 100); break;
                    case 2: case 3: Add(queue, any()); break;
                    case 4: w[below(10)].isSubQueued = below(2) != 0; break;
                    case 5: w[below(10)].hasGroup = below(3) != 0; break;
                    case 6: w.refusedSerial = below(3) ? -1 : 100 + static_cast<int32_t>(below(10)); break;
                    case 7:
                        w.mode = below(4) ? kLotMode : 0xabea28c7;
                        w.isBuildModeOnly = below(6) == 0;
                        w.person = below(6) == 0 ? nullptr : below(3) == 0 ? &w.otherSim : &w.sim;
                        break;
                    case 8: if (below(4) == 0) Shutdown(queue); break;
                    case 9: w.cursorX = static_cast<int32_t>(below(1000)), w.cursorY = static_cast<int32_t>(below(800)); break;
                    default: {
                        Person &person = below(4) ? w.sim : w.otherSim;
                        person.current = any(), person.selected = below(2) ? any() : nullptr;
                        person.pending.clear(), person.actions.clear();
                        for (uint32_t i = below(4); i > 0; --i) person.pending.push_back(any());
                        for (uint32_t i = below(4); i > 0; --i) person.actions.push_back(any());
                        break;
                    }
                    }
                    Tick(queue);
                }
            },
            &counts);
    }
    fuzz::RequireOccurred(ctx, "an icon was found again", counts.found, 1000);
    fuzz::RequireOccurred(ctx, "an icon of the pool was used again", counts.reused, 1000);
    fuzz::RequireOccurred(ctx, "an icon failed", counts.failed, 100);
    fuzz::RequireOccurred(ctx, "an icon stood in the column", counts.inColumn, 1000);
    fuzz::RequireOccurred(ctx, "a row had a column under it", counts.joined, 500);
}

} // namespace
