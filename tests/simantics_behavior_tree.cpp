// Differential tests for cTSBehaviorTree (src/simantics/cTSBehaviorTree.*): the interface slots QueryInterface
// 0x46d0e0, GetGZCLSID 0x46a120, vf12/vf14/vf15/vf17/vf20/vf22 (0x46bd30, 0x46a7d0, 0x46e150, 0x46e0d0, 0x46a190,
// 0x46a170), the node list (AddNode 0x469910, Clear 0x469c90, IsJumpTarget 0x46c3f0, CheckNode 0x46c470, ExportTo
// 0x469cb0, SetName 0x46e170, AnalyseFlags 0x469a30, VisitGraph 0x46e3f0), SetPrimitives 0x46e120, Release
// 0x437f80, Write 0x46ef80, Read 0x46d530, the constructor 0x46a020, the deleting destructor 0x469740, the two
// vector helpers 0x176f00 / 0x14c060, plus standalone-shape vtable slots (0xdc9020 +0 / 0xdc90bc +4) and
// trap-vtable adapter checks.
//
// One work environment holds the tree buffer and 48 mock objects (nodes, sub-trees, streams, a sink, a provider,
// a validator). Their vtables are recording fakes: every call appends (code, object id, arguments) to a trace, so
// the order and arguments of every virtual call are compared, not just the results. Each case runs the original and
// then ours from the same initial state (the work environment is rebuilt from the same plan: bytes, name string,
// freshly allocated vector storage) and compares the return value (under a mask), the final state (tree bytes, name,
// vector contents and capacity, the mock objects), the trace and the node/param pools (see
// simantics_params_fixture.h, with vtable words paired via REGISTER_VT_PAIRS). Read, Write and AddNode also run
// real nodes: Read and AddNode allocate them from the pools, so the node and param pools are the fakes of the
// fixture.
#include "difftest.h"
#include "free_scope.h"
#include "game/game.h"
#include "game/vtable.h"
#include "shape.h"
#include "simantics/cTSBehaviorTree.h"
#include "simantics_params_fixture.h"
#include "vt_pairs.h"

#include <Windows.h>

#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

using namespace simfix;

struct TreeTables {
    const void *face0 = nullptr;
    const void *face4 = nullptr;
    const void *persistBase = nullptr;
};

const TreeTables &OurTreeTables()
{
    static TreeTables t;
    static bool done = false;
    if (!done) {
        alignas(8) static uint8_t buf[sizeof(cTSBehaviorTree)];
        cTSBehaviorTree *obj = ::new (buf) cTSBehaviorTree();
        t.face0 = shape::VTableAt(buf, 0);
        t.face4 = shape::VTableAt(buf, 4);
        obj->cTSBehaviorTree::~cTSBehaviorTree();
        // Read the raw storage bytes MSVC writes into +4 during ~cTSPersistResourceImpl (exact post-destructor
        // byte state compared by cTSBehaviorTree_DeletingDestructor when flags == 0).
        t.persistBase = shape::VTableAt(buf, 4);
        done = true;
    }
    return t;
}

const void *OurTreeVTable() { return OurTreeTables().face0; }
const void *OurTreePersistVTable() { return OurTreeTables().face4; }
const void *OurPersistBaseVTable() { return OurTreeTables().persistBase; }

const vtpair::Entry kTreeVtPairs[] = {
    {"cTSBehaviorTree", cTSBehaviorTree::kOriginalVTable, &OurTreeVTable},
    {"cTSBehaviorTree_Persist", cTSBehaviorTree::kOriginalPersistVTable, &OurTreePersistVTable},
    {"cTSPersistResourceImpl", cTSPersistResourceImpl::kOriginalVTable, &OurPersistBaseVTable},
};
REGISTER_VT_PAIRS(kTreeVtPairs);

bool SamePools(const Snapshot &orig, const Snapshot &ours)
{
    if (orig.size() != ours.size()) return false;
    for (size_t i = 0; i < orig.size(); ++i) {
        if (orig[i].region.size() != ours[i].region.size()) return false;
        if (!vtpair::SameBytes(orig[i].region.data(), ours[i].region.data(), orig[i].region.size())) return false;
        if (std::memcmp(orig[i].alloc, ours[i].alloc, sizeof(orig[i].alloc)) != 0) return false;
        if (orig[i].nextPage != ours[i].nextPage || orig[i].freed != ours[i].freed) return false;
    }
    return true;
}

// ----- mock objects ----------------------------------------------------------------------------------

struct Obj {
    const void *vt;      // +0x00
    uint32_t kind;       // +0x04
    uint32_t opcode;     // +0x08 (full 32 bits: garbage above the low 16 on purpose)
    uint32_t trueT;      // +0x0c
    uint32_t falseT;     // +0x10
    uint32_t flags[2];   // +0x14: a sub-tree's flags before / after its analysis
    uint32_t flagsNow;   // +0x1c
    uint32_t ret;        // +0x20
    uint8_t param[0x18]; // +0x24
    uint32_t pad[1];     // +0x3c
};
static_assert(sizeof(Obj) == 0x40, "Obj");

constexpr int kMaxObjs = 48;
constexpr int kSubTrees = 32;   // objs[32..39]: sub-trees handed out by the provider
constexpr int kStreamObj = 40;
constexpr int kSinkObj = 41;
constexpr int kProviderObj = 42;
constexpr int kValidatorObj = 43;
constexpr int kNameObj = 44; // an object handed to SetName
constexpr int kVisitorObj = 45;

struct Env {
    alignas(8) uint8_t tree[0x60];
    Obj objs[kMaxObjs];
};

Env gWork;
std::vector<uint32_t> gTrace;
uint32_t gRand = 1;
void *gFakeNodes[64];
uint32_t gFakeN = 0;     // how many nodes the tree's fake slot 22 knows
int32_t gFakeCount = 0;  // what the tree's fake slot 20 returns (low 16 bits)
uint32_t gFakeCountHigh = 0;
uint32_t gErrAt = 0xffffffffu; // slot-18 calls from this index on report an error
uint32_t gErrCalls = 0;
uint32_t gScript6[2] = {0, 0}; // the first two slot-6 reads of Read: format word and node count
uint32_t g6Calls = 0;
void *gTreeVT[38];
void *gTree2VT[13];
void *gNodeVT[26];
void *gStreamVT[24];
void *gSinkVT[32];
void *gProvVT[32];
void *gValVT[16];
void *gVisVT[8];

uint32_t NextRand()
{
    gRand ^= gRand << 13;
    gRand ^= gRand >> 17;
    gRand ^= gRand << 5;
    return gRand;
}

uint32_t Norm(const void *p)
{
    const uint8_t *q = static_cast<const uint8_t *>(p);
    if (!q) return 0;
    if (q >= gWork.tree && q < gWork.tree + 0x60) return 0x100 + static_cast<uint32_t>(q - gWork.tree);
    const uint8_t *o = reinterpret_cast<const uint8_t *>(gWork.objs);
    if (q >= o && q < o + sizeof(gWork.objs)) return 0x1000 + static_cast<uint32_t>(q - o);
    uint32_t idx = 0;
    for (PoolBase *pool : ActivePools()) {
        if (q >= pool->region && q < pool->region + kPages * kPageBytes) return 0x100000 * (idx + 1) + static_cast<uint32_t>(q - pool->region);
        ++idx;
    }
    return 0x3000;
}

void T(uint32_t code, const void *self) { gTrace.push_back(code); gTrace.push_back(Norm(self)); }
template <typename... A> void T(uint32_t code, const void *self, A... a)
{
    T(code, self);
    (gTrace.push_back(static_cast<uint32_t>(a)), ...);
}

// -- node
uint32_t __fastcall NAddRef(Obj *s, void *) { T(0x101, s); return 1; }
uint32_t __fastcall NRelease(Obj *s, void *) { T(0x102, s); return 1; }
uint32_t __fastcall NOpcode(Obj *s, void *) { T(0x103, s); return s->opcode; }
void __fastcall NSetOpcode(Obj *s, void *, uint32_t v) { T(0x105, s, v); }
uint32_t __fastcall NTrue(Obj *s, void *) { T(0x106, s); return s->trueT; }
uint32_t __fastcall NFalse(Obj *s, void *) { T(0x108, s); return s->falseT; }
void __fastcall NSetTrue(Obj *s, void *, uint32_t v) { T(0x10a, s, v); }
void __fastcall NSetFalse(Obj *s, void *, uint32_t v) { T(0x10b, s, v); }
void *__fastcall NCopyTo(Obj *s, void *, void *dest)
{
    T(0x10f, s, Norm(dest));
    std::memcpy(dest, s->param, 0x18);
    return dest;
}
uint8_t *__fastcall NGetParam(Obj *s, void *) { T(0x110, s); return s->param; }
void __fastcall NWrite(Obj *s, void *, void *stream) { T(0x114, s, Norm(stream)); }
void __fastcall NRead(Obj *s, void *, void *stream, int32_t v) { T(0x115, s, Norm(stream), v); }

// -- tree (the main tree buffer and the sub-trees)
uint32_t __fastcall TAddRef(void *s, void *) { T(0x201, s); return 1; }
uint32_t __fastcall TRelease(void *s, void *) { T(0x202, s); return 1; }
uint32_t __fastcall TFlags(Obj *s, void *) { T(0x210, s); return s->flagsNow; }
uint32_t __fastcall TCount(void *s, void *)
{
    T(0x214, s);
    return (gFakeCountHigh << 16) | (static_cast<uint32_t>(gFakeCount) & 0xffff);
}
void *__fastcall TGetNode(void *s, void *, int32_t i)
{
    T(0x216, s, i);
    return static_cast<uint32_t>(i) < gFakeN ? gFakeNodes[i] : nullptr;
}
void __fastcall TAnalyse(Obj *s, void *, void *provider)
{
    T(0x222, s, Norm(provider));
    s->flagsNow = s->flags[1];
}
void *__fastcall TDelete4(void *s, void *, uint32_t flags)
{
    T(0x2cc, s, flags);
    return s;
}

// -- provider and validator
void *__fastcall ProvGet(Obj *s, void *, uint32_t opcode)
{
    T(0x517, s, opcode);
    uint32_t k = opcode % 9;
    return k == 8 ? nullptr : &gWork.objs[kSubTrees + k];
}
uint32_t __fastcall ValCheck(Obj *s, void *, void *node)
{
    T(0x608, s, Norm(node));
    return s->ret;
}

// -- visitor (VisitGraph)
void __fastcall VisBegin(Obj *s, void *) { T(0x700, s); }
void __fastcall VisOnNode(Obj *s, void *, uint32_t idx, uint32_t tt, uint32_t ft)
{
    T(0x701, s, idx & 0xffffu, tt & 0xffffu, ft & 0xffffu);
}
void __fastcall VisOnBackEdge(Obj *s, void *, uint32_t par, uint32_t parDepth, uint32_t idx, uint32_t depth)
{
    T(0x702, s, par & 0xffffu, parDepth & 0xffffu, idx & 0xffffu, depth & 0xffffu);
}
void __fastcall VisOnUnreachable(Obj *s, void *, uint32_t idx) { T(0x703, s, idx & 0xffffu); }
void __fastcall VisEnd(Obj *s, void *) { T(0x704, s); }

// -- sink (ExportTo) — narrowed to the defined 8/16-bit parameter widths of cITSBehaviorTree's setters.
void __fastcall SinkBegin(Obj *s, void *) { T(0x41a, s); }
void __fastcall SinkVersion(Obj *s, void *, uint32_t v) { T(0x407, s, v & 0xffffu); }
void __fastcall SinkType(Obj *s, void *, uint32_t v) { T(0x40b, s, v & 0xffu); }
void __fastcall SinkArgs(Obj *s, void *, uint32_t v) { T(0x40d, s, v & 0xffu); }
void __fastcall SinkLocals(Obj *s, void *, uint32_t v) { T(0x40f, s, v & 0xffu); }
void __fastcall SinkFlags(Obj *s, void *, uint32_t v) { T(0x411, s, v & 0xffu); }
void __fastcall SinkCache(Obj *s, void *, uint32_t v) { T(0x413, s, v & 0xffu); }
void __fastcall SinkTreeVersion(Obj *s, void *, uint32_t v) { T(0x409, s, v); }
void __fastcall SinkNode(Obj *s, void *, uint32_t op, uint32_t t, uint32_t f, const uint32_t *param)
{
    T(0x418, s, op & 0xffffu, t & 0xffffu, f & 0xffffu);
    // Normalize XPrimParam's base vtable pointer (paired across image 0xe9199c and compiler-emitted XPrimParam).
    uint32_t w0 = param[0];
    if (vtpair::IsTableOf(w0, vtpair::Side::Original, XPrimParam::kBaseVTable) ||
        vtpair::IsTableOf(w0, vtpair::Side::Ours, XPrimParam::kBaseVTable)) {
        w0 = XPrimParam::kBaseVTable;
    }
    gTrace.push_back(w0);
    // Bytes +0x04..+0x14 are 16 operand bytes and mVersion; +0x15..+0x17 are unwritten padding (SimAnticsParams.h).
    for (int i = 1; i < 5; ++i) gTrace.push_back(param[i]);
    gTrace.push_back(param[5] & 0xffu);
}

