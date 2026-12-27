// Differential tests for cChoreoHandlerIK (src/sg/cChoreoHandlerIK.cpp, lane 261124n, row CH-2). Fixture:
// tests/anim_choreo_fx.h. The hook rows' bodies direct; ChoreoHandlerIK_Slots runs every slot of the class's tables
// (its own and the ones it shares with the base and the other handlers) through both sides' tables.
#include "anim_choreo_fx.h"

namespace {

using namespace chofx;
using A = cChoreoHandlerIKAdapters;

const Op kQuery{"QueryInterface", 0xa24630, Code(&A::QueryInterface), 'u', 0, 2, aQuery, 'b'};
const Op kUpdate{"Update", 0xa24190, Code(&A::Update), 'f', 0, 1, aNow, 'v'};
const Op kHandle{"Handle", 0xa24230, Code(&A::Handle), 'f', 9, 2, aHandle, 'b'};
const Op kReleaseInactive{"ReleaseInactive", 0xa24680, Code(&A::ReleaseInactive), 'm', 2, 0, aNone, 'v'};
const Op kResetUnowned{"ResetUnowned", 0xa24880, Code(&A::ResetUnowned), 'w', 0, 0, aNone, 'v'};
const Op kDestruct{"Destruct", 0xa24100, Code(&A::Destruct), 'm', -1, 0, aNone, 'v'};
const Op kDeleting{"DeletingDestructor", 0xa24160, Code(&A::DeletingDestructor), 'm', 0, 1, aFlags, 'p'};

unsigned RequestOf(uint32_t a) { return Index(reinterpret_cast<svcfx::Obj *>(uintptr_t(a))) - kReq; }
constexpr unsigned kIK = 1u << kClsIK;

bool AnyInactive(const World &w)
{
    for (unsigned i = 0; i < w.count; ++i)
        if (!w.animActive[w.anim[i]]) return true;
    return false;
}

void Handle(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"look-at add", "look-at remove", "add animation", "add no resource",
                                        "add other kind", "remove"};
    RunOp(ctx, test, kHandle, kIK, slots, names, NoTweak, [](const World &w, const uint32_t *a, auto &p) {
        const unsigned r = RequestOf(a[0]);
        if (w.reqMask[r] & 4) return p.Hit(a[1] ? 0 : 1);
        if (!a[1]) return p.Hit(5);
        if (w.reqKind[r] != 1) return p.Hit(4);
        p.Hit(w.reqResource[r] ? 2 : 3);
    });
}
void Inactive(difftest::Context &ctx, const char *test, const Op &op, bool slots)
{
    static const char *const names[] = {"empty", "all active", "inactive", "re-entered"};
    RunOp(ctx, test, op, kIK, slots, names, NoTweak, [&op](const World &w, const uint32_t *, auto &p) {
        p.Hit(!w.count ? 0 : AnyInactive(w) ? 2 : 1);
        if (op.args == aNow && w.reenter.armed && w.count) p.Hit(3);
    }, op.args == aNow ? 40 : 0);
}
void ResetUnowned(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"empty", "unowned", "all owned"};
    RunOp(ctx, test, kResetUnowned, kIK, slots, names, NoTweak, [](const World &w, const uint32_t *, auto &p) {
        bool unowned = false;
        for (unsigned i = 0; i < w.count; ++i) unowned |= w.animOwner[w.anim[i]] < 0;
        p.Hit(!w.count ? 0 : unowned ? 1 : 2);
    });
}

} // namespace

DIFF_TEST(ChoreoHandlerIK_Construct, 0xa24030) { TestConstructor(ctx, "construct", kClsIK); }
DIFF_TEST(ChoreoHandlerIK_Create, 0xa241b0) { TestCreate(ctx, "create", 0xa241b0, &cChoreoHandlerIK::Create); }
DIFF_TEST(ChoreoHandlerIK_ClassId, 0xa24220) { TestClassId(ctx, "class id", 0xa24220, &cChoreoHandlerIK::ClassId, 0x68ece76a); }
DIFF_TEST(ChoreoHandlerIK_Destruct, 0xa24100) { DestroyOp(ctx, "destruct", kDestruct, kClsIK, false); }
DIFF_TEST(ChoreoHandlerIK_DeletingDestructor, 0xa24160) { DestroyOp(ctx, "deleting", kDeleting, kClsIK, false); }
DIFF_TEST(ChoreoHandlerIK_QueryInterface, 0xa24630) { QueryOp(ctx, "query", kQuery, kClsIK, false); }
DIFF_TEST(ChoreoHandlerIK_Update, 0xa24190) { Inactive(ctx, "update", kUpdate, false); }
DIFF_TEST(ChoreoHandlerIK_Handle, 0xa24230) { Handle(ctx, "handle", false); }
DIFF_TEST(ChoreoHandlerIK_ReleaseInactive, 0xa24680) { Inactive(ctx, "release inactive", kReleaseInactive, false); }
DIFF_TEST(ChoreoHandlerIK_ResetUnowned, 0xa24880) { ResetUnowned(ctx, "reset unowned", false); }

// The slots handle calls Handle through face slot 9 of the image's table, i.e. its vtordisp thunk 0xa24226.
DIFF_TEST(ChoreoHandlerIK_Slots, 0xa24030)
{
    DestroyOp(ctx, "slots deleting", kDeleting, kClsIK, true);
    QueryOp(ctx, "slots query", kQuery, kClsIK, true);
    Inactive(ctx, "slots update", kUpdate, true);
    Handle(ctx, "slots handle", true);
    Inactive(ctx, "slots release inactive", kReleaseInactive, true);
    ResetUnowned(ctx, "slots reset unowned", true);
    KindOp(ctx, kClsIK);
    chofx_base::SlotsOfBase(ctx, kClsIK);
}
