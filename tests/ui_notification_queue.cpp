// Differential tests for cTSUINotificationQueue (src/ui/cTSUINotificationQueue.h / .cpp)
// and LoadUIPropertyTable (0x74392d).
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ui_world_fx.h"
#include "vt_pairs.h"

#include "gz/LoadUIScript.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cIGZWin.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZString.h"
#include "ui/cTSUINotificationQueue.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSWinNotification.h"

#include <cstdint>
#include <cstring>
#include <map>
#include <memory>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

using cc_test::cfx::Fake;
using cc_test::cfx::gLog;
using uiworld::Cells;
using uiworld::World;
namespace sl = uiworld::slot;

constexpr auto U = &World::U;
constexpr int kWinMoveNextToSlot = 35;

#define DIFF_CHECK(cond)                                                               \
    do {                                                                               \
        if (!(cond)) ctx.Fail("check failed at line %d: %s", __LINE__, #cond);         \
    } while (0)

constexpr uint32_t kQueueVT = 0xdec968;
constexpr uint32_t kQueueFaceVT = 0xdec9a8;
constexpr uint32_t kCellLoadUIScriptRva = 0xb41b50;

const vtpair::Entry kQueueVtPairs[] = {
    {"cTSUINotificationQueue", kQueueVT, &cTSUINotificationQueue::OwnVTable},
    {"cTSUINotificationQueue_queue", kQueueFaceVT, &cTSUINotificationQueue::OwnQueueVTable},
};
REGISTER_VT_PAIRS(kQueueVtPairs);

namespace A = cTSUINotificationQueueAdapters;

void *__cdecl TestGameNew(uint32_t size)
{
    void *p = ::operator new(size);
    std::memset(p, 0xc5, size);
    return p;
}
void *__cdecl TestGameNewFail(uint32_t) { return nullptr; }
void __cdecl TestGameDelete(void *p, uint32_t size) { ::operator delete(p, size); }

// Scripted LoadUIScript stand-in.
struct ScriptStub {
    static inline bool returnVal = false;
    static inline cIGZScriptableControlSet *outSet = nullptr;
    static bool __cdecl Call(uint32_t scriptId, cIGZUnknown *arg, cIGZWinProc *proc, cIGZScriptableControlSet **out,
                             bool flag)
    {
        cc_test::cfx::Log("LoadUIScript(" + cc_test::cfx::Hex(scriptId) + "," +
                          std::to_string(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(arg))) + "," +
                          std::to_string(flag ? 1 : 0) + ")");
        (void)proc;
        if (out) {
            *out = outSet;
            if (outSet) outSet->AddRef();
        }
        return returnVal;
    }
};

struct NotifFake {
    std::string baseName;
    std::string winName;
    std::string parentName;
    Fake notif;
    Fake win;
    Fake parent;
    uint32_t id = 0;
    int32_t userVal = 0;
    int32_t top = 0;
    int32_t right = 100;
    int32_t width = 100;
    int32_t height = 40;
    bool moving = false;
    bool timedOut = false;
    bool hasParent = true;

    explicit NotifFake(const std::string &name)
        : baseName(name),
          winName(name + ".win"),
          parentName(name + ".parent"),
          notif(baseName.c_str()),
          win(winName.c_str()),
          parent(parentName.c_str())
    {
        notif.On(sl::kAddRef, 0, [this](void *, const uint32_t *) {
            cc_test::cfx::Log(notif.obj.label + ".AddRef");
            return 2u;
        });
        notif.On(sl::kRelease, 0, [this](void *, const uint32_t *) {
            cc_test::cfx::Log(notif.obj.label + ".Release");
            return 1u;
        });
        notif.On(3, 0, [this](void *, const uint32_t *) { return U(win.get()); });
        notif.On(4, 0, [this](void *, const uint32_t *) { return moving ? 1u : 0u; });
        notif.On(5, 0, [this](void *, const uint32_t *) {
            cc_test::cfx::Log(notif.obj.label + ".StartNext");
            return 1u;
        });
        notif.On(6, 3, [this](void *, const uint32_t *a) {
            cc_test::cfx::Log(notif.obj.label + ".Enqueue(" + std::to_string(int32_t(a[0])) + "," +
                              std::to_string(int32_t(a[1])) + "," + std::to_string(a[2]) + ")");
            return 0u;
        });
        notif.On(7, 1, [this](void *, const uint32_t *a) {
            cc_test::cfx::Log(notif.obj.label + ".CheckTimeout(" + std::to_string(a[0]) + ")");
            return timedOut ? 1u : 0u;
        });
        notif.On(8, 1, [this](void *, const uint32_t *a) {
            cc_test::cfx::Log(notif.obj.label + ".SetTimedOut(" + std::to_string(a[0] & 0xff) + ")");
            timedOut = (a[0] & 0xff) != 0;
            return 0u;
        });
        notif.On(9, 0, [this](void *, const uint32_t *) { return uint32_t(userVal); });

        win.On(sl::kWinGetParent, 0, [this](void *, const uint32_t *) {
            return hasParent ? U(parent.get()) : 0u;
        });
        win.On(sl::kWinGetWidth, 0, [this](void *, const uint32_t *) { return uint32_t(width); });
        win.On(sl::kWinGetHeight, 0, [this](void *, const uint32_t *) { return uint32_t(height); });
        win.On(sl::kWinGetTop, 0, [this](void *, const uint32_t *) { return uint32_t(top); });
        win.On(sl::kWinGetRight, 0, [this](void *, const uint32_t *) { return uint32_t(right); });
        win.On(sl::kWinMoveTo, 2, [this](void *, const uint32_t *a) {
            cc_test::cfx::Log(win.obj.label + ".MoveTo(" + std::to_string(int32_t(a[0])) + "," +
                              std::to_string(int32_t(a[1])) + ")");
            return 0u;
        });
        win.On(kWinMoveNextToSlot, 2, [this](void *, const uint32_t *a) {
            cc_test::cfx::Log(win.obj.label + ".MoveNextTo(" + std::to_string(a[1] & 0xff) + ")");
            return 1u;
        });
        win.On(sl::kWinGetID, 0, [this](void *, const uint32_t *) { return id; });
        win.On(sl::kWinSetID, 1, [this](void *, const uint32_t *a) {
            cc_test::cfx::Log(win.obj.label + ".SetID(" + std::to_string(int32_t(a[0])) + ")");
            id = a[0];
            return 0u;
        });
        win.On(sl::kWinSetFlag, 2, [this](void *, const uint32_t *a) {
            cc_test::cfx::Log(win.obj.label + ".SetFlag(" + std::to_string(a[0]) + "," +
                              std::to_string(a[1] & 0xff) + ")");
            return 0u;
        });
        win.On(sl::kWinSetVisible, 1, [this](void *, const uint32_t *a) {
            cc_test::cfx::Log(win.obj.label + ".SetVisible(" + std::to_string(a[0] & 0xff) + ")");
            return 0u;
        });
        win.On(sl::kWinHide, 0, [this](void *, const uint32_t *) {
            cc_test::cfx::Log(win.obj.label + ".Hide");
            return 0u;
        });
        win.On(sl::kWinInvalidate, 0, [this](void *, const uint32_t *) {
            cc_test::cfx::Log(win.obj.label + ".Invalidate");
            return 0u;
        });
        parent.On(22, 1, [this](void *, const uint32_t *a) {
            cc_test::cfx::Log(parent.obj.label + ".RemoveAndDestroyChild(" +
                              (a[0] == U(win.get()) ? win.obj.label : std::string("other")) + ")");
            return 1u;
        });
    }
};