// -- streams (reading and writing)
uint8_t __fastcall StrErr(void *s, void *)
{
    T(0x312, s);
    return gErrCalls++ >= gErrAt ? 1 : 0;
}
void __fastcall RdByte(void *s, void *, void *out)
{
    T(0x305, s, Norm(out));
    *static_cast<uint8_t *>(out) = static_cast<uint8_t>(NextRand() >> 7);
}
void __fastcall RdWord(void *s, void *, void *out)
{
    T(0x306, s, Norm(out));
    uint32_t n = g6Calls++;
    uint16_t v;
    if (n < 2) {
        v = static_cast<uint16_t>(gScript6[n]);
    } else {
        uint32_t r = NextRand();
        v = static_cast<uint16_t>(r % 6 == 0 ? 0 : r >> 8);
        // The opcode word of a node block read by the node's Read: mostly real opcodes (block offset 6).
        const uint8_t *q = static_cast<const uint8_t *>(out);
        for (PoolBase *pool : ActivePools())
            if (q >= pool->region && q < pool->region + kPages * kPageBytes && ((q - pool->region) & 0xf) == 6 && r % 8 != 0)
                v = static_cast<uint16_t>(((r >> 8) % 0x7e) | (r % 8 == 1 ? 0x8000 : 0));
    }
    std::memcpy(out, &v, 2);
}
void __fastcall RdWord7(void *s, void *, void *out)
{
    T(0x307, s, Norm(out));
    uint32_t r = NextRand();
    uint16_t v = static_cast<uint16_t>(r % 6 == 0 ? 0xffff : r >> 8);
    std::memcpy(out, &v, 2);
}
void __fastcall RdDword(void *s, void *, void *out)
{
    T(0x308, s, Norm(out));
    uint32_t v = NextRand();
    std::memcpy(out, &v, 4);
}
__declspec(noinline) void DirtyStackFrame()
{
    volatile char junk[512];
    for (size_t i = 0; i < sizeof(junk); ++i) junk[i] = 'Z';
}

bool gForceNoNulBlock = false;
bool gSilentRdBlock = false;

void __fastcall RdBlock(void *s, void *, void *out, uint32_t len)
{
    T(0x311, s, Norm(out), len);
    uint8_t *b = static_cast<uint8_t *>(out);
    if (gSilentRdBlock) {
        // Leave caller's buffer untouched to verify zero-initialization narrowing.
    } else if (gForceNoNulBlock) {
        for (uint32_t i = 0; i < len; ++i) b[i] = static_cast<uint8_t>('A' + (i % 26));
    } else {
        uint32_t r = NextRand();
        static constexpr uint32_t kLens[] = {0, 1, 15, 16, 17, 31, 32, 63};
        uint32_t n = r % 3 == 0 ? kLens[(r >> 4) % 8] : (r >> 4) % 64;
        for (uint32_t i = 0; i < len; ++i) b[i] = static_cast<uint8_t>(NextRand());
        for (uint32_t i = 0; i < n && i < len; ++i) b[i] = static_cast<uint8_t>('a' + NextRand() % 26);
        if (n < len) b[n] = 0;
    }
}
// Narrowed to defined widths of cIGZOStream::SetUint8 (8 bits) and SetSint16/SetUint16 (16 bits).
void __fastcall WrByte(void *s, void *, uint32_t v) { T(0x305, s, v & 0xffu); }
void __fastcall WrWord(void *s, void *, uint32_t v) { T(0x306, s, v & 0xffffu); }
void __fastcall WrWord7(void *s, void *, uint32_t v) { T(0x307, s, v & 0xffffu); }
void __fastcall WrDword(void *s, void *, uint32_t v) { T(0x308, s, v); }
void __fastcall WrBlock(void *s, void *, const uint8_t *p, uint32_t len)
{
    T(0x311, s, len);
    for (uint32_t i = 0; i < len; i += 4) {
        uint32_t w = 0;
        std::memcpy(&w, p + i, 4);
        gTrace.push_back(w);
    }
}

void InitVTables(const difftest::Context &ctx, bool reading)
{
    std::memcpy(gTreeVT, ctx.image.At(cTSBehaviorTree::kOriginalVTable), sizeof(gTreeVT));
    std::memcpy(gTree2VT, ctx.image.At(cTSBehaviorTree::kOriginalPersistVTable), sizeof(gTree2VT));
    gTreeVT[1] = reinterpret_cast<void *>(&TAddRef);
    gTreeVT[2] = reinterpret_cast<void *>(&TRelease);
    gTreeVT[16] = reinterpret_cast<void *>(&TFlags);
    gTreeVT[20] = reinterpret_cast<void *>(&TCount);
    gTreeVT[22] = reinterpret_cast<void *>(&TGetNode);
    gTreeVT[34] = reinterpret_cast<void *>(&TAnalyse);
    gTree2VT[1] = reinterpret_cast<void *>(&TAddRef);
    gTree2VT[12] = reinterpret_cast<void *>(&TDelete4);
    std::memset(gNodeVT, 0, sizeof(gNodeVT));
    gNodeVT[1] = reinterpret_cast<void *>(&NAddRef);
    gNodeVT[2] = reinterpret_cast<void *>(&NRelease);
    gNodeVT[3] = reinterpret_cast<void *>(&NOpcode);
    gNodeVT[5] = reinterpret_cast<void *>(&NSetOpcode);
    gNodeVT[6] = reinterpret_cast<void *>(&NTrue);
    gNodeVT[8] = reinterpret_cast<void *>(&NFalse);
    gNodeVT[10] = reinterpret_cast<void *>(&NSetTrue);
    gNodeVT[11] = reinterpret_cast<void *>(&NSetFalse);
    gNodeVT[15] = reinterpret_cast<void *>(&NCopyTo);
    gNodeVT[16] = reinterpret_cast<void *>(&NGetParam);
    gNodeVT[20] = reinterpret_cast<void *>(&NWrite);
    gNodeVT[21] = reinterpret_cast<void *>(&NRead);
    std::memset(gStreamVT, 0, sizeof(gStreamVT));
    gStreamVT[5] = reading ? reinterpret_cast<void *>(&RdByte) : reinterpret_cast<void *>(&WrByte);
    gStreamVT[6] = reading ? reinterpret_cast<void *>(&RdWord) : reinterpret_cast<void *>(&WrWord);
    gStreamVT[7] = reading ? reinterpret_cast<void *>(&RdWord7) : reinterpret_cast<void *>(&WrWord7);
    gStreamVT[8] = reading ? reinterpret_cast<void *>(&RdDword) : reinterpret_cast<void *>(&WrDword);
    gStreamVT[17] = reading ? reinterpret_cast<void *>(&RdBlock) : reinterpret_cast<void *>(&WrBlock);
    gStreamVT[18] = reinterpret_cast<void *>(&StrErr);
    std::memset(gSinkVT, 0, sizeof(gSinkVT));
    gSinkVT[26] = reinterpret_cast<void *>(&SinkBegin);
    gSinkVT[7] = reinterpret_cast<void *>(&SinkVersion);
    gSinkVT[11] = reinterpret_cast<void *>(&SinkType);
    gSinkVT[13] = reinterpret_cast<void *>(&SinkArgs);
    gSinkVT[15] = reinterpret_cast<void *>(&SinkLocals);
    gSinkVT[17] = reinterpret_cast<void *>(&SinkFlags);
    gSinkVT[19] = reinterpret_cast<void *>(&SinkCache);
    gSinkVT[9] = reinterpret_cast<void *>(&SinkTreeVersion);
    gSinkVT[24] = reinterpret_cast<void *>(&SinkNode);
    std::memset(gProvVT, 0, sizeof(gProvVT));
    gProvVT[23] = reinterpret_cast<void *>(&ProvGet);
    std::memset(gValVT, 0, sizeof(gValVT));
    gValVT[1] = reinterpret_cast<void *>(&NAddRef);
    gValVT[2] = reinterpret_cast<void *>(&NRelease);
    gValVT[8] = reinterpret_cast<void *>(&ValCheck);
    std::memset(gVisVT, 0, sizeof(gVisVT));
    gVisVT[0] = reinterpret_cast<void *>(&VisBegin);
    gVisVT[1] = reinterpret_cast<void *>(&VisOnNode);
    gVisVT[2] = reinterpret_cast<void *>(&VisOnBackEdge);
    gVisVT[3] = reinterpret_cast<void *>(&VisOnUnreachable);
    gVisVT[4] = reinterpret_cast<void *>(&VisEnd);
}

// ----- the plan: what the tree looks like before a call -------------------------------------------------

struct Plan {
    std::vector<int> elems;  // object indices in the node vector (-1 = nullptr)
    uint32_t cap = 0;        // vector capacity (>= elems.size())
    std::string name;        // the name string
    int32_t fakeCount = 0;   // what slot 20 returns
    uint32_t fakeHigh = 0;
    bool fakeSlots = true;   // whether the tree uses the fake slots 20/22 (otherwise the image's own)
};

struct Init {
    uint8_t tree[0x60];
    Obj objs[kMaxObjs];
};

void RandomInit(Init &in, uint32_t seed)
{
    std::mt19937 rng(seed);
    for (auto &x : in.tree) x = static_cast<uint8_t>(rng());
    for (int i = 0; i < kMaxObjs; ++i) {
        Obj &o = in.objs[i];
        std::memset(&o, 0, sizeof(o));
        o.kind = static_cast<uint32_t>(i);
        o.opcode = rng();
        o.trueT = rng();
        o.falseT = rng();
        o.flags[0] = rng();
        o.flags[1] = rng();
        o.flagsNow = o.flags[0];
        o.ret = rng();
        for (auto &x : o.param) x = static_cast<uint8_t>(rng());
        o.vt = i < kSubTrees ? static_cast<const void *>(gNodeVT) : nullptr;
        if (i >= kSubTrees && i < 40) o.vt = gTreeVT;
        if (i == kStreamObj) o.vt = gStreamVT;
        if (i == kSinkObj) o.vt = gSinkVT;
        if (i == kProviderObj) o.vt = gProvVT;
        if (i == kValidatorObj) o.vt = gValVT;
        if (i == kNameObj) o.vt = gNodeVT; // unused
        if (i == kVisitorObj) o.vt = gVisVT;
    }
}

// Rebuilds the work environment from `in` and `plan`: the tree bytes with both vtables, the name string, the
// vector in freshly allocated storage.
void Prepare(const Init &in, const Plan &plan)
{
    std::memcpy(gWork.tree, in.tree, 0x60);
    std::memcpy(gWork.objs, in.objs, sizeof(gWork.objs));
    cTSBehaviorTree *t = reinterpret_cast<cTSBehaviorTree *>(gWork.tree);
    shape::VTableAt(t, 0) = gTreeVT;
    shape::VTableAt(t, 4) = gTree2VT;
    t->mPrimitives = reinterpret_cast<cITSBehaviorPrimitives *>(&gWork.objs[kValidatorObj]);
    ::new (&t->mName) cRZString(plan.name);
    uint32_t cap = plan.cap < plan.elems.size() ? static_cast<uint32_t>(plan.elems.size()) : plan.cap;
    if (cap == 0) {
        t->mNodes.mFirst = t->mNodes.mLast = t->mNodes.mEnd = nullptr;
    } else {
        void **st = static_cast<void **>(::operator new(cap * 4));
        for (uint32_t i = 0; i < cap; ++i) {
            if (i < plan.elems.size())
                st[i] = plan.elems[i] < 0 ? nullptr : static_cast<void *>(&gWork.objs[plan.elems[i]]);
            else
                st[i] = reinterpret_cast<void *>(0xdead0000u + i);
        }
        t->mNodes.mFirst = st;
        t->mNodes.mLast = st + plan.elems.size();
        t->mNodes.mEnd = st + cap;
    }
    gFakeN = 0;
    for (int e : plan.elems)
        if (gFakeN < 64) gFakeNodes[gFakeN++] = e < 0 ? nullptr : &gWork.objs[e];
    gFakeCount = plan.fakeCount;
    gFakeCountHigh = plan.fakeHigh;
    if (!plan.fakeSlots) {
        gTreeVT[20] = GameAddress<void>(0x46a190);
        gTreeVT[22] = GameAddress<void>(0x46a170);
    } else {
        gTreeVT[20] = reinterpret_cast<void *>(&TCount);
        gTreeVT[22] = reinterpret_cast<void *>(&TGetNode);
    }
    gTrace.clear();
    gErrCalls = 0;
    g6Calls = 0;
}

