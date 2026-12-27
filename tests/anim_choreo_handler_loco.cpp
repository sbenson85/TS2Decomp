// Differential tests for cChoreoHandlerLoco (src/sg/cChoreoHandlerLoco.cpp, lane 261124n, row CH-2). Fixture:
// tests/anim_choreo_fx.h. The hook rows' bodies direct; ChoreoHandlerLoco_Slots runs every slot of the class's tables
// (its own and the ones it shares with the base and the other handlers) through both sides' tables.
#include "anim_choreo_fx.h"

namespace {

using namespace chofx;
using A = cChoreoHandlerLocoAdapters;

const Op kQuery{"QueryInterface", 0xa23e80, Code(&A::QueryInterface), 'u', 0, 2, aQuery, 'b'};
const Op kHandle{"Handle", 0xa23c30, Code(&A::Handle), 'f', 9, 2, aHandle, 'b'};
const Op kDestruct{"Destruct", 0xa23990, Code(&A::Destruct), 'm', -1, 0, aNone, 'v'};
const Op kDeleting{"DeletingDestructor", 0xa23a90, Code(&A::DeletingDestructor), 'm', 0, 1, aFlags, 'p'};
const Op kSetLocoSet{"SetLocoSet", 0xa23fe0, Code(&A::SetLocoSet), 'w', 0, 1, aLocoSet, 'v'};
const Op kPushEntry{"PushEntry", 0xa23ae0, Code(&A::PushEntry), 'w', 1, 1, aEntry, 'v'};
const Op kRemoveEntryAt{"RemoveEntryAt", 0xa23f00, Code(&A::RemoveEntryAt), 'w', 2, 1, aEntryIndex, 'v'};
const Op kFindEntry{"FindEntry", 0xa23e00, Code(&A::FindEntry), 'w', 5, 1, aEntryId, 'p'};
const Op kIndexOfEntry{"IndexOfEntry", 0xa23da0, Code(&A::IndexOfEntry), 'w', 6, 1, aEntry, 'd'};
// The own face's shared slots (bodies folded with other classes'): only through the tables.
const Op kSharedOwn[] = {
    {"LocoSet", 0, nullptr, 'w', 3, 0, aNone, 'p'},
    {"EntryAt", 0, nullptr, 'w', 4, 1, aEntryIndex, 'p'},
    {"EntryCount", 0, nullptr, 'w', 7, 0, aNone, 'd'},
};

unsigned RequestOf(uint32_t a) { return Index(reinterpret_cast<svcfx::Obj *>(uintptr_t(a))) - kReq; }
constexpr unsigned kLoco = 1u << kClsLoco;

void Handle(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"add locomotion", "add no path", "add other kind", "remove"};
    RunOp(ctx, test, kHandle, kLoco, slots, names, NoTweak, [](const World &w, const uint32_t *a, auto &p) {
        const unsigned r = RequestOf(a[0]);
        if (!a[1]) return p.Hit(3);
        if (w.reqKind[r] != 2) return p.Hit(2);
        p.Hit(w.reqPath[r] ? 0 : 1);
    });
}
void SetLocoSet(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"set to set", "set to null", "null to set", "null to null"};
    RunOp(ctx, test, kSetLocoSet, kLoco, slots, names, NoTweak,
          [](const World &w, const uint32_t *a, auto &p) { p.Hit((w.locoSet ? 0 : 2) + (a[0] ? 0 : 1)); });
}
void Entries(difftest::Context &ctx, const char *test, const Op &op, bool slots)
{
    static const char *const names[] = {"no entries", "entries", "full"};
    RunOp(ctx, test, op, kLoco, slots, names, NoTweak, [](const World &w, const uint32_t *, auto &p) {
        p.Hit(w.entryCount ? 1 : 0);
        if (w.entryCount == w.entryCap) p.Hit(2);
    });
}
void EntryLookup(difftest::Context &ctx, const char *test, const Op &op, bool slots, bool byId)
{
    static const char *const names[] = {"found", "absent"};
    RunOp(ctx, test, op, kLoco, slots, names, NoTweak, [byId](const World &w, const uint32_t *a, auto &p) {
        bool found = false;
        for (unsigned i = 0; i < w.entryCount; ++i) {
            const unsigned r = unsigned(w.entry[i]);
            found |= byId ? w.reqId[r] == a[0] : P(&F(kReq + r)) == a[0];
        }
        p.Hit(found ? 0 : 1);
    });
}
void RemoveEntryAt(difftest::Context &ctx, const char *test, bool slots, const Op &op = kRemoveEntryAt)
{
    static const char *const names[] = {"last", "not last"};
    RunOp(ctx, test, op, kLoco, slots, names, NoTweak,
          [](const World &w, const uint32_t *a, auto &p) { p.Hit(a[0] + 1 == w.entryCount ? 0 : 1); });
}

} // namespace

