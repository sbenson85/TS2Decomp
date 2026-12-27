// Differential tests for cChoreoHandler (src/sg/cChoreoHandler.cpp, lane 261124n, row CH-2). Fixture:
// tests/anim_choreo_fx.h. The base's bodies run direct (their `this` the base layout's places) on handlers of every
// class (Anim, Loco, IK, and the base built on its own); ChoreoHandler_Slots calls every slot of the base's own tables
// through both sides' tables (the image's on the original's object, ours on ours).
#include "anim_choreo_fx.h"

namespace {

using namespace chofx;
using A = cChoreoHandlerAdapters;

constexpr unsigned kAll = 0xf;

// Whether the list holds an animation owned by `req`.
bool Owns(const World &w, uint32_t req)
{
    for (unsigned i = 0; i < w.count; ++i) {
        const int owner = w.animOwner[w.anim[i]];
        if (owner >= 0 && P(&F(kReq + unsigned(owner))) == req) return true;
    }
    return false;
}
bool Holds(const World &w, uint32_t anim)
{
    for (unsigned i = 0; i < w.count; ++i)
        if (P(&F(kAnim + unsigned(w.anim[i]))) == anim) return true;
    return false;
}

const Op kQuery{"QueryInterface", 0xa33980, Code(&A::QueryInterface), 'U', 0, 2, aQuery, 'b'};
const Op kAddRef{"AddRef", 0xa33640, Code(&A::AddRef), 'U', 1, 0, aNone, 'd'};
const Op kRelease{"Release", 0xa339e0, Code(&A::Release), 'U', 2, 0, aNone, 'd'};
const Op kUpdate{"Update", 0xa33650, Code(&A::Update), 'F', 0, 1, aNow, 'v'};
const Op kShift{"ShiftTimes", 0xa33b90, Code(&A::ShiftTimes), 'F', 1, 1, aDelta, 'v'};
const Op kFindByOwner{"FindByOwner", 0xa334e0, Code(&A::FindByOwner), 'F', 3, 1, aReq, 'p'};
const Op kInsert{"Insert", 0xa33540, Code(&A::Insert), 'F', 6, 2, aInsert, 'v'};
const Op kRemoveAt{"RemoveAt", 0xa33a00, Code(&A::RemoveAt), 'F', 7, 1, aIndex, 'v'};
const Op kRemoveAll{"RemoveAll", 0xa33b50, Code(&A::RemoveAll), 'F', 8, 0, aNone, 'v'};
const Op kHandle{"Handle", 0xa33870, Code(&A::Handle), 'F', 9, 2, aHandle, 'b'};
const Op kFindInterface{"FindInterface", 0xa33910, Code(&A::FindInterface), 'F', 12, 3, aFindInterface, 'b'};
const Op kIndexOf{"IndexOf", 0xa338e0, Code(&A::IndexOf), 'F', 13, 1, aAnim, 'd'};
const Op kDestruct{"Destruct", 0xa33440, Code(&A::Destruct), 'm', -1, 0, aNone, 'v'};
const Op kDeleting{"DeletingDestructor", 0xa334c0, Code(&A::DeletingDestructor), 'm', 0, 1, aFlags, 'p'};

void Query(difftest::Context &ctx, const char *test, bool slots, unsigned classes)
{
    static const char *const names[] = {"null out", "iid 1", "base iid", "other"};
    RunOp(ctx, test, kQuery, classes, slots, names, NoTweak, [](const World &, const uint32_t *a, auto &p) {
        p.Hit(!a[1] ? 0 : a[0] == 1 ? 1 : a[0] == kIidBase ? 2 : 3);
    });
}
void Refs(difftest::Context &ctx, const char *test, bool slots, unsigned classes, bool release)
{
    static const char *const names[] = {"to zero", "held"};
    RunOp(ctx, test, release ? kRelease : kAddRef, classes, slots, names, NoTweak,
          [release](const World &w, const uint32_t *, auto &p) { p.Hit(release && w.refCount == 1 ? 0 : 1); },
          release ? 40 : 0);
}
void Update(difftest::Context &ctx, const char *test, bool slots, unsigned classes, const Op &op = kUpdate)
{
    static const char *const names[] = {"snapshot empty", "snapshot held", "re-entered", "no animations"};
    RunOp(ctx, test, op, classes, slots, names, NoTweak, [](const World &w, const uint32_t *, auto &p) {
        p.Hit(w.snapCount ? 1 : 0);
        if (w.reenter.armed && w.count) p.Hit(2);
        if (!w.count) p.Hit(3);
    });
}
void Shift(difftest::Context &ctx, const char *test, bool slots, unsigned classes)
{
    static const char *const names[] = {"no tick", "tick"};
    RunOp(ctx, test, kShift, classes, slots, names, NoTweak,
          [](const World &w, const uint32_t *, auto &p) { p.Hit(w.tick == kNoTick ? 0 : 1); });
}
void FindByOwner(difftest::Context &ctx, const char *test, bool slots, unsigned classes)
{
    static const char *const names[] = {"found", "absent"};
    RunOp(ctx, test, kFindByOwner, classes, slots, names, NoTweak,
          [](const World &w, const uint32_t *a, auto &p) { p.Hit(Owns(w, a[0]) ? 0 : 1); });
}
void Insert(difftest::Context &ctx, const char *test, bool slots, unsigned classes)
{
    static const char *const names[] = {"empty", "held", "grown", "sign-bit key"};
    RunOp(ctx, test, kInsert, classes, slots, names, NoTweak, [](const World &w, const uint32_t *a, auto &p) {
        p.Hit(w.count ? 1 : 0);
        if (w.count == w.cap) p.Hit(2);
        bool sign = w.animKey[Index(reinterpret_cast<svcfx::Obj *>(uintptr_t(a[0]))) - kAnim] >= 0x80000000u;
        for (unsigned i = 0; i < w.count; ++i) sign |= w.animKey[w.anim[i]] >= 0x80000000u;
        if (sign && w.count) p.Hit(3);
    });
}
void RemoveAt(difftest::Context &ctx, const char *test, bool slots, unsigned classes)
{
    static const char *const names[] = {"last", "not last"};
    RunOp(ctx, test, kRemoveAt, classes, slots, names, NoTweak,
          [](const World &w, const uint32_t *a, auto &p) { p.Hit(a[0] + 1 == w.count ? 0 : 1); });
}
void RemoveAll(difftest::Context &ctx, const char *test, bool slots, unsigned classes)
{
    static const char *const names[] = {"empty", "some"};
    RunOp(ctx, test, kRemoveAll, classes, slots, names, NoTweak,
          [](const World &w, const uint32_t *, auto &p) { p.Hit(w.count ? 1 : 0); });
}
void Handle(difftest::Context &ctx, const char *test, bool slots, unsigned classes, const Op &op = kHandle)
{
    static const char *const names[] = {"add", "remove owned", "remove absent"};
    RunOp(ctx, test, op, classes, slots, names, NoTweak, [](const World &w, const uint32_t *a, auto &p) {
        p.Hit(a[1] ? 0 : Owns(w, a[0]) ? 1 : 2);
    });
}
void FindInterface(difftest::Context &ctx, const char *test, bool slots, unsigned classes)
{
    static const char *const names[] = {"in range", "past"};
    RunOp(ctx, test, kFindInterface, classes, slots, names, NoTweak,
          [](const World &w, const uint32_t *a, auto &p) { p.Hit(a[2] < w.count ? 0 : 1); });
}
void IndexOf(difftest::Context &ctx, const char *test, bool slots, unsigned classes)
{
    static const char *const names[] = {"held", "absent"};
    RunOp(ctx, test, kIndexOf, classes, slots, names, NoTweak,
          [](const World &w, const uint32_t *a, auto &p) { p.Hit(Holds(w, a[0]) ? 0 : 1); });
}
void Destroy(difftest::Context &ctx, const char *test, const Op &op, bool slots, unsigned classes)
{
    static const char *const names[] = {"empty", "animations", "snapshot"};
    RunOp(ctx, test, op, classes, slots, names, NoTweak, [](const World &w, const uint32_t *, auto &p) {
        p.Hit(w.count ? 1 : 0);
        if (w.snapCount) p.Hit(2);
    });
}

// The primary's slot 1, SetTick: only through the tables (no hook row: a 4-byte body shared with other classes).
const Op kSetTick{"SetTick", 0, nullptr, 'm', 1, 1, aTick, 'v'};
// The face's shared slots (bodies of under 5 bytes or folded with other classes): only through the tables.
// Slot 4 At is the folded body 0xa23de0, slot 14 Count the folded body 0x2bbcb0.
const Op kShared[] = {
    {"SetOwner", 0, nullptr, 'f', 2, 1, aReq, 'v'},  {"At", 0, nullptr, 'f', 4, 1, aIndex, 'p'},
    {"AtConst", 0, nullptr, 'f', 5, 1, aIndex, 'p'}, {"Owner", 0, nullptr, 'f', 10, 0, aNone, 'p'},
    {"Tick", 0, nullptr, 'f', 11, 0, aNone, 'd'},    {"Count", 0, nullptr, 'f', 14, 0, aNone, 'd'},
};
void Plain(difftest::Context &ctx, const char *test, const Op &op, unsigned classes)
{
    static const char *const names[] = {"called"};
    RunOp(ctx, test, op, classes, true, names, NoTweak, [](const World &, const uint32_t *, auto &p) { p.Hit(0); });
}

} // namespace