struct State {
    std::vector<uint8_t> tree;
    std::string name;
    size_t nameCap = 0;
    std::vector<uint32_t> elems;
    uint32_t cap = 0;
    std::vector<uint8_t> objs;
    bool operator==(const State &o) const
    {
        return tree.size() == o.tree.size() &&
               vtpair::SameBytes(tree.data(), o.tree.data(), tree.size()) &&
               name == o.name && nameCap == o.nameCap && elems == o.elems && cap == o.cap && objs == o.objs;
    }
};

// Captures the state and tears the environment down (string, vector storage).
State Finish()
{
    cTSBehaviorTree *t = reinterpret_cast<cTSBehaviorTree *>(gWork.tree);
    State s;
    s.tree.assign(gWork.tree, gWork.tree + 0x60);
    std::memset(s.tree.data() + 0x2c, 0, 12);   // vector pointers: compared below, normalised
    std::memset(s.tree.data() + 0x44, 0, 0x18); // string internals: compared below
    s.name = t->mName.mString;
    s.nameCap = t->mName.mString.capacity();
    for (void **p = t->mNodes.mFirst; p != t->mNodes.mLast; ++p) s.elems.push_back(Norm(*p));
    s.cap = static_cast<uint32_t>(t->mNodes.mEnd - t->mNodes.mFirst);
    s.objs.assign(reinterpret_cast<uint8_t *>(gWork.objs), reinterpret_cast<uint8_t *>(gWork.objs) + sizeof(gWork.objs));
    t->mName.cRZString::~cRZString();
    if (t->mNodes.mFirst) ::operator delete(t->mNodes.mFirst);
    t->mNodes.mFirst = t->mNodes.mLast = t->mNodes.mEnd = nullptr;
    return s;
}

template <typename Orig, typename Ours>
void Run(difftest::Context &ctx, const char *what, uint32_t seed, const Init &in, const Plan &plan, Orig orig, Ours ours,
         uint32_t retMask = 0xffffffffu)
{
    Snapshot start = Take();
    Prepare(in, plan);
    uint32_t ra = orig(gWork.tree);
    State sa = Finish();
    std::vector<uint32_t> ta = gTrace;
    Snapshot pa = Take();
    Restore(start);
    Prepare(in, plan);
    uint32_t rb = ours(gWork.tree);
    State sb = Finish();
    ++ctx.cases;
    if ((ra & retMask) != (rb & retMask)) ctx.Fail("%s seed %u: original returned %08x, ours %08x", what, seed, ra, rb);
    if (!(sa == sb)) {
        const char *which = "tree bytes";
        if (vtpair::SameBytes(sa.tree.data(), sb.tree.data(), sa.tree.size()))
            which = sa.name != sb.name || sa.nameCap != sb.nameCap ? "name" : sa.elems != sb.elems || sa.cap != sb.cap ? "vector" : "mock objects";
        ctx.Fail("%s seed %u: final state differs (%s)", what, seed, which);
    }
    if (ta != gTrace) ctx.Fail("%s seed %u: recorded calls differ (%zu vs %zu words)", what, seed, ta.size(), gTrace.size());
    if (!SamePools(pa, Take())) ctx.Fail("%s seed %u: pool state differs", what, seed);
}

cTSBehaviorTree *Tree() { return reinterpret_cast<cTSBehaviorTree *>(gWork.tree); }

std::string RandomName(std::mt19937 &rng, size_t maxLen = 40)
{
    static constexpr size_t kLens[] = {0, 1, 14, 15, 16, 17, 31, 32, 0x3f, 0x40};
    size_t n = rng() % 3 == 0 ? kLens[rng() % 10] : rng() % (maxLen + 1);
    std::string s;
    for (size_t i = 0; i < n; ++i) s.push_back(static_cast<char>('A' + rng() % 50));
    return s;
}

} // namespace

// ===== small slots ===========================================================================================

DIFF_TEST(cTSBehaviorTree_GetClassId, 0x46a120)
{
    auto orig = ctx.Original<uint32_t(__thiscall *)(void *)>(0x46a120);
    uint8_t buf[0x60] = {};
    ++ctx.cases;
    if (orig(buf) != cTSBehaviorTreeAdapters::GetGZCLSID(reinterpret_cast<cTSBehaviorTree *>(buf), nullptr))
        ctx.Fail("GetClassId differs");
}

DIFF_TEST(cTSBehaviorTree_QueryInterface, 0x46d0e0)
{
    InitVTables(ctx, true);
    std::mt19937 rng(0x51);
    static constexpr uint32_t kIds[] = {1, 0x5b267c7c, 0xe4fda3d4, 0x456b8f1d, 0, 2, 0x456b8f1c, 0x456b8f1e, 0x5b267c7d, 0xffffffffu};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        Init in;
        RandomInit(in, seed);
        Plan plan;
        plan.name = RandomName(rng);
        uint32_t iid = seed % 5 == 4 ? static_cast<uint32_t>(rng()) : kIds[seed % 10];
        void *outA = reinterpret_cast<void *>(0x1234);
        void *outB = outA;
        Run(ctx, "QueryInterface", seed, in, plan,
            [&](uint8_t *t) {
                outA = reinterpret_cast<void *>(0x1234);
                return static_cast<uint32_t>(ctx.Original<uint8_t(__thiscall *)(void *, uint32_t, void **)>(0x46d0e0)(t, iid, &outA)) |
                       static_cast<uint32_t>(Norm(outA)) << 8;
            },
            [&](uint8_t *) {
                outB = reinterpret_cast<void *>(0x1234);
                return static_cast<uint32_t>(cTSBehaviorTreeAdapters::QueryInterface(Tree(), nullptr, iid, &outB)) |
                       static_cast<uint32_t>(Norm(outB)) << 8;
            });
    }
}

DIFF_TEST(cTSBehaviorTree_GetArgCount, 0x46bd30)
{
    InitVTables(ctx, true);
    auto orig = ctx.Original<uint32_t(__thiscall *)(void *)>(0x46bd30);
    std::mt19937 rng(0x12);
    std::vector<uint16_t> versions = {0x8000, 0x8001, 0x8002, 0x8003, 0x8008, 0x8009, 0x8100, 0x7fff, 0, 1, 0xffff, 0x7ffe, 0x80ff};
    for (int i = 0; i < 60; ++i) versions.push_back(static_cast<uint16_t>(rng()));
    uint32_t seed = 0;
    for (uint16_t v : versions)
        for (int b : {0, 1, 3, 4, 5, 8, 0x80, 0xff}) {
            Init in;
            RandomInit(in, ++seed);
            std::memcpy(in.tree + 0x1c, &v, 2);
            in.tree[0x21] = static_cast<uint8_t>(b);
            Plan plan;
            // Narrowing (0x46bd30): only low byte al is defined; original leaves mVersion's high byte in ah.
            Run(ctx, "GetArgCount", seed, in, plan, [&](uint8_t *t) { return orig(t); },
                [&](uint8_t *) { return static_cast<uint32_t>(cTSBehaviorTreeAdapters::GetArgCount(Tree(), nullptr)); }, 0xff);
        }
}

DIFF_TEST(cTSBehaviorTree_GetLocalCount, 0x46a7d0)
{
    InitVTables(ctx, true);
    auto orig = ctx.Original<uint32_t(__thiscall *)(void *)>(0x46a7d0);
    std::mt19937 rng(0x13);
    std::vector<uint16_t> versions = {0x8000, 0x8001, 0x8002, 0x8003, 0x8008, 0x8009, 0x8100, 0x7fff, 0, 1, 0xffff, 0x7ffe, 0x80ff};
    for (int i = 0; i < 60; ++i) versions.push_back(static_cast<uint16_t>(rng()));
    uint32_t seed = 0;
    for (uint16_t v : versions)
        for (int b : {0, 1, 3, 4, 5, 8, 0x80, 0xff}) {
            Init in;
            RandomInit(in, ++seed);
            std::memcpy(in.tree + 0x1c, &v, 2);
            in.tree[0x22] = static_cast<uint8_t>(b);
            Plan plan;
            // Narrowing (0x46a7d0): only low byte al is defined; original leaves mVersion's high byte in ah.
            Run(ctx, "GetLocalCount", seed, in, plan, [&](uint8_t *t) { return orig(t); },
                [&](uint8_t *) { return static_cast<uint32_t>(cTSBehaviorTreeAdapters::GetLocalCount(Tree(), nullptr)); }, 0xff);
        }
}

DIFF_TEST(cTSBehaviorTree_SetLocalCount, 0x46e150)
{
    InitVTables(ctx, true);
    auto orig = ctx.Original<void(__thiscall *)(void *, uint32_t)>(0x46e150);
    std::mt19937 rng(0x14);
    for (uint32_t seed = 0; seed < 100; ++seed) {
        Init in;
        RandomInit(in, seed);
        Plan plan;
        uint32_t v = rng();
        Run(ctx, "SetLocalCount", seed, in, plan, [&](uint8_t *t) { orig(t, v); return 0u; },
            [&](uint8_t *) { cTSBehaviorTreeAdapters::SetLocalCount(Tree(), nullptr, v); return 0u; });
    }
}

DIFF_TEST(cTSBehaviorTree_SetFlags, 0x46e0d0)
{
    InitVTables(ctx, true);
    auto orig = ctx.Original<void(__thiscall *)(void *, uint32_t)>(0x46e0d0);
    std::mt19937 rng(0x15);
    for (uint32_t seed = 0; seed < 100; ++seed) {
        Init in;
        RandomInit(in, seed);
        Plan plan;
        uint32_t v = rng();
        Run(ctx, "SetFlags", seed, in, plan, [&](uint8_t *t) { orig(t, v); return 0u; },
            [&](uint8_t *) { cTSBehaviorTreeAdapters::SetFlags(Tree(), nullptr, v); return 0u; });
    }
}

DIFF_TEST(cTSBehaviorTree_GetNodeCount, 0x46a190)
{
    InitVTables(ctx, true);
    auto orig = ctx.Original<uint16_t(__thiscall *)(void *)>(0x46a190);
    for (uint32_t seed = 0; seed < 100; ++seed) {
        Init in;
        RandomInit(in, seed);
        Plan plan;
        // Only ax is defined: the original leaves the upper half of eax as it was.
        Run(ctx, "GetNodeCount", seed, in, plan, [&](uint8_t *t) { return static_cast<uint32_t>(orig(t)); },
            [&](uint8_t *) { return static_cast<uint32_t>(cTSBehaviorTreeAdapters::GetNodeCount(Tree(), nullptr)); }, 0xffff);
    }
}

DIFF_TEST(cTSBehaviorTree_GetNode, 0x46a170)
{
    InitVTables(ctx, true);
    auto orig = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x46a170);
    std::mt19937 rng(0x16);
    uint32_t seed = 0;
    for (uint32_t n : {0u, 1u, 2u, 5u, 17u}) {
        for (uint32_t cap : {0u, 17u}) {
            for (uint32_t index : {0u, 1u, 2u, 4u, 5u, 16u, 17u, 18u, 0x80000000u, 0xffffffffu}) {
                Init in;
                RandomInit(in, ++seed);
                Plan plan;
                for (uint32_t i = 0; i < n; ++i) plan.elems.push_back(static_cast<int>(rng() % 30));
                plan.cap = cap > n ? cap : n;
                Run(ctx, "GetNode", seed, in, plan, [&](uint8_t *t) { return Norm(orig(t, index)); },
                    [&](uint8_t *) { return Norm(cTSBehaviorTreeAdapters::GetNode(Tree(), nullptr, index)); });
            }
        }
    }
}

DIFF_TEST(cTSBehaviorTree_SetName, 0x46e170)
{
    InitVTables(ctx, true);
    std::mt19937 rng(0x17);
    auto orig = ctx.Original<void *(__thiscall *)(void *, void *)>(0x46e170);
    for (uint32_t seed = 0; seed < 100; ++seed) {
        Init in;
        RandomInit(in, seed);
        Plan plan;
        plan.name = RandomName(rng);
        std::string text = RandomName(rng);
        cRZString arg(text.c_str());
        Run(ctx, "SetName", seed, in, plan, [&](uint8_t *t) { return Norm(orig(t, &arg)); },
            [&](uint8_t *) { return Norm(cTSBehaviorTreeAdapters::SetName(Tree(), nullptr, &arg)); });
    }
}