DIFF_TEST(ChoreoHandlerLoco_Construct, 0xa23880) { TestConstructor(ctx, "construct", kClsLoco); }
DIFF_TEST(ChoreoHandlerLoco_Create, 0xa23bb0) { TestCreate(ctx, "create", 0xa23bb0, &cChoreoHandlerLoco::Create); }
DIFF_TEST(ChoreoHandlerLoco_ClassId, 0xa23c20)
{
    TestClassId(ctx, "class id", 0xa23c20, &cChoreoHandlerLoco::ClassId, 0x7c152dc7);
}
DIFF_TEST(ChoreoHandlerLoco_Destruct, 0xa23990) { DestroyOp(ctx, "destruct", kDestruct, kClsLoco, false); }
DIFF_TEST(ChoreoHandlerLoco_DeletingDestructor, 0xa23a90) { DestroyOp(ctx, "deleting", kDeleting, kClsLoco, false); }
DIFF_TEST(ChoreoHandlerLoco_QueryInterface, 0xa23e80) { QueryOp(ctx, "query", kQuery, kClsLoco, false); }
DIFF_TEST(ChoreoHandlerLoco_Handle, 0xa23c30) { Handle(ctx, "handle", false); }
DIFF_TEST(ChoreoHandlerLoco_SetLocoSet, 0xa23fe0) { SetLocoSet(ctx, "set loco set", false); }
DIFF_TEST(ChoreoHandlerLoco_PushEntry, 0xa23ae0) { Entries(ctx, "push entry", kPushEntry, false); }
DIFF_TEST(ChoreoHandlerLoco_RemoveEntryAt, 0xa23f00) { RemoveEntryAt(ctx, "remove entry at", false); }
DIFF_TEST(ChoreoHandlerLoco_FindEntry, 0xa23e00) { EntryLookup(ctx, "find entry", kFindEntry, false, true); }
DIFF_TEST(ChoreoHandlerLoco_IndexOfEntry, 0xa23da0) { EntryLookup(ctx, "index of entry", kIndexOfEntry, false, false); }

// The slots handle calls Handle through face slot 9 of the image's table, i.e. its vtordisp thunk 0xa23c26.
DIFF_TEST(ChoreoHandlerLoco_Slots, 0xa23880)
{
    DestroyOp(ctx, "slots deleting", kDeleting, kClsLoco, true);
    QueryOp(ctx, "slots query", kQuery, kClsLoco, true);
    Handle(ctx, "slots handle", true);
    SetLocoSet(ctx, "slots set loco set", true);
    Entries(ctx, "slots push entry", kPushEntry, true);
    RemoveEntryAt(ctx, "slots remove entry at", true);
    EntryLookup(ctx, "slots find entry", kFindEntry, true, true);
    EntryLookup(ctx, "slots index of entry", kIndexOfEntry, true, false);
    Entries(ctx, "slots loco set", kSharedOwn[0], true);
    RemoveEntryAt(ctx, "slots entry at", true, kSharedOwn[1]);
    Entries(ctx, "slots entry count", kSharedOwn[2], true);
    KindOp(ctx, kClsLoco);
    chofx_base::SlotsOfBase(ctx, kClsLoco);
}