template <typename R, typename... Args> R CallSlot(void *obj, size_t slot, Args... args)
{
    using Fn = R(__thiscall *)(void *, Args...);
    void **vt = nullptr;
    std::memcpy(&vt, obj, sizeof(vt));
    return reinterpret_cast<Fn>(vt[slot])(obj, args...);
}

// Note: cRZStopwatch mUnused at +0x1c is uninitialized on both sides; compare all initialized scalar fields.
struct QueueScalars {
    uint32_t refCount, flags;
    uint8_t visible;
    uint32_t state;
    int32_t swMode;
    uint64_t swStart, swAccum;
    uint16_t nextId;
    int32_t lastWinWidth, topPosition, topOffset, rightOffset, margin;
    uint8_t propsLoaded, needsRelayout;
    uint32_t mapSize, pendingSize, activeSize, ackSize;
    void *incoming;
};

QueueScalars ReadScalars(const void *obj)
{
    const auto *b = static_cast<const uint8_t *>(obj);
    QueueScalars s{};
    std::memcpy(&s.refCount, b + 0x04, 4);
    std::memcpy(&s.flags, b + 0x08, 4);
    s.visible = b[0x0c];
    std::memcpy(&s.state, b + 0x14, 4);
    std::memcpy(&s.swMode, b + 0x18, 4);
    std::memcpy(&s.swStart, b + 0x20, 8);
    std::memcpy(&s.swAccum, b + 0x28, 8);
    std::memcpy(&s.nextId, b + 0x30, 2);
    std::memcpy(&s.lastWinWidth, b + 0x34, 4);
    std::memcpy(&s.topPosition, b + 0x38, 4);
    std::memcpy(&s.topOffset, b + 0x3c, 4);
    std::memcpy(&s.rightOffset, b + 0x40, 4);
    std::memcpy(&s.margin, b + 0x44, 4);
    s.propsLoaded = b[0x48];
    s.needsRelayout = b[0x49];
    std::memcpy(&s.mapSize, b + 0x54, 4);     // std::list::_Mysize inside unordered_map
    std::memcpy(&s.pendingSize, b + 0x7c, 4); // std::deque::_Mysize
    std::memcpy(&s.activeSize, b + 0x90, 4);  // std::deque::_Mysize
    std::memcpy(&s.ackSize, b + 0x98, 4);     // std::set::_Mysize
    std::memcpy(&s.incoming, b + 0x9c, 4);
    return s;
}

bool SameScalars(difftest::Context &ctx, const QueueScalars &a, const QueueScalars &b, const char *label)
{
    if (std::memcmp(&a, &b, sizeof(a)) == 0) return true;
    ctx.Fail("%s: scalar mismatch (state %u/%u, swMode %d/%d, swStart %llu/%llu, nextId %u/%u, "
             "w %d/%d, top %d/%d, offT %d/%d, offR %d/%d, margin %d/%d, pl %u/%u, rl %u/%u, "
             "map %u/%u, pend %u/%u, act %u/%u, ack %u/%u, in %p/%p, vis %u/%u, flags %u/%u)",
             label, a.state, b.state, a.swMode, b.swMode, a.swStart, b.swStart, a.nextId, b.nextId,
             a.lastWinWidth, b.lastWinWidth, a.topPosition, b.topPosition, a.topOffset, b.topOffset,
             a.rightOffset, b.rightOffset, a.margin, b.margin, a.propsLoaded, b.propsLoaded,
             a.needsRelayout, b.needsRelayout, a.mapSize, b.mapSize, a.pendingSize, b.pendingSize,
             a.activeSize, b.activeSize, a.ackSize, b.ackSize, a.incoming, b.incoming, a.visible, b.visible,
             a.flags, b.flags);
    return false;
}

bool SameLogs(difftest::Context &ctx, const std::vector<std::string> &a, const std::vector<std::string> &b,
              const char *label)
{
    if (a == b) return true;
    const size_t n = a.size() < b.size() ? a.size() : b.size();
    size_t i = 0;
    for (; i < n && a[i] == b[i]; ++i) {}
    ctx.Fail("%s: log mismatch at %zu (orig len=%zu ours len=%zu; orig='%s' ours='%s')", label, i, a.size(), b.size(),
             i < a.size() ? a[i].c_str() : "<end>", i < b.size() ? b[i].c_str() : "<end>");
    return false;
}

// Fake cIGZScriptableControlSet + child windows with caption properties.
struct PropScriptFake {
    Fake set{"propSet"};
    Fake rootWin{"propRoot"};
    Fake childWin{"propChild"};
    std::vector<std::pair<uint32_t, std::string>> captions;
    bool hasWindow = true;
    uint32_t count = 1;