DIFF_TEST(cTSBehaviorTree_SetPrimitives, 0x46e120)
{
    InitVTables(ctx, true);
    auto orig = ctx.Original<void(__thiscall *)(void *, void *)>(0x46e120);
    for (int oldIdx : {-1, 0, 1}) {
        for (int newIdx : {-1, 0, 1, 2}) {
            Init in;
            RandomInit(in, static_cast<uint32_t>((oldIdx + 2) * 17 + (newIdx + 2)));
            Plan plan;
            void *oldPtr = oldIdx < 0 ? nullptr : static_cast<void *>(&gWork.objs[oldIdx]);
            void *newPtr = newIdx < 0 ? nullptr : static_cast<void *>(&gWork.objs[newIdx]);
            Run(ctx, "SetPrimitives", static_cast<uint32_t>((oldIdx + 2) * 10 + newIdx + 2), in, plan,
                [&](uint8_t *t) {
                    reinterpret_cast<cTSBehaviorTree *>(t)->mPrimitives = reinterpret_cast<cITSBehaviorPrimitives *>(oldPtr);
                    orig(t, newPtr);
                    return 0u;
                },
                [&](uint8_t *) {
                    Tree()->mPrimitives = reinterpret_cast<cITSBehaviorPrimitives *>(oldPtr);
                    Tree()->cTSBehaviorTree::SetPrimitives(reinterpret_cast<cITSBehaviorPrimitives *>(newPtr));
                    return 0u;
                });
        }
    }
}

DIFF_TEST(cTSBehaviorTree_Release, 0x437f80)
{
    InitVTables(ctx, true);
    auto orig = ctx.Original<uint32_t(__thiscall *)(void *)>(0x437f80);
    static constexpr uint32_t kCounts[] = {0, 1, 2, 3, 10, 0x80000000u, 0xffffffffu};
    for (uint32_t seed = 0; seed < 7; ++seed) {
        Init in;
        RandomInit(in, 0x900 + seed);
        uint32_t rc = kCounts[seed];
        std::memcpy(in.tree + 0x18, &rc, 4);
        Plan plan;
        Run(ctx, "Release", seed, in, plan, [&](uint8_t *t) { return orig(t); },
            [&](uint8_t *) { return Tree()->cTSBehaviorTree::Release(); });
    }
}

// ===== the node list =========================================================================================

DIFF_TEST(cTSBehaviorTree_ClearNodes, 0x469c90)
{
    InitVTables(ctx, true);
    auto orig = ctx.Original<void(__thiscall *)(void *)>(0x469c90);
    std::mt19937 rng(0x18);
    for (uint32_t seed = 0; seed < 100; ++seed) {
        Init in;
        RandomInit(in, seed);
        Plan plan;
        uint32_t n = seed % 7 == 0 ? 0 : rng() % 12;
        for (uint32_t i = 0; i < n; ++i) plan.elems.push_back(static_cast<int>(rng() % 30));
        if (seed % 5 == 1 && n) plan.elems[rng() % n] = kNameObj; // a null-free vector; objects may repeat
        plan.cap = n + rng() % 3;
        Run(ctx, "ClearNodes", seed, in, plan, [&](uint8_t *t) { orig(t); return 0u; },
            [&](uint8_t *) { cTSBehaviorTreeAdapters::ClearNodes(Tree(), nullptr); return 0u; });
    }
}

DIFF_TEST(cTSBehaviorTree_IsJumpTarget, 0x46c3f0)
{
    InitVTables(ctx, true);
    auto orig = ctx.Original<uint8_t(__thiscall *)(void *, int32_t)>(0x46c3f0);
    std::mt19937 rng(0x19);
    uint32_t seed = 0;
    for (int round = 0; round < 40; ++round) {
        Init in;
        RandomInit(in, ++seed);
        Plan plan;
        uint32_t n = rng() % 8;
        for (uint32_t i = 0; i < n; ++i) {
            int idx = static_cast<int>(i);
            plan.elems.push_back(idx);
            in.objs[idx].trueT = (rng() % 3 ? rng() % (n + 2) : 0xfffe) | (rng() % 2 ? 0xabcd0000u : 0u);
            in.objs[idx].falseT = (rng() % 3 ? rng() % (n + 2) : 0xfffe) | (rng() % 2 ? 0x12340000u : 0u);
        }
        plan.fakeCount = rng() % 5 == 0 && n ? static_cast<int32_t>(n) - static_cast<int32_t>(rng() % 2) : static_cast<int32_t>(n);
        if (rng() % 8 == 0) plan.fakeCount = -static_cast<int32_t>(rng() % 5) - 1;
        plan.fakeHigh = rng() % 2 ? rng() & 0xffff : 0;
        for (int32_t index : {-3, -1, 0, 1, 2, 3, 7, 8, 9, 0xfffe, 0x7fffffff}) {
            Run(ctx, "IsJumpTarget", seed, in, plan, [&](uint8_t *t) { return static_cast<uint32_t>(orig(t, index)); },
                [&](uint8_t *) { return static_cast<uint32_t>(cTSBehaviorTreeAdapters::IsJumpTarget(Tree(), nullptr, index)); }, 0xff);
        }
    }
    // UB-guard narrowing (0x46c3f0): failed Read can leave mNodeCount > mNodes.Size(); verify null nodes do not crash.
    {
        cTSBehaviorTree tree;
        tree.mNodeCount = 3;
        ++ctx.cases;
        if (tree.IsJumpTarget(1)) ctx.Fail("IsJumpTarget null-node narrowing: expected false");
    }
}

DIFF_TEST(cTSBehaviorTree_CheckNode, 0x46c470)
{
    InitVTables(ctx, true);
    auto orig = ctx.Original<uint8_t(__thiscall *)(void *, int16_t)>(0x46c470);
    std::mt19937 rng(0x1a);
    uint32_t seed = 0;
    for (int round = 0; round < 120; ++round) {
        Init in;
        RandomInit(in, ++seed);
        Plan plan;
        uint32_t n = rng() % 7;
        for (uint32_t i = 0; i < n; ++i) {
            int idx = static_cast<int>(i);
            plan.elems.push_back(idx);
            static constexpr uint32_t kOps[] = {0, 1, 0xff, 0x100, 0x101, 0x7fff, 0x8000, 0xffff, 0x8100};
            in.objs[idx].opcode = (rng() % 2 ? kOps[rng() % 9] : rng() % 0x200) | (rng() % 2 ? 0x55550000u : 0u);
            in.objs[idx].trueT = rng() % 4 == 0 ? 0xfffe : rng() % 6;
            in.objs[idx].falseT = rng() % 4 == 0 ? 0xfffe : rng() % 6;
            if (rng() % 3 == 0) in.objs[idx].trueT |= 0x10000;
            if (rng() % 3 == 0) in.objs[idx].falseT |= 0xabcd0000u;
        }
        in.objs[kValidatorObj].ret = rng() % 3 == 0 ? 0 : rng();
        plan.fakeCount = rng() % 6 == 0 ? static_cast<int32_t>(n) + static_cast<int32_t>(rng() % 3) - 1 : static_cast<int32_t>(n);
        if (rng() % 10 == 0) plan.fakeCount = -2;
        plan.fakeHigh = rng() % 2 ? rng() & 0xffff : 0;
        for (int16_t index : {int16_t(-2), int16_t(-1), int16_t(0), int16_t(1), int16_t(2), int16_t(3), int16_t(5), int16_t(6), int16_t(7)}) {
            Run(ctx, "CheckNode", seed, in, plan, [&](uint8_t *t) { return static_cast<uint32_t>(orig(t, index)); },
                [&](uint8_t *) { return static_cast<uint32_t>(cTSBehaviorTreeAdapters::CheckNode(Tree(), nullptr, index)); }, 0xff);
        }
    }
    // UB-guard narrowing (0x46c470): failed Read can leave mNodeCount > mNodes.Size(); verify subroutine check handles null nodes safely.
    {
        cTSBehaviorTree tree;
        cTSBehaviorNode subNode;
        subNode.mRefCount = 2;
        subNode.mOpcode = 0x100;
        subNode.mTrue = 0xfffd;
        subNode.mFalse = 0xfffc;
        void *elems[1] = {&subNode};
        tree.mNodes = {elems, elems + 1, elems + 1};
        tree.mNodeCount = 3;
        uint8_t ok = tree.CheckNode(0);
        tree.mNodes = {nullptr, nullptr, nullptr};
        ++ctx.cases;
        if (ok != 1) ctx.Fail("CheckNode null-node narrowing: expected 1, got %u", ok);
    }
}

DIFF_TEST(cTSBehaviorTree_ExportTo, 0x469cb0)
{
    InitVTables(ctx, true);
    auto orig = ctx.Original<void(__thiscall *)(void *, void *)>(0x469cb0);
    std::mt19937 rng(0x1b);
    for (uint32_t seed = 0; seed < 150; ++seed) {
        Init in;
        RandomInit(in, seed);
        Plan plan;
        uint32_t n = seed % 6 == 0 ? 0 : rng() % 8;
        for (uint32_t i = 0; i < n; ++i) plan.elems.push_back(static_cast<int>(i));
        plan.cap = n;
        uint16_t count = seed % 7 == 1 ? 0 : seed % 7 == 2 ? 0x8000 + rng() % 4 : static_cast<uint16_t>(n);
        std::memcpy(in.tree + 0x1e, &count, 2);
        Run(ctx, "ExportTo", seed, in, plan, [&](uint8_t *t) { orig(t, &gWork.objs[kSinkObj]); return 0u; },
            [&](uint8_t *) {
                cTSBehaviorTreeAdapters::ExportTo(Tree(), nullptr, reinterpret_cast<cITSBehaviorTree *>(&gWork.objs[kSinkObj]));
                return 0u;
            });
    }
    // UB-guard narrowing (0x469cb0): failed Read can leave mNodeCount > mNodes.Size(); verify null slots do not crash.
    {
        cTSBehaviorTree tree;
        tree.mNodeCount = 2;
        gWork.objs[kSinkObj].vt = gSinkVT;
        gTrace.clear();
        tree.ExportTo(reinterpret_cast<cITSBehaviorTree *>(&gWork.objs[kSinkObj]));
        ++ctx.cases;
        if (gTrace.empty()) ctx.Fail("ExportTo null-node narrowing: expected header sink calls");
    }
}

DIFF_TEST(cTSBehaviorTree_AnalyseFlags, 0x469a30)
{
    InitVTables(ctx, true);
    auto orig = ctx.Original<void(__thiscall *)(void *, void *)>(0x469a30);
    std::mt19937 rng(0x1c);
    const std::vector<uint32_t> ops = {0, 1, 2, 3, 19, 20, 21, 27, 28, 29, 49, 50, 51, 100, 125, 126, 127, 128, 0xff, 0x100, 0x101, 0x1ff, 0x2000, 0x7fff, 0x8000, 0xffff};
    for (uint32_t seed = 0; seed < 600; ++seed) {
        Init in;
        RandomInit(in, seed);
        Plan plan;
        uint32_t n = seed % 9 == 0 ? 0 : rng() % 7;
        for (uint32_t i = 0; i < n; ++i) {
            int idx = static_cast<int>(i);
            plan.elems.push_back(idx);
            in.objs[idx].opcode = (rng() % 4 ? ops[rng() % ops.size()] : rng() % 0x300) | (rng() % 2 ? 0x77770000u : 0u);
            static constexpr uint8_t kA[] = {11, 12, 13, 14, 15, 16, 17, 18, 27, 28, 29, 30, 0, 255};
            in.objs[idx].param[0xa] = rng() % 2 ? kA[rng() % 14] : rng() % 2 ? static_cast<uint8_t>(rng()) : static_cast<uint8_t>(12 + (rng() % 3) * 8 + (rng() % 3 == 0));
            in.objs[idx].param[9] = rng() % 3 ? static_cast<uint8_t>(2 + rng() % 21) : static_cast<uint8_t>(rng());
        }
        for (int k = 0; k < 9; ++k) {
            Obj &o = in.objs[kSubTrees + k];
            if (rng() % 2) o.flags[0] = (o.flags[0] & ~7u) | 1;
            o.flagsNow = o.flags[0];
        }
        uint16_t count = seed % 8 == 1 ? static_cast<uint16_t>(n + 2) : seed % 8 == 2 ? 0x8001 : seed % 8 == 3 ? 0 : static_cast<uint16_t>(n);
        std::memcpy(in.tree + 0x1e, &count, 2);
        plan.cap = n;
        if (static_cast<int16_t>(count) > static_cast<int16_t>(n)) {
            count = static_cast<uint16_t>(n);
            std::memcpy(in.tree + 0x1e, &count, 2);
        }
        Run(ctx, "AnalyseFlags", seed, in, plan, [&](uint8_t *t) { orig(t, &gWork.objs[kProviderObj]); return 0u; },
            [&](uint8_t *) {
                cTSBehaviorTreeAdapters::AnalyseFlags(Tree(), nullptr, reinterpret_cast<ifaces::cTSBehavior *>(&gWork.objs[kProviderObj]));
                return 0u;
            });
    }
    for (uint32_t a = 10; a <= 33; ++a) {
        for (uint32_t b = 0; b <= 32; ++b) {
            Init in;
            RandomInit(in, 5000 + a * 64 + b);
            Plan plan;
            plan.elems.push_back(0);
            plan.cap = 1;
            in.objs[0].opcode = 2;
            in.objs[0].param[0xa] = static_cast<uint8_t>(a == 33 ? 0xff : a);
            in.objs[0].param[9] = static_cast<uint8_t>(b == 32 ? 0xff : b);
            uint16_t count = 1;
            std::memcpy(in.tree + 0x1e, &count, 2);
            in.tree[0x23] = 0;
            Run(ctx, "AnalyseFlags(op 2)", a * 64 + b, in, plan, [&](uint8_t *t) { orig(t, &gWork.objs[kProviderObj]); return 0u; },
                [&](uint8_t *) {
                    cTSBehaviorTreeAdapters::AnalyseFlags(Tree(), nullptr, reinterpret_cast<ifaces::cTSBehavior *>(&gWork.objs[kProviderObj]));
                    return 0u;
                });
        }
    }
    // UB-guard narrowing (0x469a30): failed Read can leave mNodeCount > mNodes.Size(); verify null slots do not crash.
    {
        cTSBehaviorTree tree;
        tree.mNodeCount = 2;
        tree.AnalyseFlags(reinterpret_cast<ifaces::cTSBehavior *>(&gWork.objs[kProviderObj]));
        ++ctx.cases;
        if (tree.mFlags != 1) ctx.Fail("AnalyseFlags null-node narrowing: expected flags=1, got %u", tree.mFlags);
    }
}

