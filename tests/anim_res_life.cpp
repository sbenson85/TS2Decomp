// Differential tests for cAnimResourceConst's life cycle (lane 261120a, row AN-5a): the constructor (0xa10b10), the
// destructor (0xa10bf0), the deleting destructor (0xa10d30), the factory (0xa111c0), QueryInterface (0xa165b0), the
// type record (0xa177a0) and Unload (0xa17610). Fixture: tests/anim_res_fixture.h.
//   Objects other than the constructor's own are built by the image's constructor on both sides, then given a state: the
//   held object (released through its virtual base, perhaps putting another one back), the segment, the name handle,
//   and a loaded image laid by hand (a block from operator new[], its header, records and IK chains whose counted objects
//   are released through their virtual bases), with up to 0xffff records.
#include "anim_res_fixture.h"
#include "sg/cSGResource.h"

namespace {

using namespace arfx;
using Obj = cAnimResourceConst;
using CtorFn = void *(__fastcall *)(void *, void *, uint32_t);

std::vector<uint8_t *> gChainSlots; // the laid chains' +0x16 words
std::vector<unsigned> gChainRecord; // each laid chain's record
std::vector<unsigned> gRecordFirst; // each record's first laid chain
uint8_t *gLaidBlock = nullptr, *gLaidRecords = nullptr;

// The laid state of an object built by the image's constructor.
struct State {
    unsigned held = 0;      // 0 none, 1 gCounted[4] (its release may put gCounted[5] back), 2 gCounted[3]
    bool putBack = false;
    unsigned segment = 0;   // 0 none, else gFakes[2]
    bool handle = false;    // a name handle (0x5000 + n) instead of the constructor's
    unsigned loaded = 0;    // 0 none, 1 block and header, 2 block only, 3 header only (no block)
    unsigned records = 0;
    std::vector<uint8_t> chains; // per record
    std::vector<uint8_t> objects; // per chain: 0 none, else gCounted[k - 1]
    uint8_t version = 0;
    uint32_t words[4] = {}; // +4 refcount, +0x34 flags, +0x3c, +0x40
};

State DrawState(std::mt19937 &rng)
{
    State s;
    s.held = rng() % 3;
    s.putBack = s.held == 1 && rng() % 2;
    s.segment = rng() % 3 == 0;
    s.handle = rng() % 2;
    s.loaded = rng() % 5 == 0 ? 0 : rng() % 5 == 0 ? 2 : rng() % 6 == 0 ? 3 : 1;
    const bool huge = rng() % 10 == 0;
    s.records = huge ? 0x8000 + rng() % 0x8000 : rng() % 4 ? rng() % 6 : 0;
    for (unsigned i = 0; i < s.records; ++i) {
        unsigned c = huge ? (rng() % 2000 == 0 ? 1 + rng() % 3 : 0) : rng() % 3 ? rng() % 4 : 0;
        if (!huge && rng() % 40 == 0) c = 200 + rng() % 56;
        s.chains.push_back(uint8_t(c));
        for (unsigned j = 0; j < c; ++j) s.objects.push_back(uint8_t(rng() % 3 == 0 ? 0 : 1 + rng() % 4));
    }
    s.version = rng() % 3 ? uint8_t(rng() % 9) : uint8_t(rng());
    for (uint32_t &w : s.words) w = rng() % 4 ? rng() % 8 : rng();
    return s;
}

// The object at `obj`, built by the image's constructor (most derived), then given the state.
void Lay(CtorFn imageCtor, uint8_t *obj, const State &s, std::mt19937 &fill)
{
    for (uint32_t off = 0; off < Obj::kSize; off += 4) Put(obj + off, Drawn(fill()));
    imageCtor(obj, nullptr, 1);
    Put(obj + 4, s.words[0]);
    for (uint32_t off = 0xc; off < 0x1c; off += 4) Put(obj + off, Drawn(fill()));
    Put(obj + 0x34, s.words[1]), Put(obj + 0x3c, s.words[2]), Put(obj + 0x40, s.words[3]);
    if (s.held) PutP(obj + 0x38, gCounted[s.held == 1 ? 4 : 3]);
    gObjAt = obj, gHeldPutBack = s.putBack;
    if (s.segment) PutP(obj + 0x24, &gFakes[2]);
    if (s.handle) Put(obj + 0x20, 0x5000 + fill() % 16);
    gChainSlots.clear(), gChainRecord.clear(), gRecordFirst.clear();
    gLaidBlock = gLaidRecords = nullptr;
    if (!s.loaded) return;
    size_t chains = s.objects.size();
    const size_t size = 0x40 + size_t(s.records) * 0x1c + chains * 0x46 + 8;
    uint8_t *block = nullptr;
    Building([&] { block = new uint8_t[size]; });
    for (size_t i = 0; i < size; ++i) block[i] = uint8_t(fill());
    const uint16_t count = uint16_t(s.records);
    std::memcpy(block + 2, &count, 2);
    block[7] = s.version;
    uint8_t *const records = block + 0x40;
    uint8_t *chain = records + size_t(s.records) * 0x1c;
    size_t k = 0;
    gLaidBlock = block, gLaidRecords = records;
    for (unsigned i = 0; i < s.records; ++i) {
        uint8_t *const r = records + size_t(i) * 0x1c;
        r[0xc] = s.chains[i];
        PutP(r + 0x14, chain);
        gRecordFirst.push_back(unsigned(gChainSlots.size()));
        for (unsigned j = 0; j < s.chains[i]; ++j, chain += 0x46, ++k) {
            PutP(chain + 0x16, s.objects[k] ? gCounted[s.objects[k] - 1] : nullptr);
            gChainSlots.push_back(chain + 0x16);
            gChainRecord.push_back(i);
        }
    }
    if (s.loaded != 2) PutP(obj + 0x44, block), PutP(obj + 0x48, records);
    if (s.loaded != 3) PutP(obj + 0x50, block);
}

void Dump(Blob &b, const uint8_t *obj, bool shifted = false)
{
    if (obj) DumpObject(b, obj, shifted); // null: the object was freed
    b.push_back(uint32_t(gChainSlots.size()));
    for (const uint8_t *slot : gChainSlots) b.push_back(Rec(Word(slot)));
    DumpCounts(b);
}

// The chain objects' release (gCounted[0..3]; gCounted[3] is also a held object): it logs how many laid chain slots
// still hold an object (the one released included, as the slot is cleared after its release) and the object's +0x3c,
// and on the `at`th release changes what the walk reads next: the header's record count lowered (1), the records base
// repointed to a copy whose later records have no chains (2), the current record's chains repointed to other chains
// (3), or its chain count lowered (4). The walk re-reads the count and the base each record and the chain count each
// chain, and reads the chains once per record.
struct ChainCase {
    unsigned mode = 0, at = 1;
    uint32_t param = 0;
};
ChainCase gChainCase;
unsigned gChainReleases = 0;
bool gChainChanged = false; // the change left objects the walk would have released otherwise
alignas(16) uint8_t gAltRecords[0x40 * 0x1c];
alignas(16) uint8_t gAltChains[256 * 0x46];

void ChangeWalk(size_t first)
{
    const unsigned r = gChainRecord[first];
    uint16_t n;
    std::memcpy(&n, gLaidBlock + 2, 2);
    uint8_t *const record = gLaidRecords + size_t(r) * 0x1c;
    const unsigned c = record[0xc], j = unsigned(first - gRecordFirst[r]);
    const auto liveFrom = [](size_t k, size_t end) {
        unsigned live = 0;
        for (; k < end; ++k) live += Word(gChainSlots[k]) != 0;
        return live;
    };
    const size_t recordEnd = gRecordFirst[r] + c;
    switch (gChainCase.mode) {
    case 1: {
        if (r >= n) return;
        const uint16_t lowered = uint16_t(r + 1 + gChainCase.param % (n - r));
        std::memcpy(gLaidBlock + 2, &lowered, 2);
        gChainChanged = lowered < gRecordFirst.size() && liveFrom(gRecordFirst[lowered], gChainSlots.size()) > 0;
        break;
    }
    case 2:
        if (n > 0x40) return;
        std::memcpy(gAltRecords, gLaidRecords, size_t(n) * 0x1c);
        for (unsigned i = r + 1; i < n; ++i) gAltRecords[size_t(i) * 0x1c + 0xc] = 0;
        PutP(gObjAt + 0x48, gAltRecords);
        gChainChanged = liveFrom(recordEnd, gChainSlots.size()) > 0;
        break;
    case 3:
        PutP(record + 0x14, gAltChains);
        gChainChanged = j + 1 < c;
        break;
    case 4: {
        const uint8_t lowered = uint8_t(j + 1 + gChainCase.param % (c - j));
        record[0xc] = lowered;
        gChainChanged = liveFrom(gRecordFirst[r] + lowered, recordEnd) > 0;
        break;
    }
    default: break;
    }
}

uint32_t ChainRelease(Fake *self, unsigned, const uint32_t *)
{
    unsigned live = 0;
    size_t first = gChainSlots.size();
    for (size_t k = 0; k < gChainSlots.size(); ++k)
        if (Word(gChainSlots[k])) {
            ++live;
            if (first == gChainSlots.size()) first = k;
        }
    Ev(0x7c0), Ev(live), Ev(gObjAt ? Word(gObjAt + 0x3c) : 0);
    if (++gChainReleases == gChainCase.at && first < gChainSlots.size() && gLaidBlock) ChangeWalk(first);
    return uint32_t(--self->refs);
}

// Before the call: the chain objects' releases logged and the case's change armed; the other chains' objects laid.
void ArmChains(const ChainCase &cc)
{
    gChainCase = cc, gChainReleases = 0, gChainChanged = false;
    for (unsigned i = 0; i < 4; ++i) {
        gFakes[kFirstCountedFake + i].Set(2, "", 0, &ChainRelease);
        gFakes[kFirstCountedFake + i].noThrow[2] = true;
    }
    std::memset(gAltChains, 0, sizeof(gAltChains));
    for (unsigned k = 0; k < 256; ++k) PutP(gAltChains + k * 0x46 + 0x16, gCounted[(cc.param + k) % 4]);
    svcfx::AddRange(gAltRecords, sizeof(gAltRecords), 0x26000000);
    svcfx::AddRange(gAltChains, sizeof(gAltChains), 0x27000000);
}

ChainCase DrawChainCase(std::mt19937 &rng)
{
    ChainCase cc;
    cc.mode = rng() % 6 == 0 ? 0 : 1 + rng() % 4;
    cc.at = 1 + rng() % 2;
    cc.param = rng();
    return cc;
}

void HitState(auto &paths, const State &s, size_t first)
{
    if (s.held == 1 && s.putBack) paths.Hit(first);
    if (s.loaded == 1 && !s.objects.empty()) paths.Hit(first + 1);
    if (s.records >= 0x8000 && s.loaded == 1) paths.Hit(first + 2);
    if (s.loaded == 2) paths.Hit(first + 3);
    if (s.loaded == 3) paths.Hit(first + 4);
    if (!s.loaded) paths.Hit(first + 5);
}

// cSGResource's destructor (the image's 0xa3c2f0, ours a C++ destructor) leaves its base classes' vtables at +0 and in
// the virtual base (+0x58): the game's on the original side, our compiler's on ours (the same split
// tests/sg_resource_class.cpp codes). Learnt per side from a scratch object with no name and no segment, then coded.
uint32_t gAfterBase[2][2];

void LearnBaseVTables(difftest::Context &ctx)
{
    alignas(8) static uint8_t scratch[0x60];
    static int32_t vbt[2] = {0, 0x3c};
    for (int side = 0; side < 2; ++side) {
        std::memset(scratch, 0, sizeof(scratch));
        PutP(scratch + 0x1c, vbt);
        Put(scratch + 0x20, 0xffffffffu);
        if (side)
            nGZSceneGraph::cSGResourceAdapters::Destruct(reinterpret_cast<nGZSceneGraph::cSGResource *>(scratch), nullptr);
        else
            ctx.Original<void(__thiscall *)(void *)>(0xa3c2f0)(scratch);
        gAfterBase[side][0] = Word(scratch), gAfterBase[side][1] = Word(scratch + 0x58);
    }
}

void CodeBaseVTables(uint8_t *obj, int side)
{
    if (Word(obj) == gAfterBase[side][0]) Put(obj, 0x0ba5e000u);
    if (Word(obj + 0x58) == gAfterBase[side][1]) Put(obj + 0x58, 0x0ba5e001u);
}

} // namespace

