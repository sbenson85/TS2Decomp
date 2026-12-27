// Differential tests for nTSSG::SetTraceNames (0x273590) and nTSSG::DumpSystemTracks (0x26ef60)
// (src/sg/AnimTrackDump.cpp, lane 261213w).
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "vt_pairs.h"

#include "game/game.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/cTSObject.h"
#include "rz/ServiceGetters.h"
#include "rz/cRZString.h"
#include "sg/AnimTrackDump.h"
#include "sg/AnimTrackRecords.h"
#include "sg/cAnimResourceConst.h"
#include "sg/cEventChannel.h"
#include "sg/cIAnimManager.h"
#include "sg/cIAnimRequest.h"
#include "sg/cIAnimatable.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cIChoreoRequest.h"
#include "sg/cIChoreoRequestAnim.h"
#include "sg/cIChoreoRequestLoco.h"
#include "sg/cObject.h"
#include "sg/cSGResource.h"
#include "sg/cTSSGSystem.h"
#include "world/WorldTileMath.h"

#include <windows.h>

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <new>
#include <random>
#include <string>
#include <tuple>
#include <vector>

namespace {

using nTSSG::AnimTrackRecord;
using nTSSG::AnimTrackRecords;

constexpr uint32_t kPoolRecords = 401;
constexpr uint32_t kGameStringVTable = 0xd9b470;
constexpr uint32_t kFrameworkCell = 0x10c9378;
constexpr uint32_t kSgSystemCell = 0x10cc458;

char gLog[1 << 19];
size_t gLen = 0;
bool gOverflow = false;
void Logf(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    const int n = std::vsnprintf(gLog + gLen, sizeof(gLog) - gLen, fmt, args);
    va_end(args);
    if (n < 0 || gLen + size_t(n) >= sizeof(gLog)) gOverflow = true;
    else gLen += size_t(n);
}
void ClearLog()
{
    gLen = 0;
    gLog[0] = 0;
    gOverflow = false;
}

uint32_t *TraceVector() { return GameAddress<uint32_t>(AnimTrackRecords::kTraceNames); }
uint32_t *DumpVector() { return GameAddress<uint32_t>(AnimTrackRecords::kDumpNames); }
uint8_t *ReadyByte() { return GameAddress<uint8_t>(AnimTrackRecords::kReady); }
uint32_t *NextWord() { return GameAddress<uint32_t>(AnimTrackRecords::kNext); }
void **FrameworkCell() { return GameAddress<void *>(kFrameworkCell); }
void **SgSystemCell() { return GameAddress<void *>(kSgSystemCell); }
AnimTrackRecord *Pool() { return GameAddress<AnimTrackRecord>(AnimTrackRecords::kRecords); }

struct FakeName {
    void **vt;
    const char *text;
    int32_t index;
    uint8_t pad[0x14];
};
static_assert(sizeof(FakeName) == sizeof(cRZString));
void *gNameVT[40];
const char *__fastcall NameText(FakeName *self, void *)
{
    Logf("name%d ", self->index);
    return self->text;
}
void *__fastcall NameDestroy(FakeName *self, void *, uint32_t flags)
{
    Logf("del%d/%u ", self->index, flags);
    return self;
}

struct VectorSnap {
    size_t count = 0;
    size_t cap = 0;
    std::vector<std::string> texts;
    std::vector<uint32_t> refs;
};

VectorSnap SnapshotVector(uint32_t *vecWords)
{
    VectorSnap out;
    auto *const first = reinterpret_cast<cRZString *>(static_cast<uintptr_t>(vecWords[0]));
    auto *const last = reinterpret_cast<cRZString *>(static_cast<uintptr_t>(vecWords[1]));
    auto *const end = reinterpret_cast<cRZString *>(static_cast<uintptr_t>(vecWords[2]));
    out.count = first ? static_cast<size_t>(last - first) : 0;
    out.cap = first ? static_cast<size_t>(end - first) : 0;
    for (size_t i = 0; i < out.count; ++i) {
        out.texts.push_back(first[i].mString);
        out.refs.push_back(first[i].mRefCount);
    }
    return out;
}

void DestroyVector(uint32_t *vecWords)
{
    auto *const first = reinterpret_cast<cRZString *>(static_cast<uintptr_t>(vecWords[0]));
    auto *const last = reinterpret_cast<cRZString *>(static_cast<uintptr_t>(vecWords[1]));
    auto *const end = reinterpret_cast<cRZString *>(static_cast<uintptr_t>(vecWords[2]));
    if (!first) return;
    for (cRZString *p = first; p != last; ++p) p->~cRZString();
    std::allocator<cRZString>().deallocate(first, static_cast<size_t>(end - first));
    vecWords[0] = vecWords[1] = vecWords[2] = 0;
}

void SeedFakeVector(uint32_t *vecWords, int32_t count)
{
    vecWords[0] = vecWords[1] = vecWords[2] = 0;
    if (count <= 0) return;
    cRZString *const mem = std::allocator<cRZString>().allocate(static_cast<size_t>(count));
    for (int32_t i = 0; i < count; ++i) {
        auto *f = reinterpret_cast<FakeName *>(mem + i);
        std::memset(f, 0, sizeof(*f));
        f->vt = gNameVT;
        f->text = "old";
        f->index = i;
    }
    vecWords[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(mem));
    vecWords[1] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(mem + count));
    vecWords[2] = vecWords[1];
}