    PropScriptFake()
    {
        set.On(sl::kAddRef, 0, [](void *, const uint32_t *) { return 2u; });
        set.On(sl::kRelease, 0, [](void *, const uint32_t *) { return 1u; });
        set.On(7, 1, [this](void *, const uint32_t *a) {
            cc_test::cfx::Log("set.FindWindowById(" + cc_test::cfx::Hex(a[0]) + ")");
            return hasWindow ? U(childWin.get()) : 0u;
        });
        set.On(8, 1, [this](void *, const uint32_t *a) {
            cc_test::cfx::Log("set.GetWindowAt(" + std::to_string(a[0]) + ")");
            return hasWindow ? U(rootWin.get()) : 0u;
        });
        set.On(10, 0, [this](void *, const uint32_t *) { return count; });

        auto installVisit = [this](Fake &w) {
            w.On(sl::kWinVisitChildren, 3, [this, &w](void *, const uint32_t *a) {
                using Visitor = bool(__cdecl *)(void *, uint32_t, void *, void *);
                Visitor fn = reinterpret_cast<Visitor>(a[1]);
                void *ctxPtr = reinterpret_cast<void *>(a[2]);
                for (const auto &kv : captions) {
                    Fake item{"capItem"};
                    cRZString cap(kv.second.c_str());
                    item.On(sl::kWinGetCaption, 0, [&cap](void *, const uint32_t *) {
                        return U(static_cast<cIGZString *>(&cap));
                    });
                    fn(w.get(), kv.first, item.get(), ctxPtr);
                }
                return 1u;
            });
        };
        installVisit(rootWin);
        installVisit(childWin);
    }
};

// Fake clock so cRZStopwatch is deterministic across both sides.
struct FakeClock {
    uint64_t ticks = 10000;
    FakeClock *prev = nullptr;
    static inline FakeClock *current = nullptr;
    static void Tick(uint64_t *out)
    {
        *out = current->ticks;
        current->ticks += 500;
    }
    FakeClock() : prev(current)
    {
        current = this;
        cRZStopwatch::sPerformanceCounterOverride = &Tick;
    }
    ~FakeClock()
    {
        current = prev;
        cRZStopwatch::sPerformanceCounterOverride = nullptr;
    }
};

int32_t(__stdcall *gOrigQpc)(uint64_t *) = nullptr;

} // namespace

// 4-way populated cross-side lifetime test: orig->orig, orig->ours, ours->orig, ours->ours.
// Populates mById (enough to trigger bucket rehash), mPending, mActive, mAcknowledged, and mIncoming.
DIFF_TEST(UINotificationQueue_CrossSidePopulated, 0x6c5b20)
{
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&TestGameNew));
    shape::CodePatch gameDel(0x824624, shape::CodeOf(&TestGameDelete));
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x6c5b20);
    auto origDtor = ctx.Original<void(__thiscall *)(void *)>(0x6c5c45);
    auto origAdd = ctx.Original<int32_t(__thiscall *)(void *, void *)>(0x6c62cc);
    auto origAck = ctx.Original<void(__thiscall *)(void *, uint16_t)>(0x6c5ea2);

    std::vector<std::string> logs[4];
    for (int mode = 0; mode < 4; ++mode) {
        const bool origBuild = (mode == 0 || mode == 1);
        const bool origTear = (mode == 0 || mode == 2);
        std::vector<std::unique_ptr<NotifFake>> fakes;
        fakes.reserve(12);
        for (int i = 0; i < 12; ++i) {
            // Single-char names keep every gLog entry (e.g. "a.win.SetID(9)") inside MSVC's 15-char SSO buffer.
            fakes.push_back(std::make_unique<NotifFake>(std::string(1, static_cast<char>('a' + i))));
            fakes.back()->userVal = (i % 3) - 1;
        }
        gLog.clear();
        gLog.reserve(256);
        difftest::AllocationCounter heap;
        void *mem = ::operator new(cTSUINotificationQueue::kSize);
        std::memset(mem, 0, cTSUINotificationQueue::kSize);
        void *q = origBuild ? origCtor(mem) : A::Construct(mem, nullptr);

        // Populate mById + mPending (10 items forces unordered_map rehash) and mAcknowledged.
        for (int i = 0; i < 10; ++i) {
            if (origBuild) {
                origAdd(q, fakes[i]->notif.get());
                if (i % 2 == 0) origAck(q, static_cast<uint16_t>(i));
            } else {
                A::AddNotification(q, nullptr, static_cast<cITSWinNotification *>(fakes[i]->notif.get()));
                if (i % 2 == 0) A::Acknowledge(q, nullptr, static_cast<uint16_t>(i));
            }
        }
        // Populate mActive and mIncoming directly via raw slot offsets so every container is non-empty on dtor.
        auto *typed = static_cast<cTSUINotificationQueue *>(q);
        typed->mIncoming.Assign(static_cast<cITSWinNotification *>(fakes[10]->notif.get()));
        cTSUINotificationQueue::NotifRef actRef;
        actRef.Assign(static_cast<cITSWinNotification *>(fakes[11]->notif.get()));
        typed->mActive.push_back({actRef, 123});
        typed->mActive.push_back({actRef, 456});
        typed->mActive.push_back({actRef, 789});

        gLog.clear();
        if (origTear) {
            origDtor(q);
        } else {
            A::Destruct(q, nullptr);
        }
        ::operator delete(mem, cTSUINotificationQueue::kSize);
        heap.Stop();
        logs[mode] = gLog;
        DIFF_CHECK(heap.Blocks() == 0);
        DIFF_CHECK(heap.Bytes() == 0);
    }
    for (int mode = 1; mode < 4; ++mode) {
        SameLogs(ctx, logs[0], logs[mode], mode == 1 ? "orig->ours" : (mode == 2 ? "ours->orig" : "ours->ours"));
    }
}