// ---- 0xa10b10: the constructor ----
DIFF_TEST(AnimResourceConst_Construct, 0xa10b10)
{
    using Fn = void *(__fastcall *)(void *, void *, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(kCtor), reinterpret_cast<Fn>(OurResCtor())};
    arfx::Scope scope;
    LearnBaseVTables(ctx);
    // No chains here: a test run before this one (-Repeat) leaves its slots pointing into blocks since freed.
    gChainSlots.clear(), gChainRecord.clear(), gRecordFirst.clear();
    gLaidBlock = gLaidRecords = nullptr;
    static const char *const names[] = {"most derived", "most derived, low byte 0", "base part", "virtual base moved"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed);
        const unsigned how = rng() % 4;
        const uint32_t mostDerived = how == 0 ? 1 : how == 1 ? (rng() | 1) << (rng() % 2 ? 8 : 0) : 0;
        const int32_t shift = how == 3 ? 4 * int32_t(1 + rng() % 2) : 0;
        const unsigned layout = rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            Start(), SetServices();
            std::mt19937 fill(layout);
            for (uint32_t off = 0; off < sizeof(gObj); off += 4) Put(gObj + off, Drawn(fill()));
            if (!mostDerived) { // a derived class's constructor set the vbptrs (and the virtual base's place)
                gVbt[0][0] = 0, gVbt[0][1] = 0x3c + shift, gVbt[1][0] = 0, gVbt[1][1] = 0x28 + shift;
                PutP(gObj + 0x1c, gVbt[0]), PutP(gObj + 0x30, gVbt[1]);
            }
            Blob &b = out[side];
            void *r = nullptr;
            Ended(b, [&] { r = fns[side](gObj, nullptr, mostDerived); });
            b.push_back(Rec(P(r)));
            Dump(b, gObj, shift != 0);
            if (shift) b.push_back(Rec(ResVtWord(Word(gObj + 0x5c + shift - 4)))), b.push_back(Word(gObj + 0x54 + shift));
            Events(b);
            EndSide(b);
        }
        paths.Hit(how == 0 ? 0 : how == 1 ? (mostDerived & 0xff ? 0 : 1) : how == 2 ? 2 : 3);
        if (how == 1 && (mostDerived & 0xff) == 0) paths.Hit(1);
        if (!svcfx::Same(ctx, out[0], out[1], "construct", seed)) return;
    }
    paths.Check(ctx, "construct");
}

