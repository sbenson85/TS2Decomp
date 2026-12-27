// Differential test for how cTSBodyPartDataFactory reaches the body part system: 0xcdda50, a counted reference asked of the
// framework (our file-local AcquireBodyPartSystem, src/cas/cTSBodyPartDataFactory.cpp). The original is called alone; ours
// runs inside Read 0xcf5f50, its only caller, on a record without parts. Compared: what the framework is asked for, how
// often, and that the object it answers with is the one held (Read's export reaches it) and is released once.
//
// Narrowing (0xcdda50): there is a framework (0xcdda60; called from Read 0xcf646e/0xcf6781 and Write 0xcfc542). Without
// one the reference stays null, and Read calls through it on both sides.
#include "cas_data_fixture.h"

#include "cas/cTSBodyPartDataFactory.h"

namespace {

struct Asked {
    uint32_t service, iid, times;
    bool operator==(const Asked &) const = default;
};
Asked gAsked;
uint32_t gExports;

} // namespace

DIFF_TEST(BodyPartDataFactory_AcquiresSystem, 0xcdda50)
{
    using namespace casdata;
    using svcfx::F;
    using svcfx::Obj;
    Heap heap(ctx);
    svcfx::Globals globals;
    Asked asked[2]{};
    for (int side = 0; side < 2; ++side) {
        svcfx::ResetAll();
        gAsked = {};
        gExports = 0;
        F(0).Set(5, "ddx", 1, [](Obj *, uint32_t *a) -> uint32_t { // GetSystemService; the out pointer is the caller's
            gAsked = {a[0], a[1], gAsked.times + 1};
            propfx::KeyServices::Give(a[2], &F(1));
            ++F(1).refs;
            return 1;
        });
        globals.Set(0x10c9378, &F(0)); // what RZFramework answers
        F(1).Set(77, "xx", 0, [](Obj *, uint32_t *) -> uint32_t { return ++gExports; }); // the objects are Read's own
        const int32_t refs = F(1).refs;
        if (side == 0) {
            void *system = &gAsked; // the original clears it first
            if (ctx.Original<void **(__thiscall *)(void *)>(0xcdda50)(&system) != &system || system != &F(1))
                ctx.Fail("0xcdda50 does not hold what the framework answered");
            if (F(1).refs != refs + 1) ctx.Fail("0xcdda50 does not count the reference once");
        } else {
            InStream stream;
            stream.Put(2u).Put(0u).Put(0x6b657965u).Put(uint16_t(0)).Put(0x6d737472u).Put(0x64617461u);
            Record record;
            record.stream = &stream;
            nTSCASCore::cTSBodyPartDataFactory factory;
            nTSCASCore::cTSBodyPartData data;
            data.AddRef();
            if (!factory.Read(&data, &record)) ctx.Fail("Read refuses a record without parts");
            if (gExports != 1) ctx.Fail("Read's export does not reach what the framework answered");
            if (F(1).refs != refs) ctx.Fail("Read does not release the system once");
        }
        asked[side] = gAsked;
        ++ctx.cases;
    }
    if (asked[0] != asked[1]) {
        ctx.Fail("the framework is asked for %08x/%08x %u time(s), by ours for %08x/%08x %u", asked[0].service, asked[0].iid,
                 asked[0].times, asked[1].service, asked[1].iid, asked[1].times);
    }
}