struct SavedTrackGlobals {
    std::vector<uint8_t> pool;
    uint32_t traceVec[3]{}, dumpVec[3]{}, next = 0;
    uint8_t ready = 0;
    void *savedFw = nullptr;
    void *savedSg = nullptr;

    SavedTrackGlobals()
    {
        pool.assign(reinterpret_cast<uint8_t *>(Pool()), reinterpret_cast<uint8_t *>(Pool() + kPoolRecords));
        std::memcpy(traceVec, TraceVector(), sizeof(traceVec));
        std::memcpy(dumpVec, DumpVector(), sizeof(dumpVec));
        next = *NextWord();
        ready = *ReadyByte();
        savedFw = *FrameworkCell();
        savedSg = *SgSystemCell();
    }
    ~SavedTrackGlobals()
    {
        std::memcpy(Pool(), pool.data(), pool.size());
        std::memcpy(TraceVector(), traceVec, sizeof(traceVec));
        std::memcpy(DumpVector(), dumpVec, sizeof(dumpVec));
        *NextWord() = next;
        *ReadyByte() = ready;
        *FrameworkCell() = savedFw;
        *SgSystemCell() = savedSg;
    }
};

// ---- Fakes for DumpSystemTracks (0x26ef60) ----

struct FakeTSObject {
    void **vptr = vt;
    void *vt[200]{};
    int32_t cellX = 0, cellY = 0, level = 0;
    static void __fastcall GetCellPosition(FakeTSObject *self, void *, void *cellXY, int32_t *lvl, void *o3, void *o4,
                                           uint8_t *o5)
    {
        auto *xy = static_cast<int32_t *>(cellXY);
        xy[0] = self->cellX;
        xy[1] = self->cellY;
        *lvl = self->level;
        *static_cast<uint32_t *>(o3) = 0x11;
        *static_cast<uint32_t *>(o4) = 0x22;
        *o5 = 1;
        Logf("cellPos(%d,%d,%d) ", self->cellX, self->cellY, self->level);
    }
    FakeTSObject() { vt[187] = reinterpret_cast<void *>(&GetCellPosition); }
};

struct FakeEventChannel {
    void **vptr = vt;
    void *vt[24]{};
    uint32_t keyCount = 0;
    static uint32_t __fastcall Count(FakeEventChannel *self, void *)
    {
        Logf("evCnt=%u ", self->keyCount);
        return self->keyCount;
    }
    FakeEventChannel() { vt[13] = reinterpret_cast<void *>(&Count); }
};

// Minimal cIAnimResource with virtual base cISGResource at +0x10.
struct FakeAnimResource {
    struct Base {
        void **vptr;
        FakeAnimResource *parent;
    };
    void **vptr = vt;
    int32_t *vbptr = vbt;
    int32_t vbt[2] = {-4, 12}; // +4 -> +16 = &base
    uint32_t pad = 0;
    Base base{baseVt, this};

    void *vt[64]{};
    void *baseVt[26]{};

    const char *resName = "walk_anim";
    int32_t validTargets = 0;
    int32_t kind8 = 0, kind7 = 0, kind9 = 0;
    uint8_t flagBit0 = 0;
    bool chain[3] = {false, false, false};
    FakeEventChannel *evCh = nullptr;