// ---- 0xa10bf0: the destructor ----
DIFF_TEST(AnimResourceConst_Destruct, 0xa10bf0)
{
    using Fn = void(__fastcall *)(void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(kDtor), reinterpret_cast<Fn>(anfx::Addr(&RA::Destruct))};
    const CtorFn imageCtor = ctx.Original<CtorFn>(kCtor);
    arfx::Scope scope;
    LearnBaseVTables(ctx);
    static const char *const names[] = {"held put back", "chains released", "0x8000 records and up", "block, no header",
                                        "header, no block", "nothing loaded", "segment", "name handle",
                                        "derived vtables left", "record count lowered", "records repointed",
                                        "chains repointed", "chain count lowered", "held sees +0x3c"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 2500; ++seed) {
        std::mt19937 rng(seed);
        const State s = DrawState(rng);
        const unsigned layout = rng();
        const bool derivedLeft = rng() % 2 == 0;
        const ChainCase cc = DrawChainCase(rng);
        bool changed = false;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            Start(), SetServices();
            std::mt19937 fill(layout);
            Lay(imageCtor, gObj, s, fill);
            ArmChains(cc);
            if (derivedLeft) // a derived class's destructor left its own vtables and vtordisp: these are put back
                for (uint32_t off : {0x0u, 0x2cu, 0x54u, 0x58u}) Put(gObj + off, Drawn(fill()));
            Blob &b = out[side];
            Ended(b, [&] { fns[side](gObj, nullptr); });
            changed = gChainChanged;
            CodeBaseVTables(gObj, side);
            Dump(b, gObj);
            Events(b);
            EndSide(b);
        }
        HitState(paths, s, 0);
        if (s.segment) paths.Hit(6);
        if (s.handle) paths.Hit(7);
        if (derivedLeft) paths.Hit(8);
        if (changed) paths.Hit(8 + cc.mode);
        if (s.held && s.words[2]) paths.Hit(13);
        if (!svcfx::Same(ctx, out[0], out[1], "destruct", seed)) return;
    }
    paths.Check(ctx, "destruct");
}