// The handler on its own (only ever a base part): flag 0 on a drawn vbtable.
DIFF_TEST(ChoreoHandler_Construct, 0xa333b0) { TestConstructor(ctx, "construct", kClsBase); }
DIFF_TEST(ChoreoHandler_Destruct, 0xa33440) { Destroy(ctx, "destruct", kDestruct, false, 1u << kClsBase); }
DIFF_TEST(ChoreoHandler_DeletingDestructor, 0xa334c0) { Destroy(ctx, "deleting", kDeleting, false, 1u << kClsBase); }
DIFF_TEST(ChoreoHandler_QueryInterface, 0xa33980) { Query(ctx, "query", false, kAll); }
DIFF_TEST(ChoreoHandler_AddRef, 0xa33640) { Refs(ctx, "addref", false, kAll, false); }
DIFF_TEST(ChoreoHandler_Release, 0xa339e0) { Refs(ctx, "release", false, kAll, true); }
DIFF_TEST(ChoreoHandler_Update, 0xa33650) { Update(ctx, "update", false, kAll); }
DIFF_TEST(ChoreoHandler_ShiftTimes, 0xa33b90) { Shift(ctx, "shift", false, kAll); }
DIFF_TEST(ChoreoHandler_FindByOwner, 0xa334e0) { FindByOwner(ctx, "find by owner", false, kAll); }
DIFF_TEST(ChoreoHandler_Insert, 0xa33540) { Insert(ctx, "insert", false, kAll); }
DIFF_TEST(ChoreoHandler_RemoveAt, 0xa33a00) { RemoveAt(ctx, "remove at", false, kAll); }
DIFF_TEST(ChoreoHandler_RemoveAll, 0xa33b50) { RemoveAll(ctx, "remove all", false, kAll); }
DIFF_TEST(ChoreoHandler_Handle, 0xa33870) { Handle(ctx, "handle", false, kAll); }
DIFF_TEST(ChoreoHandler_FindInterface, 0xa33910) { FindInterface(ctx, "find interface", false, kAll); }
DIFF_TEST(ChoreoHandler_IndexOf, 0xa338e0) { IndexOf(ctx, "index of", false, kAll); }