    static void *__fastcall EventChannel(FakeAnimResource *s, void *)
    {
        Logf("evCh ");
        return s->evCh;
    }
    static int32_t __fastcall CountTargetsOfKind(FakeAnimResource *s, void *, uint32_t kind)
    {
        Logf("kind(%u) ", kind);
        if (kind == 8) return s->kind8;
        if (kind == 7) return s->kind7;
        if (kind == 9) return s->kind9;
        return 0;
    }
    static int32_t __fastcall CountValidTargets(FakeAnimResource *s, void *)
    {
        Logf("validT ");
        return s->validTargets;
    }
    static uint8_t __fastcall HeaderFlagBit0(FakeAnimResource *s, void *)
    {
        Logf("hBit0 ");
        return s->flagBit0;
    }
    static bool __fastcall AnyTargetChainMatches(FakeAnimResource *s, void *, uint32_t idx)
    {
        Logf("chain(%u) ", idx);
        return idx < 3 ? s->chain[idx] : false;
    }
    static const char *__fastcall GetName(Base *b, void *)
    {
        Logf("resName[%s] ", b->parent->resName);
        return b->parent->resName;
    }

    FakeAnimResource()
    {
        vbt[1] = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&base) - reinterpret_cast<uintptr_t>(&vbptr));
        vt[16] = reinterpret_cast<void *>(&EventChannel);
        vt[50] = reinterpret_cast<void *>(&CountTargetsOfKind);
        vt[52] = reinterpret_cast<void *>(&CountValidTargets);
        vt[53] = reinterpret_cast<void *>(&HeaderFlagBit0);
        vt[55] = reinterpret_cast<void *>(&AnyTargetChainMatches);
        baseVt[17] = reinterpret_cast<void *>(&GetName);
    }
};

struct FakeAnimRequest {
    void **vptr = vt;
    void *vt[60]{};
    const char *animName = "a2o_sit";
    const char *tag = "act";
    int32_t animType = 3;
    bool u64 = false, u74 = false, u75 = false;
    int32_t fNode = 11, fTree = 22, fThird = 33;

    static const char *__fastcall GetAnimName(FakeAnimRequest *s, void *) { return s->animName; }
    static const char *__fastcall GetTag(FakeAnimRequest *s, void *) { return s->tag; }
    static int32_t __fastcall GetAnimType(FakeAnimRequest *s, void *) { return s->animType; }
    static bool __fastcall GetU64(FakeAnimRequest *s, void *) { return s->u64; }
    static bool __fastcall GetU74(FakeAnimRequest *s, void *) { return s->u74; }
    static bool __fastcall GetU75(FakeAnimRequest *s, void *) { return s->u75; }
    static void __fastcall GetTreeFrame(FakeAnimRequest *s, void *, int32_t *a, int32_t *b, int32_t *c)
    {
        *a = s->fNode;
        *b = s->fTree;
        *c = s->fThird;
        Logf("frame(%d,%d,%d) ", *a, *b, *c);
    }

    FakeAnimRequest()
    {
        vt[29] = reinterpret_cast<void *>(&GetAnimName);
        vt[30] = reinterpret_cast<void *>(&GetTag);
        vt[32] = reinterpret_cast<void *>(&GetAnimType);
        vt[41] = reinterpret_cast<void *>(&GetU64);
        vt[45] = reinterpret_cast<void *>(&GetU74);
        vt[46] = reinterpret_cast<void *>(&GetU75);
        vt[58] = reinterpret_cast<void *>(&GetTreeFrame);
    }
};

// Fake cIChoreoRequest with virtual base cIGZUnknown at +0x20, plus sub-faces for cIChoreoRequestAnim and
// cIChoreoRequestLoco.
struct FakeChoreoRequest {
    struct UnkFace {
        void **vptr;
        FakeChoreoRequest *parent;
    };
    struct AnimFace {
        void **vptr;
        int32_t *vbptr;
        FakeChoreoRequest *parent;
    };
    struct LocoFace {
        void **vptr;
        int32_t *vbptr;
        FakeChoreoRequest *parent;
    };