// ---- 0xa10d30: the deleting destructor ----
DIFF_TEST(AnimResourceConst_DeletingDestructor, 0xa10d30)
{
    using Fn = void *(__fastcall *)(void *, void *, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(kDeleting), reinterpret_cast<Fn>(anfx::Addr(&RA::DeletingDestructor))};
    const CtorFn imageCtor = ctx.Original<CtorFn>(kCtor);
    arfx::Scope scope;
    LearnBaseVTables(ctx);
    static const char *const names[] = {"held put back", "chains released", "0x8000 records and up", "block, no header",
                                        "header, no block", "nothing loaded", "deleted", "kept",
                                        "upper flag bits"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 900; ++seed) {
        std::mt19937 rng(seed);
        const State s = DrawState(rng);
        const bool heap = rng() % 2;
        const uint32_t upper = rng() % 2 ? rng() & 0xfffffffeu : 0;
        const uint32_t flags = upper | (heap ? 1 : 0);
        const unsigned layout = rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            Start(), SetServices();
            uint8_t *obj = gObj;
            if (heap) Building([&] { obj = static_cast<uint8_t *>(::operator new(Obj::kSize)); });
            std::mt19937 fill(layout);
            Lay(imageCtor, obj, s, fill);
            Blob &b = out[side];
            void *r = nullptr;
            Ended(b, [&] { r = fns[side](obj, nullptr, flags); });
            b.push_back(Rec(P(r)));
            if (!heap) CodeBaseVTables(obj, side);
            Dump(b, heap ? nullptr : obj);
            Events(b);
            EndSide(b);
        }
        HitState(paths, s, 0);
        paths.Hit(heap ? 6 : 7);
        if (upper) paths.Hit(8);
        if (!svcfx::Same(ctx, out[0], out[1], "deleting destructor", seed)) return;
    }
    paths.Check(ctx, "deleting destructor");
}