DIFF_TEST(cTSBehaviorTree_VisitGraph, 0x46e3f0)
{
    InitVTables(ctx, true);
    auto orig = ctx.Original<void(__thiscall *)(void *, void *)>(0x46e3f0);
    auto runCase = [&](uint32_t seed, const Init &in, const Plan &plan) {
        Run(ctx, "VisitGraph", seed, in, plan,
            [&](uint8_t *t) { orig(t, &gWork.objs[kVisitorObj]); return 0u; },
            [&](uint8_t *) {
                cTSBehaviorTreeAdapters::VisitGraph(Tree(), nullptr, reinterpret_cast<cITSBehaviorTreeVisitor *>(&gWork.objs[kVisitorObj]));
                return 0u;
            });
    };

    // Directed graph topologies:
    // 0: empty tree (node 0 is null)
    {
        Init in;
        RandomInit(in, 1);
        Plan plan;
        plan.fakeCount = 0;
        runCase(1, in, plan);
    }
    // 1: diamond where false branch reaches node 3 in depth 1 while true branch reaches node 3 in depth 2
    //    (exercises minDepth update in Pass 1 + OnBackEdge in Pass 2 + unreachable node 4 in Pass 3)
    {
        Init in;
        RandomInit(in, 2);
        Plan plan;
        for (int i = 0; i < 5; ++i) plan.elems.push_back(i);
        plan.fakeCount = 5;
        in.objs[0].trueT = 1;
        in.objs[0].falseT = 3;
        in.objs[1].trueT = 2;
        in.objs[1].falseT = 0xfffe;
        in.objs[2].trueT = 3;
        in.objs[2].falseT = 0xfffd;
        in.objs[3].trueT = 0xfffc;
        in.objs[3].falseT = 0xffff;
        in.objs[4].trueT = 0; // unreachable
        in.objs[4].falseT = 0;
        runCase(2, in, plan);
    }
    // 2: reverse diamond (true hits 3 at depth 2 first, false hits 3 at depth 1 second -> depth < minDepth[3]!)
    {
        Init in;
        RandomInit(in, 3);
        Plan plan;
        for (int i = 0; i < 5; ++i) plan.elems.push_back(i);
        plan.fakeCount = 5;
        in.objs[0].trueT = 1;
        in.objs[0].falseT = 3;
        in.objs[1].trueT = 2;
        in.objs[1].falseT = 2; // true == false deduplication
        in.objs[2].trueT = 3;
        in.objs[2].falseT = 2; // self-loop on false
        in.objs[3].trueT = 3;  // self-loop on true
        in.objs[3].falseT = 0; // back-edge to root (minDepth[0] == 0 < depth)
        in.objs[4].trueT = 0xfffe;
        in.objs[4].falseT = 0xfffe;
        runCase(3, in, plan);
    }
    // 3: cycle 0 -> 1 -> 2 -> 0 + null node in middle + negative fakeCount
    {
        Init in;
        RandomInit(in, 4);
        Plan plan;
        plan.elems = {0, 1, -1, 3};
        plan.fakeCount = 4;
        in.objs[0].trueT = 1;
        in.objs[0].falseT = 2;
        in.objs[1].trueT = 0;
        in.objs[1].falseT = 3;
        in.objs[3].trueT = 0xfffc;
        in.objs[3].falseT = 0xfffb; // < 0xfffc, out-of-range -> null node
        runCase(4, in, plan);
    }
    // 4: 120 random graphs (DAGs, cycles, unreachable nodes, special targets 0xfffb..0xffff)
    std::mt19937 rng(0x3535);
    for (uint32_t seed = 10; seed < 130; ++seed) {
        Init in;
        RandomInit(in, seed);
        Plan plan;
        uint32_t n = rng() % 12;
        for (uint32_t i = 0; i < n; ++i) {
            plan.elems.push_back(rng() % 15 == 0 ? -1 : static_cast<int>(i));
            auto pickTarget = [&]() -> uint32_t {
                uint32_t r = rng() % 10;
                if (r == 0) return 0xfffbu;
                if (r == 1) return 0xfffcu;
                if (r == 2) return 0xfffdu;
                if (r == 3) return 0xfffeu;
                if (r == 4) return 0xffffu;
                return n ? rng() % n : 0u;
            };
            in.objs[i].trueT = pickTarget() | (rng() % 2 ? 0xaa0000u : 0u);
            in.objs[i].falseT = (rng() % 5 == 0 ? in.objs[i].trueT : pickTarget()) | (rng() % 2 ? 0x550000u : 0u);
        }
        plan.fakeCount = rng() % 10 == 0 ? -1 : static_cast<int32_t>(n);
        plan.fakeHigh = rng() % 2 ? (rng() & 0xffffu) : 0u;
        runCase(seed, in, plan);
    }
}

// ===== serialisation =========================================================================================

DIFF_TEST(cTSBehaviorTree_Write, 0x46ef80)
{
    InitVTables(ctx, false);
    auto orig = ctx.Original<uint8_t(__thiscall *)(void *, void *)>(0x46ef80);
    std::mt19937 rng(0x1d);
    for (uint32_t seed = 0; seed < 300; ++seed) {
        Init in;
        RandomInit(in, seed);
        Plan plan;
        // Names up to 0x40 bytes for differential parity. UB-guard narrowing (0x46ef80): original memcpy'd full
        // length into the 0x40-byte buffer (heap overflow); ours clamps to 0x40 bytes, verified below.
        plan.name = RandomName(rng);
        uint32_t n = seed % 6 == 0 ? 0 : rng() % 7;
        for (uint32_t i = 0; i < n; ++i) plan.elems.push_back(static_cast<int>(i));
        plan.cap = n;
        gErrAt = seed % 3 == 0 ? 0xffffffffu : rng() % (n + 6);
        Run(ctx, "Write", seed, in, plan,
            [&](uint8_t *t) { return static_cast<uint32_t>(orig(t, &gWork.objs[kStreamObj])); },
            [&](uint8_t *) {
                return static_cast<uint32_t>(cTSBehaviorTreeAdapters::Write(Tree(), nullptr, reinterpret_cast<ifaces::cIGZOStream *>(&gWork.objs[kStreamObj])));
            },
            0xff);
    }
    gErrAt = 0xffffffffu;
    // UB-guard narrowing (0x46ef80): verify our Write clamps names of length 0x41..0x50 to 0x40 bytes cleanly.
    for (size_t len = 0x41; len <= 0x50; ++len) {
        cTSBehaviorTree tree;
        std::string longName;
        longName.reserve(len);
        for (size_t i = 0; i < len; ++i) longName.push_back(static_cast<char>('a' + (i % 26)));
        tree.mName.mString = longName;
        gWork.objs[kStreamObj].vt = gStreamVT;
        gErrCalls = 0;
        gTrace.clear();
        bool ok = tree.Write(reinterpret_cast<ifaces::cIGZOStream *>(&gWork.objs[kStreamObj]));
        ++ctx.cases;
        if (!ok || gTrace.size() < 19) ctx.Fail("Write long-name narrowing len=%zu failed (ok=%d trace=%zu)", len, ok, gTrace.size());
        // WrBlock logs: tag 0x311, stream id, len(0x40), then 16 dwords of the 0x40-byte block.
        uint8_t written[0x40];
        for (size_t i = 0; i < 16; ++i) std::memcpy(written + i * 4, &gTrace[3 + i], 4);
        if (std::memcmp(written, longName.data(), 0x40) != 0)
            ctx.Fail("Write long-name narrowing len=%zu: 0x40-byte prefix mismatch", len);
    }
}

DIFF_TEST(cTSBehaviorTree_Read, 0x46d530)
{
    InitVTables(ctx, true);
    PoolFixture pool(ctx);
    NodePoolFixture npool(ctx);
    auto orig = ctx.Original<uint8_t(__thiscall *)(void *, void *)>(0x46d530);
    std::mt19937 rng(0x1e);
    std::vector<uint16_t> versions = {0, 1, 2, 3, 7, 0x7fff, 0x8000, 0x8001, 0x8002, 0x8003, 0x8004, 0x8005, 0x8006, 0x8007, 0x8008, 0x8009, 0x800a, 0xffff, 0xc000};
    const std::vector<PoolCase> cases = PoolCases(6, 127);
    uint32_t seed = 0;
    for (size_t ci = 0; ci < cases.size(); ci += 2) {
        const PoolCase &pc = cases[ci];
        pool.Randomize(pc.seed, pc.steps % 90, pc.allocOnly, pc.postFrees);
        npool.Randomize(pc.seed ^ 0x5a5a, pc.steps, pc.allocOnly, pc.postFrees);
        for (uint16_t v : versions) {
            ++seed;
            Init in;
            RandomInit(in, seed);
            Plan plan;
            plan.name = RandomName(rng);
            uint32_t before = rng() % 5;
            for (uint32_t i = 0; i < before; ++i) plan.elems.push_back(static_cast<int>(rng() % 30));
            plan.cap = before + (rng() % 3 == 0 ? 0 : rng() % 20);
            static constexpr uint16_t kCounts[] = {0, 1, 2, 5, 9, 12, 0x8000, 0xffff, 0x7fff};
            gScript6[0] = v;
            gScript6[1] = kCounts[rng() % 9];
            bool huge = (v == 0x7fff || gScript6[1] == 0x7fff);
            gErrAt = huge ? 14 + rng() % 8 : seed % 4 == 0 ? rng() % 30 : 0xffffffffu;
            uint32_t gen = seed * 2654435761u + 1;
            Run(ctx, "Read", seed, in, plan,
                [&](uint8_t *t) { gRand = gen; return static_cast<uint32_t>(orig(t, &gWork.objs[kStreamObj])); },
                [&](uint8_t *) {
                    gRand = gen;
                    return static_cast<uint32_t>(cTSBehaviorTreeAdapters::Read(Tree(), nullptr, reinterpret_cast<ifaces::cIGZIStream *>(&gWork.objs[kStreamObj])));
                },
                0xff);
        }
    }
    gErrAt = 0xffffffffu;
    // UB-guard narrowing (0x46d530): verify our Read handles a 0x40-byte name field with no NUL terminator cleanly.
    {
        cTSBehaviorTree tree;
        gWork.objs[kStreamObj].vt = gStreamVT;
        gForceNoNulBlock = true;
        g6Calls = 0;
        gScript6[0] = 0x8009;
        gScript6[1] = 0;
        gErrCalls = 0;
        gRand = 0x1234u;
        bool ok = tree.Read(reinterpret_cast<ifaces::cIGZIStream *>(&gWork.objs[kStreamObj]));
        gForceNoNulBlock = false;
        ++ctx.cases;
        std::string expected(0x40, 'A');
        for (size_t i = 0; i < 0x40; ++i) expected[i] = static_cast<char>('A' + (i % 26));
        if (!ok || tree.mName.mString != expected)
            ctx.Fail("Read no-NUL narrowing: ok=%d len=%zu", ok, tree.mName.mString.size());
    }
    // UB-guard narrowing (0x46d530): verify our Read zero-initializes the name buffer when GetVoid writes nothing.
    {
        cTSBehaviorTree tree;
        tree.mName.mString = "prior";
        gWork.objs[kStreamObj].vt = gStreamVT;
        gSilentRdBlock = true;
        g6Calls = 0;
        gScript6[0] = 0x8009;
        gScript6[1] = 0;
        gErrCalls = 0;
        gRand = 0x5678u;
        DirtyStackFrame();
        bool ok = tree.Read(reinterpret_cast<ifaces::cIGZIStream *>(&gWork.objs[kStreamObj]));
        gSilentRdBlock = false;
        ++ctx.cases;
        if (!ok || !tree.mName.mString.empty())
            ctx.Fail("Read silent-GetVoid narrowing: ok=%d len=%zu", ok, tree.mName.mString.size());
    }
}