    void **vptr = reqVt;
    int32_t *vbptr = reqVbt;
    int32_t reqVbt[2] = {-4, 44}; // +4 -> +48 = &unk
    AnimFace animFace{animVt, animVbt, this};
    int32_t animVbt[3] = {-4, 32, -16}; // +16 -> +48 = &unk, +16 -> +0 = this (cIChoreoRequest)
    LocoFace locoFace{locoVt, locoVbt, this};
    int32_t locoVbt[3] = {-4, 16, -32}; // +32 -> +48 = &unk, +32 -> +0 = this (cIChoreoRequest)
    UnkFace unk{unkVt, this};

    void *reqVt[64]{};
    void *animVt[12]{};
    void *locoVt[40]{};
    void *unkVt[4]{};

    bool hasAnimFace = false;
    bool hasLocoFace = false;
    bool stateWasSet = false;
    bool unidBC = false;
    bool mirrored = false;
    float rate = 1.0f;
    int32_t startTick = 100;
    FakeAnimResource *animRes = nullptr;
    void *locoPath = nullptr;
    FakeAnimRequest *matchingAnimReq = nullptr;
    int id = 0;

    static bool __fastcall QI(UnkFace *u, void *, uint32_t iid, void **out)
    {
        auto *s = u->parent;
        if (iid == nGZSceneDBAnim::cIChoreoRequestAnim::kIid && s->hasAnimFace) {
            *out = &s->animFace;
            Logf("qiAnim(%d)=1 ", s->id);
            return true;
        }
        if (iid == nGZSceneDBAnim::cIChoreoRequestLoco::kIid && s->hasLocoFace) {
            *out = &s->locoFace;
            Logf("qiLoco(%d)=1 ", s->id);
            return true;
        }
        Logf("qiReq(%d,%08x)=0 ", s->id, iid);
        return false;
    }
    static uint32_t __fastcall Release(UnkFace *u, void *)
    {
        Logf("relReq(%d) ", u->parent->id);
        return 0;
    }
    static bool __fastcall StateWasSet(FakeChoreoRequest *s, void *) { return s->stateWasSet; }
    static void *__fastcall Animation(FakeChoreoRequest *s, void *) { return s->animRes; }
    static int32_t __fastcall StartTick(FakeChoreoRequest *s, void *) { return s->startTick; }
    static bool __fastcall IsMirrored(FakeChoreoRequest *s, void *) { return s->mirrored; }
    static float __fastcall Rate(FakeChoreoRequest *s, void *) { return s->rate; }
    static bool __fastcall IsTopLevel(FakeChoreoRequest *s, void *) { return s->unidBC; }
    static void *__fastcall LocoPath(LocoFace *f, void *)
    {
        Logf("path(%d)=%d ", f->parent->id, f->parent->locoPath ? 1 : 0);
        return f->parent->locoPath;
    }

    FakeChoreoRequest()
    {
        // Fix exact offsets dynamically so layout is rock-solid.
        auto base = reinterpret_cast<uintptr_t>(this);
        auto unkOff = reinterpret_cast<uintptr_t>(&unk);
        reqVbt[1] = static_cast<int32_t>(unkOff - reinterpret_cast<uintptr_t>(&vbptr));
        animVbt[1] = static_cast<int32_t>(unkOff - reinterpret_cast<uintptr_t>(&animFace.vbptr));
        animVbt[2] = static_cast<int32_t>(base - reinterpret_cast<uintptr_t>(&animFace.vbptr));
        locoVbt[1] = static_cast<int32_t>(unkOff - reinterpret_cast<uintptr_t>(&locoFace.vbptr));
        locoVbt[2] = static_cast<int32_t>(base - reinterpret_cast<uintptr_t>(&locoFace.vbptr));

        unkVt[0] = reinterpret_cast<void *>(&QI);
        unkVt[2] = reinterpret_cast<void *>(&Release);
        reqVt[31] = reinterpret_cast<void *>(&StateWasSet);
        reqVt[34] = reinterpret_cast<void *>(&Animation);
        reqVt[35] = reinterpret_cast<void *>(&StartTick);
        reqVt[46] = reinterpret_cast<void *>(&IsMirrored);
        reqVt[49] = reinterpret_cast<void *>(&Rate);
        reqVt[61] = reinterpret_cast<void *>(&IsTopLevel);
        locoVt[18] = reinterpret_cast<void *>(&LocoPath);
    }
};