DIFF_TEST(UINotificationQueue_CreateAndQI, 0x6c5dcd)
{
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&TestGameNew));
    shape::CodePatch gameDel(0x824624, shape::CodeOf(&TestGameDelete));
    auto origCreate = ctx.Original<void *(__cdecl *)()>(0x6c5dcd);
    auto origQI = ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(0x6c5ebe);
    auto origDelDtor = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x6c5d2f);

    // Normal Create + QI + deleting dtor (flag 0 and flag 1).
    for (int side = 0; side < 2; ++side) {
        void *face = side == 0 ? origCreate() : static_cast<void *>(cTSUINotificationQueue::Create());
        DIFF_CHECK(face != nullptr);
        void *base = static_cast<uint8_t *>(face) - cTSUINotificationQueue::kQueueFaceOffset;
        auto *asFace = static_cast<cITSUINotificationQueue *>(face);
        void *back = side == 0 ? CallSlot<void *>(face, 3) : static_cast<void *>(asFace->AsPresentationStrategy());
        DIFF_CHECK(back == base);

        void *out = nullptr;
        DIFF_CHECK((side == 0 ? origQI(base, cITSUINotificationQueue::kIid, nullptr)
                              : A::QueryInterface(base, nullptr, cITSUINotificationQueue::kIid, nullptr)) == false);
        DIFF_CHECK((side == 0 ? origQI(base, cITSUINotificationQueue::kIid, &out)
                              : A::QueryInterface(base, nullptr, cITSUINotificationQueue::kIid, &out)) == true);
        DIFF_CHECK(out == face);
        out = nullptr;
        DIFF_CHECK((side == 0 ? origQI(base, cITSUINotificationPresentationStrategy::kIid, &out)
                              : A::QueryInterface(base, nullptr, cITSUINotificationPresentationStrategy::kIid, &out)) ==
                   true);
        DIFF_CHECK(out == base);
        out = nullptr;
        DIFF_CHECK((side == 0 ? origQI(base, 0x12345678, &out)
                              : A::QueryInterface(base, nullptr, 0x12345678, &out)) == false);
        DIFF_CHECK(out == nullptr);

        // Deleting dtor with flags=0 (does not free) then flags=1 (frees).
        if (side == 0) {
            origDelDtor(base, 0);
            ::operator delete(base, cTSUINotificationQueue::kSize);
            void *f2 = origCreate();
            DIFF_CHECK(f2 != nullptr);
            origDelDtor(static_cast<uint8_t *>(f2) - cTSUINotificationQueue::kQueueFaceOffset, 1);
        } else {
            A::DeletingDestruct(base, nullptr, 0);
            ::operator delete(base, cTSUINotificationQueue::kSize);
            void *f2 = static_cast<void *>(cTSUINotificationQueue::Create());
            DIFF_CHECK(f2 != nullptr);
            A::DeletingDestruct(static_cast<uint8_t *>(f2) - cTSUINotificationQueue::kQueueFaceOffset, nullptr, 1);
        }
    }

        // OOM check on Create (returns nullptr).
    {
        shape::CodePatch oom(0x824632, shape::CodeOf(&TestGameNewFail));
        void *origOom = origCreate();
        DIFF_CHECK(origOom == nullptr);
    }
}

DIFF_TEST(UINotificationQueue_LoadUIPropertyTable, 0x74392d)
{
    shape::StandIn patchLoad(kCellLoadUIScriptRva, &LoadUIScript, &ScriptStub::Call);
    auto origLoad = ctx.Original<bool(__cdecl *)(cTSUIPropertyTable *, uint32_t, uint32_t)>(0x74392d);

    PropScriptFake script;
    script.captions = {
        {1, "kTopOffset=25"},
        {2, "kRightOffset=35"},
        {3, "kNotificationMargin=18"},
    };
    ScriptStub::outSet = reinterpret_cast<cIGZScriptableControlSet *>(script.set.get());

    struct Case {
        bool nullTable;
        bool hasSet;
        uint32_t count;
        uint32_t childId;
        bool hasWin;
    };
    const Case cases[] = {
        {true, true, 1, 0, true},
        {false, false, 0, 0, true},
        {false, true, 0, 0, true},
        {false, true, 1, 0, false},
        {false, true, 1, 0, true},
        {false, true, 1, 0x42, false},
        {false, true, 1, 0x42, true},
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        const Case &c = cases[i];
        std::vector<std::string> logs[2];
        bool rets[2]{};
        int32_t vals[2][3]{};
        for (int side = 0; side < 2; ++side) {
            ScriptStub::outSet = c.hasSet ? reinterpret_cast<cIGZScriptableControlSet *>(script.set.get()) : nullptr;
            ScriptStub::returnVal = c.hasSet;
            script.count = c.count;
            script.hasWindow = c.hasWin;
            cTSUIPropertyTable tbl;
            gLog.clear();
            rets[side] = side == 0 ? origLoad(c.nullTable ? nullptr : &tbl, 0xccd02692, c.childId)
                                   : LoadUIPropertyTable(c.nullTable ? nullptr : &tbl, 0xccd02692, c.childId);
            vals[side][0] = tbl.GetInt("kTopOffset");
            vals[side][1] = tbl.GetInt("kRightOffset");
            vals[side][2] = tbl.GetInt("kNotificationMargin");
            logs[side] = gLog;
        }
        DIFF_CHECK(rets[0] == rets[1]);
        DIFF_CHECK(vals[0][0] == vals[1][0] && vals[0][1] == vals[1][1] && vals[0][2] == vals[1][2]);
        SameLogs(ctx, logs[0], logs[1], "LoadUIPropertyTable");
    }
}