DIFF_TEST(cTSBehaviorTree_AddNode, 0x469910)
{
    InitVTables(ctx, true);
    PoolFixture pool(ctx);
    NodePoolFixture npool(ctx);
    auto orig = ctx.Original<uint8_t(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, const void *)>(0x469910);
    std::mt19937 rng(0x1f);
    const std::vector<PoolCase> cases = PoolCases(6, 127);
    uint32_t seed = 0;
    for (size_t ci = 0; ci < cases.size(); ci += 2) {
        const PoolCase &pc = cases[ci];
        pool.Randomize(pc.seed, pc.steps % 90, pc.allocOnly, pc.postFrees);
        npool.Randomize(pc.seed ^ 0x77, pc.steps, pc.allocOnly, pc.postFrees);
        for (int k = 0; k < 6; ++k) {
            ++seed;
            Init in;
            RandomInit(in, seed);
            Plan plan;
            uint32_t n = rng() % 6;
            for (uint32_t i = 0; i < n; ++i) plan.elems.push_back(static_cast<int>(rng() % 30));
            plan.cap = k % 2 ? n : n + 1 + rng() % 4;
            plan.fakeSlots = true;
            uint32_t opcode = rng() % 3 ? rng() % 0x80 : static_cast<uint32_t>(rng());
            uint32_t tt = rng(), ff = rng();
            alignas(4) uint8_t param[0x18];
            for (auto &x : param) x = static_cast<uint8_t>(rng());
            Run(ctx, "AddNode", seed, in, plan,
                [&](uint8_t *t) { return static_cast<uint32_t>(orig(t, opcode, tt, ff, param)); },
                [&](uint8_t *) {
                    return static_cast<uint32_t>(cTSBehaviorTreeAdapters::AddNode(Tree(), nullptr, opcode, tt, ff, reinterpret_cast<const XPrimParam *>(param)));
                },
                0xff);
        }
    }
    // The size limit: a vector of 0xfffb pointers is full (no element is dereferenced).
    for (uint32_t size : {0xfffbu, 0xfffcu, 0xffffu}) {
        Init in;
        RandomInit(in, size);
        Plan plan;
        uint8_t param[0x18] = {};
        Prepare(in, plan);
        void **fake = reinterpret_cast<void **>(0x10000000);
        Tree()->mNodes.mFirst = fake;
        Tree()->mNodes.mLast = fake + size;
        Tree()->mNodes.mEnd = fake + size;
        Snapshot start = Take();
        uint8_t ra = orig(gWork.tree, 1, 2, 3, param);
        Snapshot pa = Take();
        Restore(start);
        bool rb = cTSBehaviorTreeAdapters::AddNode(Tree(), nullptr, 1, 2, 3, reinterpret_cast<const XPrimParam *>(param));
        ++ctx.cases;
        if ((ra != 0) != rb || !SamePools(pa, Take()) || Tree()->mNodes.Size() != size) ctx.Fail("AddNode at the limit %u differs", size);
        Tree()->mNodes.mFirst = Tree()->mNodes.mLast = Tree()->mNodes.mEnd = nullptr;
        Tree()->mName.cRZString::~cRZString();
    }
}

// ===== construction and destruction ==========================================================================

DIFF_TEST(cTSBehaviorTree_Create, 0x46a020)
{
    InitVTables(ctx, true);
    auto orig = ctx.Original<cTSBehaviorTree *(__cdecl *)()>(0x46a020);
    for (int i = 0; i < 20; ++i) {
        cTSBehaviorTree *a = orig();
        cTSBehaviorTree *b = cTSBehaviorTree::Create();
        ++ctx.cases;
        if (!vtpair::IsTableOf(vtpair::WordAt(b, 0), vtpair::Side::Ours, cTSBehaviorTree::kOriginalVTable) ||
            !vtpair::IsTableOf(vtpair::WordAt(b, 4), vtpair::Side::Ours, cTSBehaviorTree::kOriginalPersistVTable)) {
            ctx.Fail("Create: our tree does not carry our vtables");
        }
        std::vector<uint8_t> ba(reinterpret_cast<uint8_t *>(a), reinterpret_cast<uint8_t *>(a) + 0x60);
        std::vector<uint8_t> bb(reinterpret_cast<uint8_t *>(b), reinterpret_cast<uint8_t *>(b) + 0x60);
        // +0x25..0x27 are padding the constructor never writes.
        for (int k = 0x25; k < 0x28; ++k) ba[k] = bb[k] = 0;
        if (!vtpair::SameBytes(ba.data(), bb.data(), ba.size())) ctx.Fail("Create: the constructed objects differ");
        a->mName.cRZString::~cRZString();
        b->mName.cRZString::~cRZString();
        ::operator delete(a);
        ::operator delete(b);
    }
}

namespace {

struct HeapTree {
    uint8_t *tree = nullptr;
    void *rawStorage = nullptr; // the block to free for the vector
    void **first = nullptr;
};

HeapTree BuildHeapTree(std::mt19937 &rng, uint32_t nElems, uint32_t cap, bool big, bool owned)
{
    HeapTree h;
    h.tree = static_cast<uint8_t *>(::operator new(0x60));
    for (int i = 0; i < 0x60; ++i) h.tree[i] = static_cast<uint8_t>(rng());
    cTSBehaviorTree *t = reinterpret_cast<cTSBehaviorTree *>(h.tree);
    shape::VTableAt(t, 0) = gTreeVT;
    shape::VTableAt(t, 4) = gTree2VT;
    ::new (&t->mName) cRZString(RandomName(rng, 80));
    t->mPrimitives = owned ? reinterpret_cast<cITSBehaviorPrimitives *>(&gWork.objs[kValidatorObj]) : nullptr;
    t->mUnidentified38 = owned ? reinterpret_cast<cIGZUnknown *>(&gWork.objs[kSinkObj]) : nullptr;
    if (cap == 0) {
        t->mNodes.mFirst = t->mNodes.mLast = t->mNodes.mEnd = nullptr;
    } else if (!big) {
        h.rawStorage = ::operator new(cap * 4);
        h.first = static_cast<void **>(h.rawStorage);
    } else {
        h.rawStorage = ::operator new(cap * 4 + 0x23);
        uintptr_t a = (reinterpret_cast<uintptr_t>(h.rawStorage) + 0x23) & ~static_cast<uintptr_t>(0x1f);
        h.first = reinterpret_cast<void **>(a);
        h.first[-1] = h.rawStorage;
    }
    if (cap) {
        for (uint32_t i = 0; i < cap; ++i) h.first[i] = i < nElems ? static_cast<void *>(&gWork.objs[i % 30]) : reinterpret_cast<void *>(0xdead0000u + i);
        if (nElems > 2 && rng() % 2) h.first[1] = nullptr;
        t->mNodes.mFirst = h.first;
        t->mNodes.mLast = h.first + nElems;
        t->mNodes.mEnd = h.first + cap;
    }
    return h;
}

bool Live(void *p)
{
    return p && !difftest::FreedSinceBegin(p);
}

} // namespace

DIFF_TEST(cTSBehaviorTree_DeletingDestructor, 0x469740)
{
    InitVTables(ctx, true);
    auto orig = ctx.Original<cTSBehaviorTree *(__thiscall *)(void *, uint32_t)>(0x469740);
    gTrace.reserve(1 << 14);
    Init in;
    RandomInit(in, 99);
    for (uint32_t variant = 0; variant < 160; ++variant) {
        std::mt19937 pick(variant * 77 + 1);
        bool big = variant % 4 == 3;
        uint32_t cap = big ? (variant % 8 == 3 ? 1024 : 1024 + pick() % 40) : variant % 8 == 1 ? 1023 : pick() % 6 == 0 ? 0 : 1 + pick() % 10;
        uint32_t nElems = cap ? pick() % (cap + 1) : 0;
        bool owned = variant % 3 != 0;
        uint32_t flags = variant % 2 ? 1 : (variant % 6 == 0 ? 4 : 0);
        std::vector<uint32_t> trace[2];
        std::vector<uint8_t> after[2];
        bool freedTree[2], freedVec[2], freedStr[2];
        bool retOk[2];
        for (int side = 0; side < 2; ++side) {
            std::memcpy(gWork.objs, in.objs, sizeof(gWork.objs));
            gWork.objs[kValidatorObj].vt = gNodeVT;
            gWork.objs[kSinkObj].vt = gNodeVT;
            std::mt19937 r2(variant + 1000);
            HeapTree h = BuildHeapTree(r2, nElems, cap, big, owned);
            cTSBehaviorTree *t = reinterpret_cast<cTSBehaviorTree *>(h.tree);
            const std::string &s = t->mName.mString;
            void *strBlock = s.capacity() > 15 ? const_cast<char *>(s.data()) : nullptr;
            gTrace.clear();
            difftest::BeginFrees();
            cTSBehaviorTree *ret = side == 0 ? orig(h.tree, flags) : cTSBehaviorTreeAdapters::DeletingDestructor(t, nullptr, flags);
            retOk[side] = ret == t;
            freedTree[side] = !Live(h.tree);
            freedVec[side] = h.rawStorage ? !Live(h.rawStorage) : true;
            freedStr[side] = strBlock ? !Live(strBlock) : true;
            trace[side] = gTrace;
            if (!(flags & 1)) {
                after[side].assign(h.tree, h.tree + 0x60);
                for (int k = 0x45; k < 0x54; ++k) after[side][k] = 0; // heap pointer / small-string tail
                ::operator delete(h.tree);
            }
        }
        ++ctx.cases;
        if (trace[0] != trace[1]) ctx.Fail("destructor variant %u: recorded releases differ (%zu vs %zu words)", variant, trace[0].size(), trace[1].size());
        if (!retOk[0] || !retOk[1]) ctx.Fail("destructor variant %u: return value is not this (original %d, ours %d)", variant, retOk[0], retOk[1]);
        if (freedTree[0] != freedTree[1] || freedTree[1] != ((flags & 1) != 0)) ctx.Fail("destructor variant %u: tree block freed original %d, ours %d", variant, freedTree[0], freedTree[1]);
        if (!freedVec[0] || !freedVec[1]) ctx.Fail("destructor variant %u: vector storage freed original %d, ours %d", variant, freedVec[0], freedVec[1]);
        if (!freedStr[0] || !freedStr[1]) ctx.Fail("destructor variant %u: long name freed original %d, ours %d", variant, freedStr[0], freedStr[1]);
        if (after[0].size() != after[1].size() || !vtpair::SameBytes(after[0].data(), after[1].data(), after[0].size()))
            ctx.Fail("destructor variant %u: object bytes after differ", variant);
    }
}

DIFF_TEST(cTSBehaviorTree_VectorClear, 0x176f00)
{
    InitVTables(ctx, true);
    auto orig = ctx.Original<void(__thiscall *)(void *)>(0x176f00);
    Init in;
    RandomInit(in, 7);
    std::mt19937 rng(0x21);
    for (uint32_t k = 0; k < 80; ++k) {
        uint32_t n = k % 5 == 0 ? 0 : rng() % 9;
        uint32_t cap = n + rng() % 3;
        std::vector<uint32_t> trace[2];
        uint32_t after[2][3];
        for (int side = 0; side < 2; ++side) {
            std::memcpy(gWork.objs, in.objs, sizeof(gWork.objs));
            void **st = static_cast<void **>(::operator new(cap * 4 + 4));
            for (uint32_t i = 0; i < cap; ++i)
                st[i] = i < n ? ((i * 7 + k) % 5 == 0 ? nullptr : static_cast<void *>(&gWork.objs[i])) : reinterpret_cast<void *>(0xdead0000u + i);
            RefPtrVector v{st, st + n, st + cap};
            gTrace.clear();
            if (side == 0) orig(&v); else v.Clear();
            trace[side] = gTrace;
            after[side][0] = static_cast<uint32_t>(v.mFirst - st);
            after[side][1] = static_cast<uint32_t>(v.mLast - st);
            after[side][2] = static_cast<uint32_t>(v.mEnd - st);
            ::operator delete(st);
        }
        ++ctx.cases;
        if (trace[0] != trace[1] || std::memcmp(after[0], after[1], sizeof(after[0])) != 0) ctx.Fail("vector Clear case %u differs", k);
    }
}