// Fake cIAnimatable with vbtable[1] = cIGZUnknown (Release), vbtable[2] = cIObject (GetNodeTag via FindExtension +
// GetOwner slot 120).
struct FakeAnimatable {
    struct UnkFace {
        void **vptr;
        FakeAnimatable *parent;
    };
    struct ObjFace {
        void **vptr;
        FakeAnimatable *parent;
    };
    struct TagExt {
        void **vptr;
        int32_t *vbptr;
        FakeAnimatable *parent;
    };
    struct TagExtUnk {
        void **vptr;
        FakeAnimatable *parent;
    };

    void **vptr = animVt;
    int32_t *vbptr = vbt;
    int32_t vbt[3] = {-4, 0, 0};
    UnkFace unk{unkVt, this};
    ObjFace obj{objVt, this};
    TagExt tagExt{tagVt, tagVbt, this};
    int32_t tagVbt[2] = {-4, 0};
    TagExtUnk tagUnk{tagUnkVt, this};

    void *animVt[32]{};
    void *unkVt[4]{};
    void *objVt[136]{};
    void *tagVt[4]{};
    void *tagUnkVt[4]{};

    const char *tagText = "SimBob";
    FakeTSObject *tsOwner = nullptr;
    int id = 0;

    static uint32_t __fastcall Release(UnkFace *u, void *)
    {
        Logf("relAnim(%d) ", u->parent->id);
        return 0;
    }
    static uint32_t __fastcall TagRelease(TagExtUnk *u, void *)
    {
        (void)u;
        return 0;
    }
    static const char *__fastcall GetTagText(TagExt *t, void *) { return t->parent->tagText; }
    static bool __fastcall FindExtension(ObjFace *o, void *, uint32_t iid, void **out, void *)
    {
        if (iid == 0x9a80964eu && o->parent->tagText != nullptr) {
            *out = &o->parent->tagExt;
            return true;
        }
        return false;
    }
    static const char *__fastcall GetNodeTagDirect(ObjFace *o, void *) { return o->parent->tagText; }
    static void *__fastcall GetOwner(ObjFace *o, void *) { return o->parent->tsOwner; }
    static void *__fastcall AnimRequestFor(FakeAnimatable *, void *, void *choreoReq)
    {
        auto *r = static_cast<FakeChoreoRequest *>(choreoReq);
        Logf("reqFor(%d)=%d ", r->id, r->matchingAnimReq ? 1 : 0);
        return r->matchingAnimReq;
    }

    FakeAnimatable()
    {
        vbt[1] = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&unk) - reinterpret_cast<uintptr_t>(&vbptr));
        vbt[2] = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&obj) - reinterpret_cast<uintptr_t>(&vbptr));
        tagVbt[1] = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&tagUnk) -
                                         reinterpret_cast<uintptr_t>(&tagExt.vbptr));
        unkVt[2] = reinterpret_cast<void *>(&Release);
        animVt[18] = reinterpret_cast<void *>(&AnimRequestFor);
        objVt[24] = reinterpret_cast<void *>(&FindExtension);
        objVt[26] = reinterpret_cast<void *>(&GetNodeTagDirect);
        objVt[120] = reinterpret_cast<void *>(&GetOwner);
        tagVt[1] = reinterpret_cast<void *>(&GetTagText);
        tagUnkVt[2] = reinterpret_cast<void *>(&TagRelease);
    }
};

struct FakeQueueOwner {
    void **vptr = vt;
    void *vt[4]{};
    FakeAnimatable *animatable = nullptr;
    static bool __fastcall QI(FakeQueueOwner *s, void *, uint32_t iid, void **out)
    {
        if (iid == nTSSG::cIAnimatable::kIid && s->animatable) {
            *out = s->animatable;
            return true;
        }
        return false;
    }
    FakeQueueOwner() { vt[0] = reinterpret_cast<void *>(&QI); }
};

struct FakeChoreoQueue {
    struct ExtFace {
        void **vptr;
        FakeChoreoQueue *parent;
    };
    void **vptr = qVt;
    int32_t *vbptr = vbt;
    int32_t vbt[2] = {-4, 0};
    ExtFace ext{extVt, this};
    void *qVt[64]{};
    void *extVt[24]{};

    FakeQueueOwner *owner = nullptr;
    std::vector<FakeChoreoRequest *> requests;