// ---- 0xa111c0: the factory ----
DIFF_TEST(AnimResourceConst_Create, 0xa111c0)
{
    using Fn = void *(__cdecl *)();
    const Fn fns[2] = {ctx.Original<Fn>(kCreate), &Obj::Create};
    arfx::Scope scope;
    LearnBaseVTables(ctx);
    static const char *const names[] = {"created", "allocation null", "allocation throws"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 240; ++seed) {
        std::mt19937 rng(seed);
        const unsigned how = rng() % 3;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            Start(), SetServices();
            gChainSlots.clear();
            Blob &b = out[side];
            void *r = nullptr;
            Ended(b, [&] {
                gNullAt = how == 1 ? 1 : 0;
                gFailAt = how == 2 ? 1 : 0;
                r = fns[side]();
            });
            b.push_back(Rec(P(r)));
            if (r) Dump(b, static_cast<uint8_t *>(r) - Obj::kSecondaryOffset);
            Events(b);
            EndSide(b);
        }
        paths.Hit(how);
        if (!svcfx::Same(ctx, out[0], out[1], "create", seed)) return;
    }
    paths.Check(ctx, "create");
}

// The virtual base's AddRef seen through a vtable copy: what *out holds when it runs, then the image's AddRef.
using AddRefFn = uint32_t(__fastcall *)(void *, void *);
AddRefFn gImageAddRef = nullptr;
uint32_t __fastcall LoggedAddRef(void *self, void *)
{
    Ev(0x7a1), Ev(Rec(Word(gArea + 0x100)));
    return gImageAddRef(self, nullptr);
}