DIFF_TEST(cTSBehaviorTree_VectorDestroy, 0x14c060)
{
    InitVTables(ctx, true);
    auto orig = ctx.Original<void(__thiscall *)(void *)>(0x14c060);
    gTrace.reserve(1 << 14);
    Init in;
    RandomInit(in, 8);
    std::mt19937 rng(0x22);
    for (uint32_t k = 0; k < 80; ++k) {
        bool big = k % 3 == 2;
        uint32_t cap = k % 7 == 0 ? 0 : big ? (k % 2 ? 1024 : 1024 + rng() % 50) : k % 5 == 1 ? 1023 : 1 + rng() % 12;
        uint32_t n = cap ? rng() % (cap + 1) : 0;
        std::vector<uint32_t> trace[2];
        uint32_t after[2][3];
        bool freed[2];
        for (int side = 0; side < 2; ++side) {
            std::memcpy(gWork.objs, in.objs, sizeof(gWork.objs));
            void *raw = nullptr;
            void **first = nullptr;
            if (cap) {
                if (big) {
                    raw = ::operator new(cap * 4 + 0x23);
                    first = reinterpret_cast<void **>((reinterpret_cast<uintptr_t>(raw) + 0x23) & ~static_cast<uintptr_t>(0x1f));
                    first[-1] = raw;
                } else {
                    raw = ::operator new(cap * 4);
                    first = static_cast<void **>(raw);
                }
                for (uint32_t i = 0; i < cap; ++i) first[i] = i < n && (i * 5 + k) % 4 != 0 ? static_cast<void *>(&gWork.objs[i % 30]) : nullptr;
            }
            RefPtrVector v{first, first ? first + n : nullptr, first ? first + cap : nullptr};
            gTrace.clear();
            difftest::BeginFrees();
            if (side == 0) orig(&v); else v.Destroy();
            freed[side] = raw ? !Live(raw) : true;
            trace[side] = gTrace;
            after[side][0] = reinterpret_cast<uintptr_t>(v.mFirst) != 0;
            after[side][1] = reinterpret_cast<uintptr_t>(v.mLast) != 0;
            after[side][2] = reinterpret_cast<uintptr_t>(v.mEnd) != 0;
        }
        ++ctx.cases;
        if (trace[0] != trace[1] || std::memcmp(after[0], after[1], sizeof(after[0])) != 0) ctx.Fail("vector Destroy case %u differs (trace/pointers)", k);
        if (!freed[0] || !freed[1]) ctx.Fail("vector Destroy case %u: storage freed original %d, ours %d", k, freed[0], freed[1]);
    }
}

// ===== standalone-shape vtable slots & trap-vtable adapter tests ==============================================

namespace {

uint32_t gTreeAdapterTrapHits = 0;

template <typename Fn, typename... Args>
auto CallSlot(void *face, unsigned slot, Args... args)
{
    void *const *vt = nullptr;
    std::memcpy(&vt, face, sizeof(vt));
    return reinterpret_cast<Fn>(vt[slot])(face, args...);
}

} // namespace

// Exercises ALL 38 slots of +0 (0xdc9020) and ALL 13 slots of +4 (0xdc90bc) through both the game's vtables
// (original 0x46a020 object) and our compiler-emitted vtables (cTSBehaviorTree::Create() object).
DIFF_TEST(cTSBehaviorTree_Slots, 0xdc9020)
{
    InitVTables(ctx, false);
    PoolFixture params(ctx);
    NodePoolFixture nodes(ctx);
    params.Randomize(0x501, 20, true, 0);
    nodes.Randomize(0x502, 10, true, 0);
    Snapshot start = Take();
    auto origCreate = ctx.Original<cTSBehaviorTree *(__cdecl *)()>(0x46a020);

    Init in;
    RandomInit(in, 0x503);

    struct SlotResult {
        uint32_t qi0Tree = 0, qi0Persist = 0, qi0Bad = 0;
        ptrdiff_t qi0TreeOff = 0, qi0PersistOff = 0;
        uint32_t qi4Tree = 0, qi4Persist = 0, qi4Bad = 0;
        ptrdiff_t qi4TreeOff = 0, qi4PersistOff = 0;
        uint32_t add0 = 0, add4 = 0, refCount4 = 0, rel4 = 0, rel0Final = 0;
        uint32_t clsid = 0;
        int16_t fmtVer = 0;
        uint32_t treeVer = 0, argCnt = 0, locCnt = 0;
        uint8_t treeType = 0, flags = 0, cacheFlags = 0;
        uint16_t nodeCnt = 0;
        bool hasNode0 = false, slot23Null = false, addNodeOk = false, slot25False = false;
        bool isJump = false;
        uint8_t checkNodeRes = 0;
        void *gotPrim = nullptr;
        ptrdiff_t nameOff = 0, asTree0 = 0, asTree1 = 0;
        std::string nameText;
        cGZPersistResourceKey keyAfterSet = {};
        uint32_t keyType = 0, keyGroup = 0, keyInst = 0;
        bool setKeyOk = false, setTypeOk = false, setGroupOk = false, setInstOk = false;
        uint8_t writeOk = 0, readOk = 0;
        std::vector<uint32_t> exportTrace, visitTrace, writeTrace, readTrace, primTrace;
        bool freedAtEnd = false;
    } res[2];

    for (int side = 0; side < 2; ++side) {
        Restore(start);
        std::memcpy(gWork.objs, in.objs, sizeof(gWork.objs));
        gWork.objs[kValidatorObj].vt = gValVT;
        gWork.objs[kValidatorObj].ret = 1;
        gValVT[1] = reinterpret_cast<void *>(&NAddRef);
        gValVT[2] = reinterpret_cast<void *>(&NRelease);

        cTSBehaviorTree *obj = side == 0 ? origCreate() : cTSBehaviorTree::Create();
        void *f0 = obj;
        void *f4 = reinterpret_cast<uint8_t *>(obj) + 4;
        auto &r = res[side];

        // +0 and +4 QueryInterface (slot 0), AddRef (slot 1), Release (slot 2), +4 GetRefCount (slot 11)
        void *out = nullptr;
        r.qi0Tree = CallSlot<uint8_t(__thiscall *)(void *, uint32_t, void **)>(f0, 0, cTSBehaviorTree::kIidTree, &out);
        r.qi0TreeOff = reinterpret_cast<uint8_t *>(out) - reinterpret_cast<uint8_t *>(obj);
        r.qi0Persist = CallSlot<uint8_t(__thiscall *)(void *, uint32_t, void **)>(f0, 0, cTSBehaviorTree::kIidPersistResource, &out);
        r.qi0PersistOff = reinterpret_cast<uint8_t *>(out) - reinterpret_cast<uint8_t *>(obj);
        r.qi0Bad = CallSlot<uint8_t(__thiscall *)(void *, uint32_t, void **)>(f0, 0, 0xdeadbeefu, &out);

        r.qi4Tree = CallSlot<uint8_t(__thiscall *)(void *, uint32_t, void **)>(f4, 0, cTSBehaviorTree::kIidSerializable, &out);
        r.qi4TreeOff = reinterpret_cast<uint8_t *>(out) - reinterpret_cast<uint8_t *>(obj);
        r.qi4Persist = CallSlot<uint8_t(__thiscall *)(void *, uint32_t, void **)>(f4, 0, cTSBehaviorTree::kIidUnknown, &out);
        r.qi4PersistOff = reinterpret_cast<uint8_t *>(out) - reinterpret_cast<uint8_t *>(obj);
        r.qi4Bad = CallSlot<uint8_t(__thiscall *)(void *, uint32_t, void **)>(f4, 0, 0x11111111u, &out);

        r.add0 = CallSlot<uint32_t(__thiscall *)(void *)>(f0, 1); // 5
        r.add4 = CallSlot<uint32_t(__thiscall *)(void *)>(f4, 1); // 6
        r.refCount4 = CallSlot<uint32_t(__thiscall *)(void *)>(f4, 11);
        r.rel4 = CallSlot<uint32_t(__thiscall *)(void *)>(f4, 2); // 5

        // +4 cTSPersistResourceImpl key slots 3..10
        cGZPersistResourceKey k1{0x11111111u, 0x22222222u, 0x33333333u, 0x44444444u};
        r.setKeyOk = CallSlot<uint8_t(__thiscall *)(void *, const cGZPersistResourceKey &)>(f4, 4, k1) != 0;
        r.setTypeOk = CallSlot<uint8_t(__thiscall *)(void *, uint32_t)>(f4, 8, 0xaaaa1111u) != 0;
        r.setGroupOk = CallSlot<uint8_t(__thiscall *)(void *, uint32_t)>(f4, 9, 0xbbbb2222u) != 0;
        r.setInstOk = CallSlot<uint8_t(__thiscall *)(void *, uint32_t)>(f4, 10, 0xcccc3333u) != 0;
        r.keyType = CallSlot<uint32_t(__thiscall *)(void *)>(f4, 5);
        r.keyGroup = CallSlot<uint32_t(__thiscall *)(void *)>(f4, 6);
        r.keyInst = CallSlot<uint32_t(__thiscall *)(void *)>(f4, 7);
        cGZPersistResourceKey gotKey{};
        CallSlot<cGZPersistResourceKey *(__thiscall *)(void *, cGZPersistResourceKey *)>(f4, 3, &gotKey);
        r.keyAfterSet = gotKey;

        // +0 slots 5..21 (header getters & setters)
        r.clsid = CallSlot<uint32_t(__thiscall *)(void *)>(f0, 5);
        CallSlot<void(__thiscall *)(void *, int16_t)>(f0, 7, static_cast<int16_t>(0x8009));
        r.fmtVer = CallSlot<int16_t(__thiscall *)(void *)>(f0, 6);
        CallSlot<void(__thiscall *)(void *, uint32_t)>(f0, 9, 0x00001234u);
        r.treeVer = CallSlot<uint32_t(__thiscall *)(void *)>(f0, 8);
        CallSlot<void(__thiscall *)(void *, uint8_t)>(f0, 11, uint8_t(3));
        r.treeType = CallSlot<uint8_t(__thiscall *)(void *)>(f0, 10);
        CallSlot<void(__thiscall *)(void *, uint8_t)>(f0, 13, uint8_t(5));
        r.argCnt = CallSlot<uint32_t(__thiscall *)(void *)>(f0, 12) & 0xffu;
        CallSlot<void(__thiscall *)(void *, uint32_t)>(f0, 15, 6);
        r.locCnt = CallSlot<uint32_t(__thiscall *)(void *)>(f0, 14) & 0xffu;
        CallSlot<void(__thiscall *)(void *, uint32_t)>(f0, 17, 0x12);
        r.flags = CallSlot<uint8_t(__thiscall *)(void *)>(f0, 16);
        CallSlot<void(__thiscall *)(void *, uint8_t)>(f0, 19, uint8_t(0x34));
        r.cacheFlags = CallSlot<uint8_t(__thiscall *)(void *)>(f0, 18);
        CallSlot<void(__thiscall *)(void *, uint16_t)>(f0, 21, uint16_t(99)); // no-op

        // +0 slots 29, 30 (GetPrimitives, SetPrimitives)
        gTrace.clear();
        CallSlot<void(__thiscall *)(void *, void *)>(f0, 30, &gWork.objs[kValidatorObj]);
        r.gotPrim = CallSlot<void *(__thiscall *)(void *)>(f0, 29);
        r.primTrace = gTrace;

        // +0 slots 32, 33 (GetName, SetName)
        cRZString nm("SlotsTestTree");
        CallSlot<void *(__thiscall *)(void *, const cIGZString *)>(f0, 33, &nm);
        cIGZString *namePtr = CallSlot<cIGZString *(__thiscall *)(void *)>(f0, 32);
        r.nameOff = reinterpret_cast<uint8_t *>(namePtr) - reinterpret_cast<uint8_t *>(obj);
        r.nameText = namePtr->ToChar();

        // +0 slots 24 (AddNode), 20 (GetNodeCount), 22 (GetNode), 23, 25, 27 (IsJumpTarget), 28 (CheckNode)
        alignas(4) uint8_t param[0x18] = {};
        r.addNodeOk = CallSlot<uint8_t(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, const void *)>(f0, 24, 2, 1, 0xfffd, param) != 0;
        CallSlot<uint8_t(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, const void *)>(f0, 24, 20, 0xfffc, 0xfffd, param);
        r.nodeCnt = CallSlot<uint16_t(__thiscall *)(void *)>(f0, 20);
        r.hasNode0 = CallSlot<void *(__thiscall *)(void *, uint32_t)>(f0, 22, 0) != nullptr;
        r.slot23Null = CallSlot<void *(__thiscall *)(void *, uint32_t)>(f0, 23, 0) == nullptr;
        r.slot25False = CallSlot<uint8_t(__thiscall *)(void *, uint32_t)>(f0, 25, 0) == 0;
        r.isJump = CallSlot<uint8_t(__thiscall *)(void *, int32_t)>(f0, 27, 1) != 0;
        r.checkNodeRes = CallSlot<uint8_t(__thiscall *)(void *, int16_t)>(f0, 28, int16_t(0));

        // +0 slot 34 (AnalyseFlags)
        CallSlot<void(__thiscall *)(void *, void *)>(f0, 34, &gWork.objs[kProviderObj]);

        // +0 slot 31 (ExportTo)
        gTrace.clear();
        CallSlot<void(__thiscall *)(void *, void *)>(f0, 31, &gWork.objs[kSinkObj]);
        r.exportTrace = gTrace;

        // +0 slot 35 (VisitGraph)
        gTrace.clear();
        CallSlot<void(__thiscall *)(void *, void *)>(f0, 35, &gWork.objs[kVisitorObj]);
        r.visitTrace = gTrace;

        // +0 slot 3 (Write) and slot 4 (Read)
        InitVTables(ctx, false);
        gErrAt = 0xffffffffu;
        gErrCalls = 0;
        gTrace.clear();
        r.writeOk = CallSlot<uint8_t(__thiscall *)(void *, void *)>(f0, 3, &gWork.objs[kStreamObj]);
        r.writeTrace = gTrace;

        // +0 slot 26 (ClearNodes)
        CallSlot<void(__thiscall *)(void *)>(f0, 26);

        InitVTables(ctx, true);
        gErrAt = 0xffffffffu;
        gErrCalls = 0;
        g6Calls = 0;
        gScript6[0] = 0x8009;
        gScript6[1] = 0;
        gRand = 0x7777u;
        gTrace.clear();
        r.readOk = CallSlot<uint8_t(__thiscall *)(void *, void *)>(f0, 4, &gWork.objs[kStreamObj]);
        r.readTrace = gTrace;

        // +0 slots 36, 37 (AsBehaviorTree)
        r.asTree0 = reinterpret_cast<uint8_t *>(CallSlot<void *(__thiscall *)(void *)>(f0, 36)) - reinterpret_cast<uint8_t *>(obj);
        r.asTree1 = reinterpret_cast<uint8_t *>(CallSlot<void *(__thiscall *)(void *)>(f0, 37)) - reinterpret_cast<uint8_t *>(obj);

        // Release remaining 5 refs down to 0 -> triggers +4 slot 12 (DeletingDestructor) through our vtable!
        for (int k = 0; k < 4; ++k) CallSlot<uint32_t(__thiscall *)(void *)>(f0, 2);
        difftest::BeginFrees();
        r.rel0Final = CallSlot<uint32_t(__thiscall *)(void *)>(f0, 2);
        r.freedAtEnd = !Live(obj);
    }

    ++ctx.cases;
    const auto &a = res[0];
    const auto &b = res[1];
    if (a.qi0Tree != b.qi0Tree || a.qi0Persist != b.qi0Persist || a.qi0Bad != b.qi0Bad ||
        a.qi0TreeOff != b.qi0TreeOff || a.qi0PersistOff != b.qi0PersistOff ||
        a.qi4Tree != b.qi4Tree || a.qi4Persist != b.qi4Persist || a.qi4Bad != b.qi4Bad ||
        a.qi4TreeOff != b.qi4TreeOff || a.qi4PersistOff != b.qi4PersistOff)
        ctx.Fail("cTSBehaviorTree_Slots: QI diverged");
    if (a.add0 != b.add0 || a.add4 != b.add4 || a.refCount4 != b.refCount4 ||
        a.rel4 != b.rel4 || a.rel0Final != b.rel0Final || a.freedAtEnd != b.freedAtEnd || !b.freedAtEnd)
        ctx.Fail("cTSBehaviorTree_Slots: refcount/lifetime diverged (ref4=%u/%u rel0=%u/%u freed=%d/%d)",
                 a.refCount4, b.refCount4, a.rel0Final, b.rel0Final, a.freedAtEnd, b.freedAtEnd);
    if (a.clsid != b.clsid || a.fmtVer != b.fmtVer || a.treeVer != b.treeVer || a.argCnt != b.argCnt ||
        a.locCnt != b.locCnt || a.treeType != b.treeType || a.flags != b.flags || a.cacheFlags != b.cacheFlags ||
        a.nodeCnt != b.nodeCnt || a.hasNode0 != b.hasNode0 || a.slot23Null != b.slot23Null ||
        a.addNodeOk != b.addNodeOk || a.slot25False != b.slot25False || a.isJump != b.isJump ||
        a.checkNodeRes != b.checkNodeRes || a.gotPrim != b.gotPrim ||
        a.nameOff != b.nameOff || a.nameText != b.nameText || a.asTree0 != b.asTree0 || a.asTree1 != b.asTree1)
        ctx.Fail("cTSBehaviorTree_Slots: header/node slots diverged (arg=%u/%u loc=%u/%u flags=%u/%u name=%s/%s)",
                 a.argCnt, b.argCnt, a.locCnt, b.locCnt, a.flags, b.flags, a.nameText.c_str(), b.nameText.c_str());
    if (std::memcmp(&a.keyAfterSet, &b.keyAfterSet, sizeof(a.keyAfterSet)) != 0 ||
        a.keyType != b.keyType || a.keyGroup != b.keyGroup || a.keyInst != b.keyInst ||
        a.setKeyOk != b.setKeyOk || a.setTypeOk != b.setTypeOk || a.setGroupOk != b.setGroupOk || a.setInstOk != b.setInstOk)
        ctx.Fail("cTSBehaviorTree_Slots: persist key slots diverged");
    if (a.writeOk != b.writeOk || a.readOk != b.readOk ||
        a.exportTrace != b.exportTrace || a.visitTrace != b.visitTrace ||
        a.writeTrace != b.writeTrace || a.readTrace != b.readTrace || a.primTrace != b.primTrace) {
        ctx.Fail("cTSBehaviorTree_Slots: trace/io diverged (w=%u/%u r=%u/%u exp=%d vis=%d wt=%d rt=%d pr=%d)",
                 a.writeOk, b.writeOk, a.readOk, b.readOk,
                 a.exportTrace == b.exportTrace, a.visitTrace == b.visitTrace,
                 a.writeTrace == b.writeTrace, a.readTrace == b.readTrace, a.primTrace == b.primTrace);
    }
}