    static void *__fastcall RequestAt(FakeChoreoQueue *s, void *, int32_t idx) { return s->requests[idx]; }
    static int32_t __fastcall RequestCount(FakeChoreoQueue *s, void *) { return static_cast<int32_t>(s->requests.size()); }
    static void *__fastcall GetOwner(ExtFace *e, void *) { return e->parent->owner; }

    FakeChoreoQueue()
    {
        vbt[1] = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&ext) - reinterpret_cast<uintptr_t>(&vbptr));
        qVt[9] = reinterpret_cast<void *>(&RequestAt);
        qVt[58] = reinterpret_cast<void *>(&RequestCount);
        extVt[18] = reinterpret_cast<void *>(&GetOwner);
    }
};

struct FakeAnimManager {
    void **vptr = vt;
    void *vt[20]{};
    std::vector<FakeChoreoQueue *> queues;
    static void *__fastcall GetQueue(FakeAnimManager *s, void *, int32_t idx) { return s->queues[idx]; }
    static int32_t __fastcall QueueCount(FakeAnimManager *s, void *) { return static_cast<int32_t>(s->queues.size()); }
    FakeAnimManager()
    {
        vt[5] = reinterpret_cast<void *>(&GetQueue);
        vt[16] = reinterpret_cast<void *>(&QueueCount);
    }
};

struct FakeSGSystem {
    void **vptr = vt;
    void *vt[60]{};
    FakeAnimManager *mgr = nullptr;
    static uint32_t __fastcall Release(FakeSGSystem *, void *)
    {
        Logf("relSG ");
        return 0;
    }
    static void *__fastcall GetAnimManager(FakeSGSystem *s, void *) { return s->mgr; }
    FakeSGSystem()
    {
        vt[2] = reinterpret_cast<void *>(&Release);
        vt[51] = reinterpret_cast<void *>(&GetAnimManager);
    }
};

struct FakeFramework {
    void **vptr = vt;
    void *vt[8]{};
    FakeSGSystem *sg = nullptr;
    static bool __fastcall GetSystemService(FakeFramework *s, void *, uint32_t sid, uint32_t iid, void **out)
    {
        Logf("svc(%08x,%08x) ", sid, iid);
        if (sid == 0x9a353ce8u && iid == 0xfa353cdbu && s->sg) {
            *out = s->sg;
            return true;
        }
        return false;
    }
    FakeFramework() { vt[5] = reinterpret_cast<void *>(&GetSystemService); }
};

void ResetRecord400()
{
    AnimTrackRecord &r = Pool()[AnimTrackRecords::kRing];
    r.objectName.mString.clear();
    r.animName.mString.clear();
    std::memset(reinterpret_cast<uint8_t *>(&r) + 0x40, 0xaa, sizeof(AnimTrackRecord) - 0x40);
}

struct Record400Snap {
    std::string objName;
    std::string animName;
    uint8_t tail[sizeof(AnimTrackRecord) - 0x40]{};
};

Record400Snap SnapRecord400()
{
    Record400Snap s;
    const AnimTrackRecord &r = Pool()[AnimTrackRecords::kRing];
    s.objName = r.objectName.mString;
    s.animName = r.animName.mString;
    std::memcpy(s.tail, reinterpret_cast<const uint8_t *>(&r) + 0x40, sizeof(s.tail));
    return s;
}

void __cdecl FixedToPositionStub(float *out, const int32_t *cell, int32_t level)
{
    Logf("fixedToPos(%d,%d,%d) ", cell[0], cell[1], level);
    out[0] = static_cast<float>(cell[0]);
    out[1] = static_cast<float>(cell[1]);
    out[2] = static_cast<float>(level);
}

} // namespace

