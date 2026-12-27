// Differential tests for cTSUINotificationService (src/ui/cTSUINotificationService.h / .cpp).
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ui_world_fx.h"
#include "vt_pairs.h"

#include "gz/cIGZMessage2Standard.h"
#include "rz/StaticGetters.h" // GZCOM
#include "rz/cRZString.h"
#include "ui/cTSUINotificationQueue.h"
#include "ui/cTSUINotificationService.h"
#include "ui/cTSWinNotification.h"

#include <cstdint>
#include <cstring>
#include <new>
#include <string>
#include <vector>

namespace {

using cc_test::cfx::Fake;
using cc_test::cfx::gLog;
using uiworld::Cells;
using uiworld::World;
namespace sl = uiworld::slot;

constexpr auto U = &World::U;

#define DIFF_CHECK(cond)                                                               \
    do {                                                                               \
        if (!(cond)) ctx.Fail("check failed at line %d: %s", __LINE__, #cond);         \
    } while (0)

constexpr uint32_t kSvcVT = 0xdec8dc;
constexpr uint32_t kSvcFaceVT = 0xdec8fc;
constexpr uint32_t kSvcMsgVT = 0xdec930;

// GZCOM() reads director from 0x10c9378 -> slot 12 (returns cIGZCOM*), and MessageIdSet queries 0x10f5198.
constexpr uint32_t kCellDirector = 0x10c9378;
constexpr uint32_t kCellMsgService = 0x10f5198;

const vtpair::Entry kSvcVtPairs[] = {
    {"cTSUINotificationService", kSvcVT, &cTSUINotificationService::OwnVTable},
    {"cTSUINotificationService_service", kSvcFaceVT, &cTSUINotificationService::OwnServiceVTable},
    {"cTSUINotificationService_msg", kSvcMsgVT, &cTSUINotificationService::OwnMessageTargetVTable},
};
REGISTER_VT_PAIRS(kSvcVtPairs);

namespace A = cTSUINotificationServiceAdapters;

struct SvcState {
    uint32_t refCount;
    void *strategy;
    uint32_t msgIdCount;
    std::vector<uint32_t> msgIds;
};

SvcState ReadState(const void *obj)
{
    SvcState s{};
    const auto *b = static_cast<const uint8_t *>(obj);
    std::memcpy(&s.refCount, b + 0x04, 4);
    std::memcpy(&s.strategy, b + 0x10, 4);
    std::memcpy(&s.msgIdCount, b + 0x18, 4);
    const auto *svc = static_cast<const cTSUINotificationService *>(obj);
    for (uint32_t id : svc->mMessageIds) s.msgIds.push_back(id);
    return s;
}

void WritePtr(uint32_t addr, void *value)
{
    std::memcpy(reinterpret_cast<void *>(addr), &value, sizeof(value));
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

// Helper fakes for GZCOM, strategy, notifications, text notifications, and messages.
struct SvcWorld {
    Cells cells;
    Fake framework{"framework"};
    Fake com{"com"};
    Fake msgSrvHolder{"msgSrvHolder"};
    Fake msgSrv{"msgSrv"};
    Fake strategy{"strategy"};
    Fake notif{"notif"};
    Fake textWin{"textWin"};
    Fake msg{"msg"};
    Fake stdMsg{"stdMsg"};

    bool comQueueOk = true;
    bool comTextOk = true;
    bool textLoadOk = true;
    bool textSetOk = true;
    bool notifQiOk = true;
    bool stratHasNotif = true;
    bool dismissRet = true;
    uint32_t addRet = 0x1234;
    uint32_t notifTimeout = 5000;
    uint32_t notifPriority = 3;
    std::string existingText = "Old:";
    bool msgQiOk = true;
    uint32_t msgType = cTSUINotificationService::kMsgSetPaused;
    uint32_t msgData1 = 0;

    uiworld::RefTracker refs;

    explicit SvcWorld(difftest::Context &ctx) : cells(ctx)
    {
        for (Fake *f : {&strategy, &notif, &textWin, &msg, &stdMsg, &msgSrvHolder, &msgSrv}) {
            refs.Track(*f);
        }
        framework.On(12, 0, [this](void *, const uint32_t *) { return U(com.get()); });
        framework.On(5, 3, [this](void *, const uint32_t *a) {
            refs.Bump(msgSrv);
            WritePtr(a[2], msgSrv.get());
            return 1u;
        });
        com.On(3, 3, [this](void *, const uint32_t *a) {
            cc_test::cfx::Log("com.GetClassObject(" + cc_test::cfx::Hex(a[0]) + "," + cc_test::cfx::Hex(a[1]) + ")");
            if (a[0] == cITSUINotificationQueue::kClassId && a[1] == cITSUINotificationPresentationStrategy::kIid &&
                comQueueOk) {
                refs.Bump(strategy);
                WritePtr(a[2], strategy.get());
                return 1u;
            }
            if (a[0] == cITSWinTextNotification::kClassId && a[1] == cITSWinTextNotification::kIid && comTextOk) {
                refs.Bump(textWin);
                WritePtr(a[2], textWin.get());
                return 1u;
            }
            WritePtr(a[2], nullptr);
            return 0u;
        });
        // ServiceHolder::QueryFromService for MessageIdSet queries 0x10f5198 -> slot 0 QI -> msgSrv.
        msgSrvHolder.On(sl::kQueryInterface, 2, [this](void *, const uint32_t *a) {
            refs.Bump(msgSrv);
            WritePtr(a[1], msgSrv.get());
            return 1u;
        });
        msgSrv.On(sl::kMsgServerAddNotification, 2, [](void *, const uint32_t *a) {
            cc_test::cfx::Log("msgSrv.Add(" + cc_test::cfx::Hex(a[1]) + ")");
            return 1u;
        });
        msgSrv.On(sl::kMsgServerRemoveNotification, 2, [](void *, const uint32_t *a) {
            cc_test::cfx::Log("msgSrv.Remove(" + cc_test::cfx::Hex(a[1]) + ")");
            return 1u;
        });

        strategy.On(3, 0, [](void *, const uint32_t *) { cc_test::cfx::Log("strategy.Start"); return 1u; });
        strategy.On(4, 0, [](void *, const uint32_t *) { cc_test::cfx::Log("strategy.Update"); return 0u; });
        strategy.On(5, 0, [](void *, const uint32_t *) { cc_test::cfx::Log("strategy.Stop"); return 1u; });
        strategy.On(6, 2, [](void *, const uint32_t *a) {
            cc_test::cfx::Log("strategy.SetFlags(" + std::to_string(a[0]) + "," + std::to_string(a[1] & 0xff) + ")");
            return 0u;
        });
        strategy.On(8, 1, [this](void *, const uint32_t *) {
            cc_test::cfx::Log("strategy.AddNotification");
            return addRet;
        });
        strategy.On(9, 1, [this](void *, const uint32_t *a) {
            cc_test::cfx::Log("strategy.Dismiss(" + std::to_string(uint16_t(a[0])) + ")");
            return dismissRet ? 1u : 0u;
        });
        strategy.On(10, 1, [this](void *, const uint32_t *a) {
            cc_test::cfx::Log("strategy.Find(" + std::to_string(uint16_t(a[0])) + ")");
            return stratHasNotif ? U(notif.get()) : 0u;
        });
        strategy.On(11, 1, [](void *, const uint32_t *a) {
            cc_test::cfx::Log("strategy.Ack(" + std::to_string(uint16_t(a[0])) + ")");
            return 0u;
        });
        strategy.On(12, 0, [](void *, const uint32_t *) { cc_test::cfx::Log("strategy.Clear"); return 0u; });
        strategy.On(13, 1, [](void *, const uint32_t *a) {
            cc_test::cfx::Log("strategy.SetVisible(" + std::to_string(a[0] & 0xff) + ")");
            return 0u;
        });

        notif.On(sl::kQueryInterface, 2, [this](void *, const uint32_t *a) {
            cc_test::cfx::Log("notif.QI(" + cc_test::cfx::Hex(a[0]) + ")");
            if (a[0] == cITSWinTextNotification::kIid && notifQiOk) {
                refs.Bump(textWin);
                WritePtr(a[1], textWin.get());
                return 1u;
            }
            WritePtr(a[1], nullptr);
            return 0u;
        });
        notif.On(9, 0, [this](void *, const uint32_t *) { return notifPriority; });
        notif.On(10, 1, [this](void *, const uint32_t *a) {
            cc_test::cfx::Log("notif.SetPriority(" + std::to_string(a[0]) + ")");
            notifPriority = a[0];
            return 0u;
        });
        notif.On(11, 1, [this](void *, const uint32_t *a) {
            cc_test::cfx::Log("notif.SetTimeout(" + std::to_string(a[0]) + ")");
            notifTimeout = a[0];
            return 0u;
        });
        notif.On(12, 0, [this](void *, const uint32_t *) { return notifTimeout; });
        notif.On(13, 2, [](void *, const uint32_t *a) {
            cc_test::cfx::Log("notif.SetPair(" + std::to_string(a[0]) + "," + std::to_string(a[1]) + ")");
            return 0u;
        });

        textWin.On(3, 0, [this](void *, const uint32_t *) { return U(notif.get()); });
        textWin.On(4, 1, [this](void *, const uint32_t *a) {
            cc_test::cfx::Log("textWin.LoadLayout(" + cc_test::cfx::Hex(a[0]) + ")");
            return textLoadOk ? 1u : 0u;
        });
        textWin.On(5, 1, [this](void *, const uint32_t *a) {
            auto *out = reinterpret_cast<cIGZString *>(a[0]);
            out->FromChar(existingText.c_str(), static_cast<uint32_t>(existingText.size()));
            cc_test::cfx::Log("textWin.GetText");
            return 0u;
        });
        textWin.On(6, 3, [this](void *, const uint32_t *a) {
            const auto *s = reinterpret_cast<const cIGZString *>(a[0]);
            cc_test::cfx::Log("textWin.SetContent(" + std::string(s ? s->ToChar() : "") + "," +
                              cc_test::cfx::Hex(a[1]) + "," + std::to_string(a[2]) + ")");
            return textSetOk ? 1u : 0u;
        });

        msg.On(sl::kQueryInterface, 2, [this](void *, const uint32_t *a) {
            if (a[0] == cIGZMessage2Standard::kIid && msgQiOk) {
                refs.Bump(stdMsg);
                WritePtr(a[1], stdMsg.get());
                return 1u;
            }
            WritePtr(a[1], nullptr);
            return 0u;
        });
        stdMsg.On(4, 0, [this](void *, const uint32_t *) { return msgType; });
        stdMsg.On(9, 0, [this](void *, const uint32_t *) { return msgData1; });

        cells.Set(kCellDirector, framework.get());
        cells.Set(kCellMsgService, msgSrv.get());
        gLog.clear();
    }
};

static inline cIGZCOM *gActiveCom = nullptr;
cIGZCOM *__cdecl StandCom() { return gActiveCom; }

} // namespace

// 4-way populated cross-side lifetime test for cTSUINotificationService.
DIFF_TEST(UINotificationService_CrossSidePopulated, 0x6c22cc)
{
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x6c22cc);
    auto origDtor = ctx.Original<void(__thiscall *)(void *)>(0x6c235f);

    std::vector<std::string> logs[4];
    for (int mode = 0; mode < 4; ++mode) {
        const bool origBuild = (mode == 0 || mode == 1);
        const bool origTear = (mode == 0 || mode == 2);
        Fake strat{"strat"};
        uiworld::CountRefs(strat);
        gLog.clear();
        gLog.reserve(64);
        difftest::AllocationCounter heap;
        void *mem = ::operator new(cTSUINotificationService::kSize);
        std::memset(mem, 0, cTSUINotificationService::kSize);
        void *svc = origBuild ? origCtor(mem) : A::Construct(mem, nullptr);
        auto *typed = static_cast<cTSUINotificationService *>(svc);
        typed->mStrategy.Assign(static_cast<cITSUINotificationPresentationStrategy *>(strat.get()));
        typed->mMessageIds.insert(0x1111);
        typed->mMessageIds.insert(0x2222);

        gLog.clear();
        if (origTear) origDtor(svc);
        else A::Destruct(svc, nullptr);
        ::operator delete(mem, cTSUINotificationService::kSize);
        heap.Stop();
        logs[mode] = gLog;
        DIFF_CHECK(heap.Blocks() == 0);
        DIFF_CHECK(heap.Bytes() == 0);
    }
    for (int mode = 1; mode < 4; ++mode) {
        SameLogs(ctx, logs[0], logs[mode], mode == 1 ? "orig->ours" : (mode == 2 ? "ours->orig" : "ours->ours"));
    }
}

DIFF_TEST(UINotificationService_AllMethods, 0x6c24de)
{
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x6c22cc);
    auto origDelDtor = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x6c23b1);
    auto origQI = ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(0x6c262e);
    auto origInit = ctx.Original<bool(__thiscall *)(void *)>(0x6c24de);
    auto origShutdown = ctx.Original<bool(__thiscall *)(void *)>(0x6c281e);
    auto origTick = ctx.Original<bool(__thiscall *)(void *, uint32_t)>(0x6c261d);
    auto origCreate = ctx.Original<int16_t(__thiscall *)(void *, uint32_t, const cIGZString *, void *, uint32_t)>(0x6c2755);
    auto origUpdate = ctx.Original<bool(__thiscall *)(void *, uint16_t, const cIGZString *, void *, uint32_t, uint32_t)>(0x6c2534);
    auto origPair = ctx.Original<bool(__thiscall *)(void *, uint16_t, uint32_t, uint32_t)>(0x6c2688);
    auto origTimeout = ctx.Original<bool(__thiscall *)(void *, uint16_t, uint32_t)>(0x6c26fd);
    auto origPriority = ctx.Original<bool(__thiscall *)(void *, uint16_t, uint32_t)>(0x6c26b4);
    auto origDismiss = ctx.Original<bool(__thiscall *)(void *, uint16_t)>(0x6c248a);
    auto origClear = ctx.Original<void(__thiscall *)(void *)>(0x6c267b);
    auto origSetVis = ctx.Original<void(__thiscall *)(void *, uint32_t)>(0x6c2746);
    auto origDoMsg = ctx.Original<bool(__thiscall *)(void *, void *)>(0x6c23d0);

    std::vector<std::string> logs[2];
    SvcState states[2]{};
    cRZString text("Hello!");
    for (int side = 0; side < 2; ++side) {
        SvcWorld w(ctx);
        gActiveCom = reinterpret_cast<cIGZCOM *>(w.com.get());
        shape::StandIn gzcomStandIn(0x1ae18d, &GZCOM, &StandCom);
        gLog.clear();
        void *mem = ::operator new(cTSUINotificationService::kSize);
        std::memset(mem, 0, cTSUINotificationService::kSize);
        void *svc = side == 0 ? origCtor(mem) : A::Construct(mem, nullptr);
        void *face = static_cast<uint8_t *>(svc) + cTSUINotificationService::kServiceFaceOffset;
        void *msgFace = static_cast<uint8_t *>(svc) + cTSUINotificationService::kMessageTargetOffset;
        auto *typed = static_cast<cTSUINotificationService *>(svc);

        // QI tests.
        void *out = nullptr;
        DIFF_CHECK((side == 0 ? origQI(svc, cITSUINotificationService::kIid, nullptr)
                              : A::QueryInterface(svc, nullptr, cITSUINotificationService::kIid, nullptr)) == false);
        DIFF_CHECK((side == 0 ? origQI(svc, cITSUINotificationService::kIid, &out)
                              : A::QueryInterface(svc, nullptr, cITSUINotificationService::kIid, &out)) == true);
        DIFF_CHECK(out == face);
        out = nullptr;
        DIFF_CHECK((side == 0 ? origQI(svc, cITSUIService::kIid, &out)
                              : A::QueryInterface(svc, nullptr, cITSUIService::kIid, &out)) == true);
        DIFF_CHECK(out == svc);
        out = nullptr;
        DIFF_CHECK((side == 0 ? origQI(svc, 0xdeadbeef, &out)
                              : A::QueryInterface(svc, nullptr, 0xdeadbeef, &out)) == false);
        DIFF_CHECK(out == nullptr);

        // Calls with null mStrategy.
        DIFF_CHECK((side == 0 ? origTick(svc, 1) : A::OnTick(svc, nullptr, 1)) == true);
        DIFF_CHECK((side == 0 ? origCreate(face, 1, &text, nullptr, 7)
                              : A::CreateTextNotification(face, nullptr, 1, &text, nullptr, 7)) == -1);
        DIFF_CHECK((side == 0 ? origUpdate(face, 1, &text, nullptr, 7, 0)
                              : A::UpdateTextNotification(face, nullptr, 1, &text, nullptr, 7, 0)) == false);
        DIFF_CHECK((side == 0 ? origPair(face, 1, 2, 3) : A::SetNotificationPair(face, nullptr, 1, 2, 3)) == false);
        DIFF_CHECK((side == 0 ? origTimeout(face, 1, 99) : A::SetNotificationTimeout(face, nullptr, 1, 99)) == false);
        DIFF_CHECK((side == 0 ? origPriority(face, 1, 9) : A::SetNotificationPriority(face, nullptr, 1, 9)) == false);
        DIFF_CHECK((side == 0 ? origDismiss(face, 1) : A::DismissNotification(face, nullptr, 1)) == false);
        if (side == 0) {
            origClear(face);
            origSetVis(face, 0);
            origDoMsg(msgFace, w.msg.get()); // paused msg with null strategy still returns true
        } else {
            A::ClearNotifications(face, nullptr);
            A::SetNotificationsVisible(face, nullptr, 0);
            A::DoMessage(msgFace, nullptr, w.msg.get());
        }

        // Init (queue missing, then queue present, then replacing existing strategy).
        w.comQueueOk = false;
        DIFF_CHECK((side == 0 ? origInit(svc) : A::Init(svc, nullptr)) == true);
        w.comQueueOk = true;
        DIFF_CHECK((side == 0 ? origInit(svc) : A::Init(svc, nullptr)) == true);
        DIFF_CHECK((side == 0 ? origInit(svc) : A::Init(svc, nullptr)) == true);
        DIFF_CHECK(typed->GetStrategy() == reinterpret_cast<cITSUINotificationPresentationStrategy *>(w.strategy.get()));

        // OnTick.
        DIFF_CHECK((side == 0 ? origTick(svc, 5) : A::OnTick(svc, nullptr, 5)) == true);

        // CreateTextNotification branches.
        w.comTextOk = false;
        DIFF_CHECK((side == 0 ? origCreate(face, 0xaa, &text, nullptr, 9)
                              : A::CreateTextNotification(face, nullptr, 0xaa, &text, nullptr, 9)) == -1);
        w.comTextOk = true; w.textLoadOk = false;
        DIFF_CHECK((side == 0 ? origCreate(face, 0xaa, &text, nullptr, 9)
                              : A::CreateTextNotification(face, nullptr, 0xaa, &text, nullptr, 9)) == -1);
        w.textLoadOk = true; w.textSetOk = false;
        DIFF_CHECK((side == 0 ? origCreate(face, 0xaa, &text, nullptr, 9)
                              : A::CreateTextNotification(face, nullptr, 0xaa, &text, nullptr, 9)) == -1);
        w.textSetOk = true; w.addRet = 0x8001;
        DIFF_CHECK((side == 0 ? origCreate(face, 0xaa, &text, reinterpret_cast<void *>(0x55), 9)
                              : A::CreateTextNotification(face, nullptr, 0xaa, &text, reinterpret_cast<void *>(0x55), 9)) ==
                   static_cast<int16_t>(0x8001));

        // UpdateTextNotification branches.
        w.stratHasNotif = false;
        DIFF_CHECK((side == 0 ? origUpdate(face, 3, &text, nullptr, 4, 0)
                              : A::UpdateTextNotification(face, nullptr, 3, &text, nullptr, 4, 0)) == false);
        w.stratHasNotif = true; w.notifQiOk = false;
        DIFF_CHECK((side == 0 ? origUpdate(face, 3, &text, nullptr, 4, 0)
                              : A::UpdateTextNotification(face, nullptr, 3, &text, nullptr, 4, 0)) == false);
        w.notifQiOk = true; w.textSetOk = false;
        DIFF_CHECK((side == 0 ? origUpdate(face, 3, &text, nullptr, 4, 0)
                              : A::UpdateTextNotification(face, nullptr, 3, &text, nullptr, 4, 0)) == false);
        w.textSetOk = true;
        DIFF_CHECK((side == 0 ? origUpdate(face, 3, &text, nullptr, 4, 0x100) // append low byte 0 -> replace
                              : A::UpdateTextNotification(face, nullptr, 3, &text, nullptr, 4, 0x100)) == true);
        DIFF_CHECK((side == 0 ? origUpdate(face, 3, &text, nullptr, 4, 0x101) // append low byte 1 -> append
                              : A::UpdateTextNotification(face, nullptr, 3, &text, nullptr, 4, 0x101)) == true);

        // Pair / Timeout / Priority / Dismiss / Clear / SetVisible.
        w.stratHasNotif = false;
        DIFF_CHECK((side == 0 ? origPair(face, 2, 10, 20) : A::SetNotificationPair(face, nullptr, 2, 10, 20)) == false);
        DIFF_CHECK((side == 0 ? origTimeout(face, 2, 100) : A::SetNotificationTimeout(face, nullptr, 2, 100)) == false);
        DIFF_CHECK((side == 0 ? origPriority(face, 2, 7) : A::SetNotificationPriority(face, nullptr, 2, 7)) == false);
        w.stratHasNotif = true;
        DIFF_CHECK((side == 0 ? origPair(face, 2, 10, 20) : A::SetNotificationPair(face, nullptr, 2, 10, 20)) == true);
        DIFF_CHECK((side == 0 ? origTimeout(face, 2, 5000) : A::SetNotificationTimeout(face, nullptr, 2, 5000)) == true);
        DIFF_CHECK((side == 0 ? origTimeout(face, 2, 8000) : A::SetNotificationTimeout(face, nullptr, 2, 8000)) == true);
        DIFF_CHECK((side == 0 ? origPriority(face, 2, 3) : A::SetNotificationPriority(face, nullptr, 2, 3)) == true);
        DIFF_CHECK((side == 0 ? origPriority(face, 2, 9) : A::SetNotificationPriority(face, nullptr, 2, 9)) == true);
        w.dismissRet = false;
        DIFF_CHECK((side == 0 ? origDismiss(face, 2) : A::DismissNotification(face, nullptr, 2)) == false);
        w.dismissRet = true;
        DIFF_CHECK((side == 0 ? origDismiss(face, 2) : A::DismissNotification(face, nullptr, 2)) == true);
        if (side == 0) {
            origClear(face);
            origSetVis(face, 0x100);
            origSetVis(face, 0x101);
        } else {
            A::ClearNotifications(face, nullptr);
            A::SetNotificationsVisible(face, nullptr, 0x100);
            A::SetNotificationsVisible(face, nullptr, 0x101);
        }

        // DoMessage branches.
        DIFF_CHECK((side == 0 ? origDoMsg(msgFace, nullptr) : A::DoMessage(msgFace, nullptr, nullptr)) == false);
        w.msgQiOk = false;
        DIFF_CHECK((side == 0 ? origDoMsg(msgFace, w.msg.get())
                              : A::DoMessage(msgFace, nullptr, w.msg.get())) == false);
        w.msgQiOk = true;
        for (uint32_t mt : {0x12345678u, cTSUINotificationService::kMsgClearA, cTSUINotificationService::kMsgClearB,
                            cTSUINotificationService::kMsgClearC, cTSUINotificationService::kMsgSetPaused}) {
            w.msgType = mt;
            w.msgData1 = 0;
            bool r0 = side == 0 ? origDoMsg(msgFace, w.msg.get())
                                : A::DoMessage(msgFace, nullptr, w.msg.get());
            DIFF_CHECK(r0 == (mt != 0x12345678u));
        }
        w.msgType = cTSUINotificationService::kMsgSetPaused;
        w.msgData1 = 7;
        DIFF_CHECK((side == 0 ? origDoMsg(msgFace, w.msg.get())
                              : A::DoMessage(msgFace, nullptr, w.msg.get())) == true);

        // Shutdown (both with and without strategy).
        DIFF_CHECK((side == 0 ? origShutdown(svc) : A::Shutdown(svc, nullptr)) == true);
        DIFF_CHECK((side == 0 ? origShutdown(svc) : A::Shutdown(svc, nullptr)) == true);

        states[side] = ReadState(svc);
        // Deleting dtor with flag=0 then flag=1.
        if (side == 0) {
            origDelDtor(svc, 0);
            ::operator delete(mem, cTSUINotificationService::kSize);
            void *m2 = ::operator new(cTSUINotificationService::kSize);
            std::memset(m2, 0, cTSUINotificationService::kSize);
            origCtor(m2);
            origDelDtor(m2, 1);
        } else {
            A::DeletingDestruct(svc, nullptr, 0);
            ::operator delete(mem, cTSUINotificationService::kSize);
            void *m2 = ::operator new(cTSUINotificationService::kSize);
            std::memset(m2, 0, cTSUINotificationService::kSize);
            A::Construct(m2, nullptr);
            A::DeletingDestruct(m2, nullptr, 1);
        }
        logs[side] = gLog;
    }

    DIFF_CHECK(states[0].refCount == states[1].refCount);
    DIFF_CHECK(states[0].strategy == states[1].strategy);
    DIFF_CHECK(states[0].msgIdCount == states[1].msgIdCount);
    DIFF_CHECK(states[0].msgIds == states[1].msgIds);
    SameLogs(ctx, logs[0], logs[1], "UINotificationService_AllMethods");
}