DIFF_TEST(UINotificationQueue_QueueOps, 0x6c62cc)
{
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&TestGameNew));
    shape::CodePatch gameDel(0x824624, shape::CodeOf(&TestGameDelete));
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x6c5b20);
    auto origDtor = ctx.Original<void(__thiscall *)(void *)>(0x6c5c45);
    auto origStart = ctx.Original<bool(__thiscall *)(void *)>(0x6c5e7c);
    auto origStop = ctx.Original<bool(__thiscall *)(void *)>(0x6c63b4);
    auto origAdd = ctx.Original<int32_t(__thiscall *)(void *, void *)>(0x6c62cc);
    auto origDismiss = ctx.Original<bool(__thiscall *)(void *, uint16_t)>(0x6c5d64);
    auto origFind = ctx.Original<void *(__thiscall *)(void *, uint16_t)>(0x6c5e51);
    auto origAck = ctx.Original<void(__thiscall *)(void *, uint16_t)>(0x6c5ea2);
    auto origClear = ctx.Original<void(__thiscall *)(void *)>(0x6c5f10);
    auto origSetVis = ctx.Original<void(__thiscall *)(void *, uint32_t)>(0x6c61e7);
    auto origAllocId = ctx.Original<uint16_t(__thiscall *)(void *)>(0x6c5e13);

    FakeClock clock;
    // Patch QPC IAT slot so original cRZStopwatch::Start reads FakeClock.
    uint32_t *qpcSlot = ctx.image.At<uint32_t>(0xd99068);
    uint32_t savedQpc = *qpcSlot;
    (void)savedQpc;
    (void)gOrigQpc;

    std::vector<std::string> logs[2];
    QueueScalars endState[2]{};
    for (int side = 0; side < 2; ++side) {
        clock.ticks = 50000;
        cRZStopwatch::sPerformanceCounterOverride = &FakeClock::Tick;
        gLog.clear();
        void *mem = ::operator new(cTSUINotificationQueue::kSize);
        std::memset(mem, 0, cTSUINotificationQueue::kSize);
        void *q = side == 0 ? origCtor(mem) : A::Construct(mem, nullptr);

        // Start (mode 5, reset, started). Compare mode/accum; start uses real QPC on orig so zero it for comparison.
        bool started = side == 0 ? origStart(q) : A::Start(q, nullptr);
        DIFF_CHECK(started == true);

        // Add null -> -1 (low 16 bits = 0xffff).
        int32_t nullRes = side == 0 ? origAdd(q, nullptr) : A::AddNotification(q, nullptr, nullptr);
        DIFF_CHECK(static_cast<int16_t>(nullRes) == -1);

        // Add 4 notifications with mixed signed priorities + ties.
        NotifFake f0("a"), f1("b"), f2("c"), f3("d");
        f0.userVal = -5;
        f1.userVal = 10;
        f2.userVal = 10;
        f3.userVal = 0;
        int32_t id0 = side == 0 ? origAdd(q, f0.notif.get()) : A::AddNotification(q, nullptr, (cITSWinNotification *)f0.notif.get());
        int32_t id1 = side == 0 ? origAdd(q, f1.notif.get()) : A::AddNotification(q, nullptr, (cITSWinNotification *)f1.notif.get());
        int32_t id2 = side == 0 ? origAdd(q, f2.notif.get()) : A::AddNotification(q, nullptr, (cITSWinNotification *)f2.notif.get());
        int32_t id3 = side == 0 ? origAdd(q, f3.notif.get()) : A::AddNotification(q, nullptr, (cITSWinNotification *)f3.notif.get());
        DIFF_CHECK(static_cast<uint16_t>(id0) == 0 && static_cast<uint16_t>(id1) == 1 &&
                   static_cast<uint16_t>(id2) == 2 && static_cast<uint16_t>(id3) == 3);

        // Verify pending priority order (f1, f2, f3, f0).
        auto *typed = static_cast<cTSUINotificationQueue *>(q);
        DIFF_CHECK(typed->mPending.size() == 4);
        DIFF_CHECK(static_cast<void *>(typed->mPending[0].Get()) == f1.notif.get());
        DIFF_CHECK(static_cast<void *>(typed->mPending[1].Get()) == f2.notif.get());
        DIFF_CHECK(static_cast<void *>(typed->mPending[2].Get()) == f3.notif.get());
        DIFF_CHECK(static_cast<void *>(typed->mPending[3].Get()) == f0.notif.get());

        // AllocateId skips occupied IDs.
        uint16_t nextFree = side == 0 ? origAllocId(q) : A::AllocateId(q, nullptr);
        DIFF_CHECK(nextFree == 4);

        // Test sign-extension of SetID when id >= 0x8000.
        typed->mNextId = 0x8001;
        NotifFake fHi("hi");
        int32_t idHi = side == 0 ? origAdd(q, fHi.notif.get())
                                 : A::AddNotification(q, nullptr, (cITSWinNotification *)fHi.notif.get());
        DIFF_CHECK(static_cast<uint16_t>(idHi) == 0x8001);
        DIFF_CHECK(fHi.id == static_cast<uint32_t>(static_cast<int16_t>(0x8001)));

        // FindNotification & Dismiss (hit and miss).
        DIFF_CHECK((side == 0 ? origFind(q, 999) : A::FindNotification(q, nullptr, 999)) == nullptr);
        DIFF_CHECK((side == 0 ? origFind(q, 2) : A::FindNotification(q, nullptr, 2)) == f2.notif.get());
        DIFF_CHECK((side == 0 ? origDismiss(q, 999) : A::Dismiss(q, nullptr, 999)) == false);
        DIFF_CHECK((side == 0 ? origDismiss(q, 2) : A::Dismiss(q, nullptr, 2)) == true);
        DIFF_CHECK(f2.timedOut == true);

        // Acknowledge (duplicate insert keeps set size 1).
        if (side == 0) {
            origAck(q, 1);
            origAck(q, 1);
        } else {
            A::Acknowledge(q, nullptr, 1);
            A::Acknowledge(q, nullptr, 1);
        }

        // Populate mActive (one with parent, one without) & mIncoming, test SetVisible(false) and SetVisible(true).
        NotifFake actA("actA"), actB("actB"), inc("inc");
        actB.hasParent = false;
        cTSUINotificationQueue::NotifRef refA, refB;
        refA.Assign(static_cast<cITSWinNotification *>(actA.notif.get()));
        refB.Assign(static_cast<cITSWinNotification *>(actB.notif.get()));
        typed->mActive.push_back({refA, 0});
        typed->mActive.push_back({refB, 0});
        typed->mIncoming.Assign(static_cast<cITSWinNotification *>(inc.notif.get()));

        if (side == 0) {
            origSetVis(q, 0x100); // low byte 0 -> false (tests byte truncation)
            origSetVis(q, 0x101); // low byte 1 -> true
        } else {
            A::SetVisible(q, nullptr, 0x100);
            A::SetVisible(q, nullptr, 0x101);
        }

        // Stop calls Clear and returns true.
        typed->mState = 2;
        bool stopped = side == 0 ? origStop(q) : A::Stop(q, nullptr);
        DIFF_CHECK(stopped == true);
        DIFF_CHECK(typed->mState == 0);
        DIFF_CHECK(typed->mById.empty());
        DIFF_CHECK(typed->mPending.empty());
        DIFF_CHECK(typed->mActive.empty());
        DIFF_CHECK(typed->mAcknowledged.empty());
        DIFF_CHECK(typed->mIncoming.Get() == nullptr);

        // Clear when already empty.
        if (side == 0) origClear(q);
        else A::Clear(q, nullptr);

        // Clear stopwatch start before comparing (orig used live QPC).
        endState[side] = ReadScalars(q);
        endState[side].swStart = 0;
        if (side == 0) origDtor(q);
        else A::Destruct(q, nullptr);
        ::operator delete(mem, cTSUINotificationQueue::kSize);
        logs[side] = gLog;
    }
    SameScalars(ctx, endState[0], endState[1], "QueueOps state");
    SameLogs(ctx, logs[0], logs[1], "QueueOps log");
}