DIFF_TEST(SG_AnimDump_SetTraceNames, 0x273590)
{
    gNameVT[5] = reinterpret_cast<void *>(&NameText);
    gNameVT[33] = reinterpret_cast<void *>(&NameDestroy);
    const SavedTrackGlobals guard;

    auto origFn = reinterpret_cast<void(__cdecl *)(const char *, uint8_t)>(GameAddress(0x273590));
    std::mt19937 rng(0x273590u);

    const char *inputs[] = {
        nullptr,
        "",
        "   ",
        "SimBob",
        " SimBob ,  Chair , ,  \tTable\t ",
        ",leading,trailing,",
        "one_very_long_object_name_exceeding_sso_capacity, second_very_long_object_name_exceeding_sso",
    };

    for (int seed = 0; seed < 400; ++seed) {
        const char *list = inputs[seed % (sizeof(inputs) / sizeof(inputs[0]))];
        const uint8_t ready = static_cast<uint8_t>(rng() & 0xffu);
        const int32_t oldCount = static_cast<int32_t>(rng() % 5);

        auto run = [&](bool ours) {
            SeedFakeVector(TraceVector(), oldCount);
            *ReadyByte() = static_cast<uint8_t>(~ready);
            ClearLog();
            int64_t blocks = 0;
            {
                difftest::AllocationCounter allocs;
                if (ours) nTSSG::SetTraceNames(list, ready);
                else origFn(list, ready);
                blocks = allocs.Blocks();
            }
            const uint8_t gotReady = *ReadyByte();
            const VectorSnap snap = SnapshotVector(TraceVector());
            const std::string log(gLog, gLen);
            DestroyVector(TraceVector());
            return std::tuple{gotReady, snap, log, blocks};
        };

        const auto [rOrig, vOrig, lOrig, bOrig] = run(false);
        const auto [rOurs, vOurs, lOurs, bOurs] = run(true);
        ++ctx.cases;
        if (rOrig != rOurs || vOrig.count != vOurs.count || vOrig.texts != vOurs.texts || vOrig.refs != vOurs.refs ||
            lOrig != lOurs || bOrig != bOurs) {
            ctx.Fail("seed %d: ready %u/%u count %zu/%zu blocks %lld/%lld log '%s' vs '%s'", seed, rOrig, rOurs,
                     vOrig.count, vOurs.count, bOrig, bOurs, lOrig.c_str(), lOurs.c_str());
            return;
        }
    }
}