// Every slot of the base's own tables (a handler built on its own: flag 0), both sides through their tables.
DIFF_TEST(ChoreoHandler_Slots, 0xa333b0)
{
    const unsigned base = 1u << kClsBase;
    Destroy(ctx, "slots deleting", kDeleting, true, base);
    Plain(ctx, "slots set tick", kSetTick, base);
    Query(ctx, "slots query", true, base);
    Refs(ctx, "slots addref", true, base, false);
    Refs(ctx, "slots release", true, base, true);
    Update(ctx, "slots update", true, base);
    Shift(ctx, "slots shift", true, base);
    FindByOwner(ctx, "slots find by owner", true, base);
    Insert(ctx, "slots insert", true, base);
    RemoveAt(ctx, "slots remove at", true, base);
    RemoveAll(ctx, "slots remove all", true, base);
    Handle(ctx, "slots handle", true, base);
    FindInterface(ctx, "slots find interface", true, base);
    IndexOf(ctx, "slots index of", true, base);
    for (const Op &op : kShared) Plain(ctx, op.name, op, base);
}

// The shared helpers the class files reuse (their Slots tests, through their own tables).
namespace chofx_base {
void SlotsOfBase(difftest::Context &ctx, unsigned cls)
{
    const unsigned m = 1u << cls;
    Plain(ctx, "class set tick", kSetTick, m);
    Refs(ctx, "class addref", true, m, false);
    Refs(ctx, "class release", true, m, true);
    Shift(ctx, "class shift", true, m);
    FindByOwner(ctx, "class find by owner", true, m);
    Insert(ctx, "class insert", true, m);
    RemoveAt(ctx, "class remove at", true, m);
    RemoveAll(ctx, "class remove all", true, m);
    FindInterface(ctx, "class find interface", true, m);
    IndexOf(ctx, "class index of", true, m);
    if (cls != kClsIK) Update(ctx, "class update", true, m);
    for (const Op &op : kShared) Plain(ctx, op.name, op, m);
}
} // namespace chofx_base