// ---- 0xa165b0: QueryInterface ----
DIFF_TEST(AnimResourceConst_QueryInterface, 0xa165b0)
{
    using Fn = uint32_t(__fastcall *)(void *, void *, uint32_t, void **);
    const Fn fns[2] = {ctx.Original<Fn>(kQuery), reinterpret_cast<Fn>(anfx::Addr(&RA::QueryInterface))};
    const CtorFn imageCtor = ctx.Original<CtorFn>(kCtor);
    arfx::Scope scope;
    LearnBaseVTables(ctx);
    static const uint32_t kIids[] = {0x5b0aaa74, 0x7b007916, 0x7b007917, 0x9b4bbca3, 0xbb11a53e, 0x9b11bf70,
                                     1,          0x456b8f1d, 0,          0x7b007918, 0x5b0aaa75, 0x7b017916};
    static const char *const names[] = {"no out", "serializable", "face", "resource face", "sg resource", "persist",
                                        "unknown", "upper result bytes"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1200; ++seed) {
        std::mt19937 rng(seed);
        State s;
        s.words[0] = rng() % 4 ? rng() % 8 : rng();
        const uint32_t iid = rng() % 8 ? kIids[rng() % std::size(kIids)] : rng();
        const bool noOut = rng() % 8 == 0;
        const uint32_t sentinel = Drawn(rng());
        const unsigned layout = rng();
        Blob out[2];
        uint32_t result = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            Start(), SetServices();
            std::mt19937 fill(layout);
            Lay(imageCtor, gObj, s, fill);
            { // the virtual base's (+0x58) vtable copied, its AddRef logged
                void *const *const vt = static_cast<void *const *>(Ptr(Word(gObj + 0x58)));
                for (unsigned i = 0; i < 16; ++i) gVt[0][i] = vt[i];
                gImageAddRef = reinterpret_cast<AddRefFn>(vt[1]);
                gVt[0][1] = reinterpret_cast<void *>(&LoggedAddRef);
                PutP(gObj + 0x58, gVt[0]);
            }
            Put(gArea + 0x100, sentinel);
            void **const at = noOut ? nullptr : reinterpret_cast<void **>(gArea + 0x100);
            Blob &b = out[side];
            uint32_t r = 0;
            Ended(b, [&] { r = fns[side](gObj, nullptr, iid, at); });
            b.push_back(r & 0xff), b.push_back(Rec(Word(gArea + 0x100)));
            Dump(b, gObj);
            Events(b);
            EndSide(b);
            if (!side) result = r;
        }
        if (noOut) paths.Hit(0);
        else if (iid == 0x5b0aaa74) paths.Hit(1);
        else if (iid == 0x7b007916) paths.Hit(2);
        else if (iid == 0x7b007917) paths.Hit(3);
        else if (iid == 0x9b4bbca3 || iid == 0xbb11a53e || iid == 0x9b11bf70) paths.Hit(4);
        else if (iid == 1 || iid == 0x456b8f1d) paths.Hit(5);
        else paths.Hit(6);
        if (result >> 8) paths.Hit(7);
        if (!svcfx::Same(ctx, out[0], out[1], "query interface", seed)) return;
    }
    paths.Check(ctx, "query interface");
}