DIFF_TEST(SG_AnimDump_SystemTracks, 0x26ef60)
{
    const SavedTrackGlobals guard;
    const shape::StandIn fixedStub(0x7dcc00, &worldmath::FixedToPosition, &FixedToPositionStub);
    auto origFn = reinterpret_cast<void(__cdecl *)(const char *)>(GameAddress(0x26ef60));

    // Warm up cRZString / vector globals before counting allocations.
    std::mt19937 rng(0x26ef60u);

    const char *filters[] = {nullptr, "Sim", "Bob,Chair", "NoMatch"};
    const char *resNames[] = {"a2o_sit_anim", "a2o_sit", "short", "_anim"};

    for (int seed = 0; seed < 300; ++seed) {
        const char *filter = filters[seed % 4];
        const bool cachedSg = (seed & 1) != 0;
        const bool hasMgr = (seed % 7) != 0;

        FakeFramework fw;
        FakeSGSystem sg;
        FakeAnimManager mgr;
        fw.sg = &sg;
        sg.mgr = hasMgr ? &mgr : nullptr;

        // Build up to 3 queues covering null queue, null owner, QI fail, empty tag, non-match tag, and matching queues
        // with all 4 request recording branches.
        FakeTSObject tsObj;
        tsObj.cellX = static_cast<int32_t>(rng() % 200) - 100;
        tsObj.cellY = static_cast<int32_t>(rng() % 200) - 100;
        tsObj.level = static_cast<int32_t>(rng() % 4);

        FakeEventChannel evCh;
        evCh.keyCount = rng() % 50;

        FakeAnimResource res;
        res.resName = resNames[rng() % 4];
        res.validTargets = static_cast<int32_t>(rng() % 10);
        res.kind8 = static_cast<int32_t>(rng() % 5);
        res.kind7 = static_cast<int32_t>(rng() % 5);
        res.kind9 = static_cast<int32_t>(rng() % 5);
        res.flagBit0 = static_cast<uint8_t>(rng() & 1);
        res.chain[0] = (rng() & 1) != 0;
        res.chain[1] = (rng() & 1) != 0;
        res.chain[2] = (rng() & 1) != 0;
        res.evCh = (rng() & 1) ? &evCh : nullptr;

        FakeAnimRequest animReq;
        animReq.animName = "custom_anim_name";
        animReq.tag = "lat";
        animReq.animType = static_cast<int32_t>(rng() % 6);
        animReq.u64 = (rng() & 1) != 0;
        animReq.u74 = (rng() & 1) != 0;
        animReq.u75 = (rng() & 1) != 0;
        animReq.fNode = static_cast<int32_t>(rng() % 100);
        animReq.fTree = static_cast<int32_t>(rng() % 100);
        animReq.fThird = static_cast<int32_t>(rng() % 100);

        int dummyPath = 1;
        FakeChoreoRequest reqs[4];
        for (int r = 0; r < 4; ++r) {
            reqs[r].id = r;
            reqs[r].hasAnimFace = (rng() & 1) != 0;
            reqs[r].animRes = (rng() % 4 != 0) ? &res : nullptr;
            reqs[r].stateWasSet = (rng() & 1) != 0;
            reqs[r].mirrored = (rng() & 1) != 0;
            reqs[r].rate = (rng() % 3 == 0) ? -1.5f : ((rng() & 1) ? 0.0f : 2.0f);
            reqs[r].startTick = static_cast<int32_t>(rng() % 10000);
            const int branch = (seed + r) % 5;
            if (branch == 0) {
                reqs[r].unidBC = true;
                reqs[r].hasLocoFace = true;
                reqs[r].locoPath = (rng() & 1) ? &dummyPath : nullptr;
            } else if (branch == 1) {
                reqs[r].unidBC = true;
                reqs[r].hasLocoFace = false;
                reqs[r].matchingAnimReq = &animReq;
            } else if (branch == 2) {
                reqs[r].unidBC = true;
                reqs[r].hasLocoFace = false;
                reqs[r].matchingAnimReq = nullptr;
            } else if (branch == 3) {
                reqs[r].unidBC = false;
            } else {
                reqs[r].unidBC = false;
                reqs[r].animRes = nullptr;
            }
        }

        FakeAnimatable anims[2];
        anims[0].id = 0;
        anims[0].tagText = (seed % 5 == 0) ? "" : ((seed % 5 == 1) ? nullptr : "SimBob_objt");
        anims[0].tsOwner = (seed & 2) ? &tsObj : nullptr;
        anims[1].id = 1;
        anims[1].tagText = "Chair";
        anims[1].tsOwner = &tsObj;

        FakeQueueOwner owners[2];
        owners[0].animatable = (seed % 6 == 0) ? nullptr : &anims[0];
        owners[1].animatable = &anims[1];

        FakeChoreoQueue queues[2];
        queues[0].owner = (seed % 8 == 0) ? nullptr : &owners[0];
        queues[0].requests = {&reqs[0], &reqs[1]};
        queues[1].owner = &owners[1];
        queues[1].requests = {&reqs[2], &reqs[3]};

        mgr.queues.clear();
        if (seed % 9 == 0) mgr.queues.push_back(nullptr);
        mgr.queues.push_back(&queues[0]);
        mgr.queues.push_back(&queues[1]);

        auto run = [&](bool ours) {
            *FrameworkCell() = &fw;
            *SgSystemCell() = cachedSg ? &sg : nullptr;
            DumpVector()[0] = DumpVector()[1] = DumpVector()[2] = 0;
            ResetRecord400();
            ClearLog();
            if (ours) nTSSG::DumpSystemTracks(filter);
            else origFn(filter);
            const Record400Snap rec = SnapRecord400();
            const VectorSnap dSnap = SnapshotVector(DumpVector());
            const std::string log(gLog, gLen);
            DestroyVector(DumpVector());
            return std::tuple{rec, dSnap, log, *SgSystemCell()};
        };

        const auto [recOrig, dOrig, lOrig, sgOrig] = run(false);
        const auto [recOurs, dOurs, lOurs, sgOurs] = run(true);
        ++ctx.cases;
        if (recOrig.objName != recOurs.objName || recOrig.animName != recOurs.animName ||
            std::memcmp(recOrig.tail, recOurs.tail, sizeof(recOrig.tail)) != 0 || dOrig.texts != dOurs.texts ||
            lOrig != lOurs || sgOrig != sgOurs) {
            ctx.Fail("seed %d: obj '%s'/'%s' anim '%s'/'%s' log '%s' vs '%s'", seed, recOrig.objName.c_str(),
                     recOurs.objName.c_str(), recOrig.animName.c_str(), recOurs.animName.c_str(), lOrig.c_str(),
                     lOurs.c_str());
            return;
        }
    }
}
