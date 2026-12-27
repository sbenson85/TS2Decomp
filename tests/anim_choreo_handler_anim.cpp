// Differential tests for cChoreoHandlerAnim (src/sg/cChoreoHandlerAnim.cpp, lane 261124n, row CH-2). Fixture:
// tests/anim_choreo_fx.h. The hook rows' bodies direct; ChoreoHandlerAnim_Slots runs every slot of the class's tables
// (its own and the ones it shares with the base and the other handlers) through both sides' tables.
#include "anim_choreo_fx.h"

namespace {

using namespace chofx;
using A = cChoreoHandlerAnimAdapters;

const Op kQuery{"QueryInterface", 0xa23810, Code(&A::QueryInterface), 'u', 0, 2, aQuery, 'b'};
const Op kHandle{"Handle", 0xa23550, Code(&A::Handle), 'f', 9, 2, aHandle, 'b'};
const Op kDestruct{"Destruct", 0xa23430, Code(&A::Destruct), 'm', -1, 0, aNone, 'v'};
const Op kDeleting{"DeletingDestructor", 0xa23480, Code(&A::DeletingDestructor), 'm', 0, 1, aFlags, 'p'};

unsigned RequestOf(uint32_t a) { return Index(reinterpret_cast<svcfx::Obj *>(uintptr_t(a))) - kReq; }

void Handle(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"add animation", "add no resource", "add other kind", "remove"};
    RunOp(ctx, test, kHandle, 1u << kClsAnim, slots, names, NoTweak, [](const World &w, const uint32_t *a, auto &p) {
        const unsigned r = RequestOf(a[0]);
        if (!a[1]) return p.Hit(3);
        if (w.reqKind[r] != 1) return p.Hit(2);
        p.Hit(w.reqResource[r] ? 0 : 1);
    });
}

} // namespace

DIFF_TEST(ChoreoHandlerAnim_Construct, 0xa23380) { TestConstructor(ctx, "construct", kClsAnim); }
DIFF_TEST(ChoreoHandlerAnim_Create, 0xa234d0) { TestCreate(ctx, "create", 0xa234d0, &cChoreoHandlerAnim::Create); }
DIFF_TEST(ChoreoHandlerAnim_ClassId, 0xa23540)
{
    TestClassId(ctx, "class id", 0xa23540, &cChoreoHandlerAnim::ClassId, 0xa9de6c9c);
}
DIFF_TEST(ChoreoHandlerAnim_Destruct, 0xa23430) { DestroyOp(ctx, "destruct", kDestruct, kClsAnim, false); }
DIFF_TEST(ChoreoHandlerAnim_DeletingDestructor, 0xa23480) { DestroyOp(ctx, "deleting", kDeleting, kClsAnim, false); }
DIFF_TEST(ChoreoHandlerAnim_QueryInterface, 0xa23810) { QueryOp(ctx, "query", kQuery, kClsAnim, false); }
DIFF_TEST(ChoreoHandlerAnim_Handle, 0xa23550) { Handle(ctx, "handle", false); }

// "slots handle" calls Handle through face slot 9 of the image's table, i.e. its vtordisp thunk 0xa23546.
DIFF_TEST(ChoreoHandlerAnim_Slots, 0xa23380)
{
    DestroyOp(ctx, "slots deleting", kDeleting, kClsAnim, true);
    QueryOp(ctx, "slots query", kQuery, kClsAnim, true);
    Handle(ctx, "slots handle", true);
    KindOp(ctx, kClsAnim);
    chofx_base::SlotsOfBase(ctx, kClsAnim);
}