// ---- 0xa177a0: the type record (this = object + 0x58) ----
DIFF_TEST(AnimResourceConst_GetTypeInfo, 0xa177a0)
{
    using Fn = void *(__fastcall *)(void *, void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(kTypeInfo),
                       reinterpret_cast<Fn>(anfx::Addr(&RA::GetTypeInfo))};
    const CtorFn imageCtor = ctx.Original<CtorFn>(kCtor);
    arfx::Scope scope;
    LearnBaseVTables(ctx);
    static const char *const names[] = {"with an image", "without an image", "name allocation null",
                                        "name allocation throws", "version byte high", "text allocation throws"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 rng(seed);
        State s;
        s.loaded = rng() % 3 ? 3 : 0; // a header (the block is not read)
        s.records = 0;
        s.version = rng() % 3 ? uint8_t(rng() % 9) : uint8_t(0x80 | rng());
        const unsigned how = rng() % 6;
        const uint32_t sentinel = Drawn(rng());
        const unsigned layout = rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            Start(), SetServices();
            std::mt19937 fill(layout);
            Lay(imageCtor, gObj, s, fill);
            for (uint32_t off = 0xfc; off < 0x110; off += 4) Put(gArea + off, sentinel);
            Blob &b = out[side];
            void *r = nullptr;
            Ended(b, [&] {
                gNullAt = how == 0 ? 1 : 0;
                // the second allocation is the name's text (18 characters, past the string's own buffer)
                gFailAt = how == 1 ? 1 : how == 2 ? 2 : 0;
                r = fns[side](gObj + Obj::kSecondaryOffset, nullptr, gArea + 0x100);
            });
            b.push_back(Rec(P(r)));
            for (uint32_t off = 0xfc; off < 0x110; off += 4) b.push_back(Rec(Word(gArea + off)));
            void *const name = Ptr(Word(gArea + 0x100));
            if (r && name) {
                Ended(b, [&] {
                    LogString(name);
                    Ev(Slot(name, 1)); // the count it was handed with, plus one
                    Ev(Slot(name, 2));
                    Ev(Slot(name, 2));
                });
            }
            Dump(b, gObj);
            Events(b);
            EndSide(b);
        }
        if (how == 0) paths.Hit(2);
        else if (how == 1) paths.Hit(3);
        else if (how == 2) paths.Hit(5);
        else paths.Hit(s.loaded ? 0 : 1);
        if (s.loaded && s.version >= 0x80) paths.Hit(4);
        if (!svcfx::Same(ctx, out[0], out[1], "type info", seed)) return;
    }
    paths.Check(ctx, "type info");
}

// ---- 0xa17610: Unload (face slot 63, this = object + 0x2c) ----
DIFF_TEST(AnimResourceConst_Unload, 0xa17610)
{
    using Fn = void(__fastcall *)(void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(kUnload), reinterpret_cast<Fn>(anfx::Addr(&RA::Unload))};
    const CtorFn imageCtor = ctx.Original<CtorFn>(kCtor);
    arfx::Scope scope;
    LearnBaseVTables(ctx);
    static const char *const names[] = {"held put back", "chains released", "0x8000 records and up", "block, no header",
                                        "header, no block", "nothing loaded", "twice", "record count lowered",
                                        "records repointed", "chains repointed", "chain count lowered"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 4000; ++seed) {
        std::mt19937 rng(seed);
        State s = DrawState(rng);
        if (s.held == 1 && rng() % 2) s.putBack = true; // not reached by Unload: the held object stays
        const bool twice = rng() % 4 == 0;
        const unsigned layout = rng();
        const ChainCase cc = DrawChainCase(rng);
        bool changed = false;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            Start(), SetServices();
            std::mt19937 fill(layout);
            Lay(imageCtor, gObj, s, fill);
            ArmChains(cc);
            Blob &b = out[side];
            Ended(b, [&] {
                fns[side](gObj + Obj::kFaceOffset, nullptr);
                if (twice) fns[side](gObj + Obj::kFaceOffset, nullptr);
            });
            changed = gChainChanged;
            Dump(b, gObj);
            Events(b);
            EndSide(b);
        }
        HitState(paths, s, 0);
        if (twice) paths.Hit(6);
        if (changed) paths.Hit(6 + cc.mode);
        if (!svcfx::Same(ctx, out[0], out[1], "unload", seed)) return;
    }
    paths.Check(ctx, "unload");
}