// Calls every kept cTSBehaviorTreeAdapters::* entry on an original-built tree whose own slot is replaced by an
// arity-matched trap, proving adapters invoke qualified members and never dispatch back into their own slot.
DIFF_TEST(cTSBehaviorTree_Adapters, 0x46d0e0)
{
    InitVTables(ctx, false);
    PoolFixture params(ctx);
    NodePoolFixture nodes(ctx);
    params.Randomize(0x601, 20, true, 0);
    nodes.Randomize(0x602, 10, true, 0);
    auto origCreate = ctx.Original<cTSBehaviorTree *(__cdecl *)()>(0x46a020);
    cTSBehaviorTree *obj = origCreate();

    Init in;
    RandomInit(in, 0x603);
    std::memcpy(gWork.objs, in.objs, sizeof(gWork.objs));
    gWork.objs[kValidatorObj].vt = gValVT;
    gWork.objs[kValidatorObj].ret = 1;
    gValVT[1] = reinterpret_cast<void *>(&NAddRef);
    gValVT[2] = reinterpret_cast<void *>(&NRelease);
    obj->mPrimitives = reinterpret_cast<cITSBehaviorPrimitives *>(&gWork.objs[kValidatorObj]);

    void *trap0[38];
    void *trap4[13];
    std::memcpy(trap0, ctx.image.At(cTSBehaviorTree::kOriginalVTable), sizeof(trap0));
    std::memcpy(trap4, ctx.image.At(cTSBehaviorTree::kOriginalPersistVTable), sizeof(trap4));
    auto trap = [](unsigned words) { return shape::TrapFor<shape::Count<gTreeAdapterTrapHits>>(words); };
    trap0[0] = trap(2);  // QueryInterface
    trap0[3] = trap(1);  // Write
    trap0[4] = trap(1);  // Read
    trap0[5] = trap(0);  // GetGZCLSID
    trap0[12] = trap(0); // GetArgCount
    trap0[14] = trap(0); // GetLocalCount
    trap0[15] = trap(1); // SetLocalCount
    trap0[17] = trap(1); // SetFlags
    trap0[20] = trap(0); // GetNodeCount
    trap0[22] = trap(1); // GetNode
    trap0[24] = trap(4); // AddNode
    trap0[26] = trap(0); // ClearNodes
    trap0[27] = trap(1); // IsJumpTarget
    trap0[28] = trap(1); // CheckNode
    trap0[31] = trap(1); // ExportTo
    trap0[33] = trap(1); // SetName
    trap0[34] = trap(1); // AnalyseFlags
    trap0[35] = trap(1); // VisitGraph
    trap4[0] = trap(2);  // +4 QueryInterface
    trap4[12] = trap(1); // +4 DeletingDestructor
    shape::VTableAt(obj, 0) = trap0;
    shape::VTableAt(obj, 4) = trap4;

    gTreeAdapterTrapHits = 0;
    void *out = nullptr;
    cTSBehaviorTreeAdapters::QueryInterface(obj, nullptr, cTSBehaviorTree::kIidTree, &out);
    if (out != obj) ctx.Fail("Tree Adapters: QueryInterface");
    if (cTSBehaviorTreeAdapters::GetGZCLSID(obj, nullptr) != cTSBehaviorTree::kClassId) ctx.Fail("Tree Adapters: GetGZCLSID");
    cTSBehaviorTreeAdapters::SetLocalCount(obj, nullptr, 3);
    cTSBehaviorTreeAdapters::SetFlags(obj, nullptr, 2);
    (void)cTSBehaviorTreeAdapters::GetArgCount(obj, nullptr);
    (void)cTSBehaviorTreeAdapters::GetLocalCount(obj, nullptr);
    alignas(4) uint8_t param[0x18] = {};
    cTSBehaviorTreeAdapters::AddNode(obj, nullptr, 2, 0xfffc, 0xfffd, reinterpret_cast<const XPrimParam *>(param));
    if (cTSBehaviorTreeAdapters::GetNodeCount(obj, nullptr) != 1) ctx.Fail("Tree Adapters: GetNodeCount");
    if (!cTSBehaviorTreeAdapters::GetNode(obj, nullptr, 0)) ctx.Fail("Tree Adapters: GetNode");

    // IsJumpTarget, CheckNode, ExportTo, VisitGraph legitimately call GetNodeCount(20) / GetNode(22) on this:
    trap0[20] = ctx.image.At(0x46a190);
    trap0[22] = ctx.image.At(0x46a170);
    (void)cTSBehaviorTreeAdapters::IsJumpTarget(obj, nullptr, 0);
    (void)cTSBehaviorTreeAdapters::CheckNode(obj, nullptr, 0);
    cTSBehaviorTreeAdapters::ExportTo(obj, nullptr, reinterpret_cast<cITSBehaviorTree *>(&gWork.objs[kSinkObj]));
    cTSBehaviorTreeAdapters::VisitGraph(obj, nullptr, reinterpret_cast<cITSBehaviorTreeVisitor *>(&gWork.objs[kVisitorObj]));
    trap0[20] = trap(0);
    trap0[22] = trap(1);

    cTSBehaviorTreeAdapters::AnalyseFlags(obj, nullptr, reinterpret_cast<ifaces::cTSBehavior *>(&gWork.objs[kProviderObj]));
    cRZString nm("AdapterTree");
    cTSBehaviorTreeAdapters::SetName(obj, nullptr, &nm);

    InitVTables(ctx, false);
    gErrAt = 0xffffffffu;
    gErrCalls = 0;
    cTSBehaviorTreeAdapters::Write(obj, nullptr, reinterpret_cast<ifaces::cIGZOStream *>(&gWork.objs[kStreamObj]));
    cTSBehaviorTreeAdapters::ClearNodes(obj, nullptr);

    InitVTables(ctx, true);
    gErrAt = 0xffffffffu;
    gErrCalls = 0;
    g6Calls = 0;
    gScript6[0] = 0x8009;
    gScript6[1] = 0;
    cTSBehaviorTreeAdapters::Read(obj, nullptr, reinterpret_cast<ifaces::cIGZIStream *>(&gWork.objs[kStreamObj]));

    obj->mPrimitives = nullptr;
    cTSBehaviorTreeAdapters::DeletingDestructor(obj, nullptr, 1);
    ++ctx.cases;
    if (gTreeAdapterTrapHits != 0) ctx.Fail("cTSBehaviorTree_Adapters: %u trap hit(s)", gTreeAdapterTrapHits);
}
