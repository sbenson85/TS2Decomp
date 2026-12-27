// Differential tests for the record face's Close (slot 6, 0x1dced0) and Abort (slot 7, 0x1da340) that cPreloadedRecord
// and cRAMShadowRecord share (folded bodies, so tested through both classes' tables and never hooked): the child is
// dropped through SetChild without being told, then the base's Close / Abort finds no child and answers false. The
// child counts its AddRef / Release and its CloseRecord / AbortRecord (slots 24 / 25) calls, which must stay zero.
// The original runs on our object, so its SetChild call (the record face's slot 16) goes through our table too.
#include "difftest.h"
#include "gz/cGZPersistResourceManager.h"
#include "ts/cPreloadedRecord.h"
#include "ts/cRAMShadowRecord.h"

#include <cstdint>
#include <random>

namespace {

using FaceFn = bool(__thiscall *)(void *);

int gAddRefs = 0, gReleases = 0, gTold = 0;
uint32_t __fastcall ChildAddRef(void *, void *) { return uint32_t(++gAddRefs); }
uint32_t __fastcall ChildRelease(void *, void *) { return uint32_t(++gReleases); }
bool __fastcall ChildTold(void *, void *, void *) // CloseRecord / AbortRecord (record): answers true
{
    ++gTold;
    return true;
}
void *gChildVTable[32];
struct Child {
    void *vtable;
};

struct Outcome {
    bool result;
    int addRefs, releases, told;
    bool childCleared;
};

template <class Record, class Make>
void RunCloseAbort(difftest::Context &ctx, uint32_t rva, bool abort, uint32_t seed, Make make)
{
    auto orig = ctx.Original<FaceFn>(rva);
    gChildVTable[1] = reinterpret_cast<void *>(&ChildAddRef);
    gChildVTable[2] = reinterpret_cast<void *>(&ChildRelease);
    gChildVTable[24] = reinterpret_cast<void *>(&ChildTold);
    gChildVTable[25] = reinterpret_cast<void *>(&ChildTold);
    Child child{gChildVTable};
    std::mt19937 rng(seed);
    for (int trial = 0; trial < 200; ++trial) {
        const bool withChild = trial % 2 == 0;
        cGZPersistResourceKey key{uint32_t(rng()), uint32_t(rng()), uint32_t(rng()), uint32_t(rng())};
        Outcome out[2]{};
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side == 0 ? "original" : "ours");
            Record *rec = make(key);
            cGZPersistDBRecord *face = rec;
            if (reinterpret_cast<uint8_t *>(face) != reinterpret_cast<uint8_t *>(rec) + 4) ctx.Fail("record face not at +4");
            if (withChild) face->SetChild(reinterpret_cast<cIGZUnknown *>(&child));
            gAddRefs = gReleases = gTold = 0;
            if (side == 0) out[side].result = orig(face);
            else out[side].result = abort ? face->Abort() : face->Close(); // through our table
            out[side].addRefs = gAddRefs;
            out[side].releases = gReleases;
            out[side].told = gTold;
            void *probe = &probe;
            out[side].childCleared = !face->QueryChild(0, &probe);
            delete rec;
        }
        ++ctx.cases;
        const Outcome &a = out[0], &b = out[1];
        if (a.result != b.result) ctx.Fail("trial %d: result %d / %d", trial, a.result, b.result);
        if (a.addRefs != b.addRefs || a.releases != b.releases)
            ctx.Fail("trial %d: child AddRef %d / %d, Release %d / %d", trial, a.addRefs, b.addRefs, a.releases, b.releases);
        if (a.told != b.told) ctx.Fail("trial %d: child told %d / %d times", trial, a.told, b.told);
        if (a.childCleared != b.childCleared) ctx.Fail("trial %d: child cleared %d / %d", trial, a.childCleared, b.childCleared);
    }
}

// cPreloadedRecord takes its key by reference, the RAM-shadow record by pointer.
cPreloadedRecord *MakePreloaded(const cGZPersistResourceKey &key) { return new cPreloadedRecord(key); }
cRAMShadowRecord *MakeShadow(const cGZPersistResourceKey &key) { return new cRAMShadowRecord(&key); }

} // namespace

DIFF_TEST(cPreloadedRecord_Close, 0x1dced0) { RunCloseAbort<cPreloadedRecord>(ctx, 0x1dced0, false, 0x1dce, MakePreloaded); }
DIFF_TEST(cPreloadedRecord_Abort, 0x1da340) { RunCloseAbort<cPreloadedRecord>(ctx, 0x1da340, true, 0x1da3, MakePreloaded); }
DIFF_TEST(cRAMShadowRecord_Close, 0x1dced0) { RunCloseAbort<cRAMShadowRecord>(ctx, 0x1dced0, false, 0x1dcf, MakeShadow); }
DIFF_TEST(cRAMShadowRecord_Abort, 0x1da340) { RunCloseAbort<cRAMShadowRecord>(ctx, 0x1da340, true, 0x1da4, MakeShadow); }