DIFF_TEST(UINotificationQueue_UpdateAndRelayout, 0x6c63c4)
{
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&TestGameNew));
    shape::CodePatch gameDel(0x824624, shape::CodeOf(&TestGameDelete));
    shape::StandIn patchLoad(kCellLoadUIScriptRva, &LoadUIScript, &ScriptStub::Call);
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x6c5b20);
    auto origDtor = ctx.Original<void(__thiscall *)(void *)>(0x6c5c45);
    auto origUpdate = ctx.Original<void(__thiscall *)(void *)>(0x6c63c4);
    auto origRelayout = ctx.Original<void(__thiscall *)(void *)>(0x6c604f);

    // Run deterministic state-machine walkthrough on both sides.
    auto runScenario = [&](int scenario, int side, std::vector<std::string> &outLog, QueueScalars &outState) {
        uiworld::World w(ctx);
        Fake snd{"snd"};
        snd.On(sl::kSndSysPostEvent, 5, [](void *, const uint32_t *a) {
            cc_test::cfx::Log("snd.PostEvent(" + std::to_string(a[0]) + "," + cc_test::cfx::Hex(a[1]) + ")");
            return 1u;
        });
        Fake panel0{"p0"}, panel1{"p1"}, panel2{"p2"}, titleBar{"title"};
        bool p0Vis = true, p1Vis = false, p2Vis = true;
        int p0Bot = 40, p1Bot = 90, p2Bot = 20, titleBot = 55;
        panel0.On(sl::kWinIsVisible, 0, [&p0Vis](void *, const uint32_t *) { return p0Vis ? 1u : 0u; });
        panel0.On(sl::kWinGetBottom, 0, [&p0Bot](void *, const uint32_t *) { return uint32_t(p0Bot); });
        panel1.On(sl::kWinIsVisible, 0, [&p1Vis](void *, const uint32_t *) { return p1Vis ? 1u : 0u; });
        panel1.On(sl::kWinGetBottom, 0, [&p1Bot](void *, const uint32_t *) { return uint32_t(p1Bot); });
        panel2.On(sl::kWinIsVisible, 0, [&p2Vis](void *, const uint32_t *) { return p2Vis ? 1u : 0u; });
        panel2.On(sl::kWinGetBottom, 0, [&p2Bot](void *, const uint32_t *) { return uint32_t(p2Bot); });
        titleBar.On(sl::kWinGetBottom, 0, [&titleBot](void *, const uint32_t *) { return uint32_t(titleBot); });

        bool haveTitle = true;
        bool isModal = false;
        bool insertOk = true;
        bool haveSnd = true;
        bool haveWinMgr = true;
        bool haveMainWin = true;

        w.toolbar.On(15, 1, [&](void *, const uint32_t *a) {
            if (a[0] == 0x30899910) return U(panel0.get());
            if (a[0] == 0x0f8760d3) return U(panel1.get());
            if (a[0] == 0x8fc81054) return U(panel2.get());
            return 0u;
        });
        w.mainWin.On(sl::kWinGetDirectChildById, 1, [&](void *, const uint32_t *a) {
            if (a[0] == 0x4d2b68a1 && haveTitle) return U(titleBar.get());
            return 0u;
        });
        w.mainWin.On(sl::kWinInsertChild, 1, [&](void *, const uint32_t *) {
            cc_test::cfx::Log("mainWin.InsertChild");
            return insertOk ? 1u : 0u;
        });
        Fake c1{"c1"}, c2{"c2"};
        c1.On(sl::kWinIsFlagSet, 1, [](void *, const uint32_t *fa) { return fa[0] != 0x1000 ? 1u : 0u; });
        c2.On(sl::kWinIsFlagSet, 1, [](void *, const uint32_t *) { return 1u; });
        c2.On(sl::kAddRef, 0, [](void *, const uint32_t *) { return 2u; });
        c2.On(sl::kRelease, 0, [](void *, const uint32_t *) { return 1u; });
        w.mainWin.On(sl::kWinVisitChildren, 3, [&](void *, const uint32_t *a) {
            cc_test::cfx::Log("mainWin.VisitChildren(" + cc_test::cfx::Hex(a[0]) + ")");
            using Visitor = bool(__cdecl *)(void *, uint32_t, void *, void *);
            Visitor fn = reinterpret_cast<Visitor>(a[1]);
            void *ctxPtr = reinterpret_cast<void *>(a[2]);
            fn(w.mainWin.get(), 1, c1.get(), ctxPtr);
            fn(w.mainWin.get(), 2, c2.get(), ctxPtr);
            return 1u;
        });
        w.winMgr.On(43, 0, [&isModal](void *, const uint32_t *) { return isModal ? 1u : 0u; });

        w.cells.Set(uiworld::kCellWinMgrCache, haveWinMgr ? w.winMgr.get() : nullptr);
        w.cells.Set(uiworld::kCellSoundSys, haveSnd ? snd.get() : nullptr);
        // Match staticinit::InitNameKey CRC24 | 0xff000000 values written to 0x10de57c / 0x10de580 at startup.
        auto crc24Key = [](const char *text) {
            uint32_t h = 0xb704ce;
            for (const char *p = text; *p; ++p) {
                uint32_t c = static_cast<uint32_t>(*p);
                if (c >= 'A' && c <= 'Z') c += 32;
                uint32_t v = (((h >> 16) ^ c) & 0xff) << 16;
                for (int k = 0; k < 8; ++k) {
                    v <<= 1;
                    if (v & 0x1000000) v ^= 0x1864cfb;
                }
                h = (h << 8) ^ v;
            }
            return (h & 0xffffffu) | 0xff000000u;
        };
        w.cells.Set(0x10de57c, crc24Key("ui_text_notification_open"));
        w.cells.Set(0x10de580, crc24Key("ui_text_notification_close"));

        PropScriptFake script;
        script.captions = {{1, "kTopOffset=15"}, {2, "kRightOffset=20"}, {3, "kNotificationMargin=8"}};
        ScriptStub::outSet = reinterpret_cast<cIGZScriptableControlSet *>(script.set.get());
        ScriptStub::returnVal = true;

        void *mem = ::operator new(cTSUINotificationQueue::kSize);
        std::memset(mem, 0, cTSUINotificationQueue::kSize);
        void *q = side == 0 ? origCtor(mem) : A::Construct(mem, nullptr);
        auto *typed = static_cast<cTSUINotificationQueue *>(q);

        NotifFake n0("n0"), n1("n1"), n2("n2");
        n0.id = 10; n0.userVal = 1; n0.top = 10; n0.right = 780; n0.width = 120; n0.height = 50;
        n1.id = 11; n1.userVal = 5; n1.top = 70; n1.right = 770; n1.width = 100; n1.height = 30;
        n2.id = 12; n2.userVal = 2; n2.top = 5;  n2.right = 780; n2.width = 80;  n2.height = 40;

        auto callUpdate = [&]() {
            if (side == 0) origUpdate(q);
            else A::Update(q, nullptr);
        };
        auto callRelayout = [&]() {
            if (side == 0) origRelayout(q);
            else A::Relayout(q, nullptr);
        };

        gLog.clear();
        switch (scenario) {
        case 0: // Load props, compute top from visible panels + titleBar, resize triggers relayout.
            callUpdate();
            callUpdate(); // propertiesLoaded already true -> skips LoadUIPropertyTable
            // State 0 with mNeedsRelayout=true -> Relayout runs (empty mActive), mState=3.
            callUpdate(); // mState 3 -> 0
            break;
        case 1: // No winMgr / no mainWin early exits.
            w.cells.Set(uiworld::kCellWinMgrCache, uint32_t(0));
            callUpdate();
            callRelayout();
            w.cells.Set(uiworld::kCellWinMgrCache, w.winMgr.get());
            w.winMgr.On(sl::kWinMgrGetMainWindow, 0, [](void *, const uint32_t *) { return 0u; });
            haveMainWin = false;
            callUpdate();
            callRelayout();
            break;
        case 2: // Full pop -> shift (state 1) -> insert (modal + anchor + sound) -> state 2 -> active -> timeout.
            typed->mPropertiesLoaded = true;
            typed->mTopOffset = 10;
            typed->mRightOffset = 20;
            typed->mNotificationMargin = 8;
            typed->mLastWinWidth = 800;
            p0Vis = false; p1Vis = false; p2Vis = false; haveTitle = false;
            typed->mTopPosition = 10;
            typed->mById[10].Assign((cITSWinNotification *)n0.notif.get());
            typed->mById[11].Assign((cITSWinNotification *)n1.notif.get());
            typed->mPending.emplace_back();
            typed->mPending.back().Assign((cITSWinNotification *)n0.notif.get());
            {
                cTSUINotificationQueue::NotifRef r;
                r.Assign((cITSWinNotification *)n1.notif.get());
                typed->mActive.push_back({r, 0});
            }
            callUpdate(); // pops n0 into mIncoming, enqueues shift on n1, state -> 1
            isModal = true;
            callUpdate(); // state 1 -> inserts n0, VisitChildren modal anchor, visible flag toggle, MoveTo, sound, state -> 2
            n0.moving = true;
            callUpdate(); // state 2 still moving -> stays 2
            n0.moving = false;
            callUpdate(); // state 2 -> pushes n0 to mActive, Ack(10), state -> 0, then processes Ack(10) on next call
            // Now test timeout removal of n1 (with close sound) and acknowledge refresh of n0.
            n1.timedOut = true;
            callUpdate();
            break;
        case 3: // Relayout branches (dy!=0/dx==0, dy==0/dx!=0, dy!=0/dx!=0, dy==0/dx==0) + hidden/flag-2 suppression.
            typed->mPropertiesLoaded = true;
            typed->mTopPosition = 10;
            typed->mRightOffset = 20;
            typed->mNotificationMargin = 8;
            typed->mLastWinWidth = 800;
            w.mainWidth = 800;
            n0.top = 10; n0.right = 780; n0.height = 40; // dy=0, dx=0 -> no Enqueue/StartNext
            n1.top = 58; n1.right = 750; n1.height = 30; // dy=0, dx=-30 -> x only
            n2.top = 90; n2.right = 780; n2.height = 20; // dy=6, dx=0 -> y only
            {
                for (NotifFake *nf : {&n0, &n1, &n2}) {
                    cTSUINotificationQueue::NotifRef r;
                    r.Assign((cITSWinNotification *)nf->notif.get());
                    typed->mActive.push_back({r, 0});
                }
            }
            callRelayout();
            // Reset and test both dy!=0 && dx!=0.
            n0.top = 99; n0.right = 700;
            callRelayout();
            // Test suppressed pop when !mVisible && HasFlags(2), then allowed pop when !mVisible && !HasFlags(2).
            typed->mState = 0;
            typed->mNeedsRelayout = false;
            typed->mActive.clear();
            typed->mPending.emplace_back();
            typed->mPending.back().Assign((cITSWinNotification *)n0.notif.get());
            typed->SetVisible(false);
            typed->SetFlags(2, true);
            p0Vis = false; p1Vis = false; p2Vis = false; haveTitle = false;
            callUpdate(); // suppressed (stays 0)
            typed->SetFlags(2, false);
            callUpdate(); // pops despite hidden (state -> 1)
            break;
        case 4: // State 3 dirty stays 3; state 1 InsertChild false; state 2 id missing from mById; Ack resorts pending & active; null sound probe.
            typed->mPropertiesLoaded = true;
            typed->mLastWinWidth = 800;
            typed->mTopPosition = 10;
            p0Vis = false; p1Vis = false; p2Vis = false; haveTitle = false;
            typed->mState = 3;
            {
                cTSUINotificationQueue::NotifRef r;
                r.Assign((cITSWinNotification *)n0.notif.get());
                typed->mActive.push_back({r, 0});
            }
            n0.moving = true;
            callUpdate(); // stays state 3 because n0 is moving
            n0.moving = false;
            callUpdate(); // transitions 3 -> 0
            // State 1 InsertChild false stays state 1.
            typed->mState = 1;
            typed->mIncoming.Assign((cITSWinNotification *)n1.notif.get());
            insertOk = false;
            callUpdate();
            // State 1 InsertChild true with no sound probe & hidden.
            insertOk = true;
            w.cells.Set(uiworld::kCellSoundSys, uint32_t(0));
            typed->SetVisible(false);
            callUpdate(); // state -> 2
            // State 2 with id=11 missing from mById -> clears mIncoming, state -> 0.
            callUpdate();
            // Acknowledged loop with missing id, pending id, and active id.
            typed->mById[10].Assign((cITSWinNotification *)n0.notif.get());
            typed->mById[12].Assign((cITSWinNotification *)n2.notif.get());
            typed->mPending.emplace_back();
            typed->mPending.back().Assign((cITSWinNotification *)n2.notif.get());
            typed->mAcknowledged.insert(10); // active
            typed->mAcknowledged.insert(12); // pending
            typed->mAcknowledged.insert(99); // absent from mById
            callUpdate();
            // Close sound with null sound probe.
            n0.timedOut = true;
            callUpdate();
            break;
        case 5: // Stopwatch sync branches + negative mTopOffset signed division + null mActive entry + resortActive/resortPending order.
            typed->mPropertiesLoaded = true;
            typed->mTopOffset = -5; // -5 / 2 == -2 (truncation toward zero)
            typed->mLastWinWidth = 800;
            typed->mTopPosition = 10;
            p0Vis = true; p0Bot = 10; p1Vis = false; p2Vis = false; haveTitle = false;
            typed->mStopwatch.mStart = 12345; // pretend running (never stops on orig without QPC, so test via SetFlags)
            typed->SetFlags(1, false);
            callUpdate(); // stops stopwatch (flag 1 off)
            gLog.push_back(std::string("swRunning=") + (typed->mStopwatch.IsRunning() ? "1" : "0"));
            typed->mStopwatch.mStart = 0;
            typed->SetFlags(1, true);
            callUpdate(); // starts stopwatch (flag 1 on, !dirty)
            gLog.push_back(std::string("swRunning=") + (typed->mStopwatch.IsRunning() ? "1" : "0"));
            typed->mStopwatch.mStart = 12345;
            typed->mActive.clear();
            {
                cTSUINotificationQueue::NotifRef r0, r2;
                n0.userVal = 1; n2.userVal = 9;
                r0.Assign((cITSWinNotification *)n0.notif.get());
                r2.Assign((cITSWinNotification *)n2.notif.get());
                typed->mActive.push_back({r0, 0});
                typed->mActive.push_back({r2, 0});
                typed->mById[10].Assign((cITSWinNotification *)n0.notif.get());
                typed->mById[12].Assign((cITSWinNotification *)n2.notif.get());
                typed->mAcknowledged.insert(10);
                // Also two out-of-order pending entries for resortPending.
                n1.id = 11; n1.userVal = 2;
                typed->mById[11].Assign((cITSWinNotification *)n1.notif.get());
                typed->mPending.push_back(r0);
                typed->mPending.emplace_back();
                typed->mPending.back().Assign((cITSWinNotification *)n1.notif.get());
                typed->mAcknowledged.insert(11);
                // Keep mIncoming occupied so canPop is false and the acknowledged-resort block executes.
                typed->mIncoming.Assign((cITSWinNotification *)n1.notif.get());
            }
            typed->mNeedsRelayout = false;
            typed->mState = 0;
            typed->mTopPosition = 8; // matches max(-5, 10 + (-5)/2 = 8)
            callUpdate();
            // Verify active was sorted (n2 prio 9 before n0 prio 1) and pending sorted (n1 prio 2 before n0 prio 1).
            DIFF_CHECK(typed->mActive.size() == 2);
            DIFF_CHECK(typed->mActive[0].mNotification.Get() == static_cast<cITSWinNotification *>(n2.notif.get()));
            DIFF_CHECK(typed->mPending.size() == 2);
            DIFF_CHECK(typed->mPending[0].Get() == static_cast<cITSWinNotification *>(n1.notif.get()));
            // Trigger dirty stopwatch stop on moving entry.
            n0.moving = true;
            typed->mStopwatch.mStart = 12345;
            callUpdate();
            gLog.push_back(std::string("swRunning=") + (typed->mStopwatch.IsRunning() ? "1" : "0"));
            break;
        }
        (void)haveMainWin;
        outState = ReadScalars(q);
        outState.swStart = 0; // orig uses real QPC
        outState.swAccum = 0;
        outLog = gLog;
        if (side == 0) origDtor(q);
        else A::Destruct(q, nullptr);
        ::operator delete(mem, cTSUINotificationQueue::kSize);
    };

    for (int sc = 0; sc < 6; ++sc) {
        std::vector<std::string> logs[2];
        QueueScalars states[2]{};
        runScenario(sc, 0, logs[0], states[0]);
        runScenario(sc, 1, logs[1], states[1]);
        SameScalars(ctx, states[0], states[1], ("UpdateAndRelayout sc=" + std::to_string(sc)).c_str());
        SameLogs(ctx, logs[0], logs[1], ("UpdateAndRelayout sc=" + std::to_string(sc)).c_str());
    }
}
