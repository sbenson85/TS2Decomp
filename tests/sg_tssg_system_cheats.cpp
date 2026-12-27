// Differential tests for all 6 cTSSGSystemCheats::Execute (vf4) bodies (src/sg/cTSSGSystemCheats.cpp, lane 261213w):
//   0x3a06e0 cDisplayAnimBillboardCheat::Execute
//   0x3a08e0 cDisplayAnimListCheat::Execute
//   0x3a0ea0 cOverrideLotLightingState::Execute
//   0x3a0ff0 cSetSimOverrideCheat::Execute
//   0x3a1540 cSlowMotionCheat::Execute
//   0x3a16d0 cStretchSkeletonCheat::Execute
#include "code_patch.h"
#include "difftest.h"

#include "game/game.h"
#include "gz/CommandParser.h"
#include "gz/cArguments.h"
#include "gz/cIGZString.h"
#include "rz/cRZString.h"
#include "sg/AnimTrackDump.h"
#include "sg/AnimTrackRecords.h"
#include "sg/SGUtilities.h"
#include "sg/cIAnimatable.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cTSSGSystemHelpers.h"

#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <random>
#include <string>
#include <tuple>
#include <vector>

namespace {

constexpr uint32_t kFrameworkCell = 0x10c9378;
constexpr uint32_t kGlobalsCell = 0x10cc288;
constexpr uint32_t kSgSystemCell = 0x10cc458;
constexpr uint32_t kWorldDbCell = 0x10cc45c;

char gLog[1 << 18];
size_t gLen = 0;
void Logf(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    const int n = std::vsnprintf(gLog + gLen, sizeof(gLog) - gLen, fmt, args);
    va_end(args);
    if (n > 0 && gLen + size_t(n) < sizeof(gLog)) gLen += size_t(n);
}
void ClearLog()
{
    gLen = 0;
    gLog[0] = 0;
}

uint32_t *TraceVector() { return GameAddress<uint32_t>(nTSSG::AnimTrackRecords::kTraceNames); }
uint32_t *DumpVector() { return GameAddress<uint32_t>(nTSSG::AnimTrackRecords::kDumpNames); }
uint8_t *ReadyByte() { return GameAddress<uint8_t>(nTSSG::AnimTrackRecords::kReady); }
void **FrameworkCell() { return GameAddress<void *>(kFrameworkCell); }
void **GlobalsCell() { return GameAddress<void *>(kGlobalsCell); }
void **SgSystemCell() { return GameAddress<void *>(kSgSystemCell); }
void **WorldDbCell() { return GameAddress<void *>(kWorldDbCell); }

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

std::vector<std::string> ReadVectorTexts(uint32_t *vecWords)
{
    std::vector<std::string> out;
    auto *const first = reinterpret_cast<cRZString *>(static_cast<uintptr_t>(vecWords[0]));
    auto *const last = reinterpret_cast<cRZString *>(static_cast<uintptr_t>(vecWords[1]));
    if (!first) return out;
    for (cRZString *p = first; p != last; ++p) out.push_back(p->mString);
    return out;
}

struct SavedCells {
    void *fw = nullptr, *globals = nullptr, *sg = nullptr, *world = nullptr;
    uint32_t traceVec[3]{}, dumpVec[3]{};
    uint8_t ready = 0;
    SavedCells()
    {
        fw = *FrameworkCell();
        globals = *GlobalsCell();
        sg = *SgSystemCell();
        world = *WorldDbCell();
        std::memcpy(traceVec, TraceVector(), sizeof(traceVec));
        std::memcpy(dumpVec, DumpVector(), sizeof(dumpVec));
        ready = *ReadyByte();
    }
    ~SavedCells()
    {
        *FrameworkCell() = fw;
        *GlobalsCell() = globals;
        *SgSystemCell() = sg;
        *WorldDbCell() = world;
        std::memcpy(TraceVector(), traceVec, sizeof(traceVec));
        std::memcpy(DumpVector(), dumpVec, sizeof(dumpVec));
        *ReadyByte() = ready;
    }
};

// ---- Shared Fake Arguments ----
struct FakeArgs {
    void **vptr = vt;
    void *vt[16]{};
    std::vector<const char *> args;
    int32_t switchCount = 0;
    const char *pos[4]{};

    static const char *__fastcall Argument(FakeArgs *s, void *, uint32_t idx)
    {
        Logf("arg(%u) ", idx);
        return idx < s->args.size() ? s->args[idx] : nullptr;
    }
    static int32_t __fastcall Count(FakeArgs *s, void *)
    {
        Logf("cnt=%zu ", s->args.size());
        return static_cast<int32_t>(s->args.size());
    }
    static int32_t __fastcall SwitchCount(FakeArgs *s, void *)
    {
        Logf("sw=%d ", s->switchCount);
        return s->switchCount;
    }
    static const char *const *__fastcall PositionalExactly(FakeArgs *s, void *, uint32_t n)
    {
        Logf("pos(%u) ", n);
        return s->pos;
    }

    FakeArgs()
    {
        vt[4] = reinterpret_cast<void *>(&Argument);
        vt[7] = reinterpret_cast<void *>(&Count);
        vt[9] = reinterpret_cast<void *>(&SwitchCount);
        vt[11] = reinterpret_cast<void *>(&PositionalExactly);
    }

    nGZCommandParser::cIArguments *AsIface() { return reinterpret_cast<nGZCommandParser::cIArguments *>(this); }
};

struct FakeParser {
    void **vptr = vt;
    void *vt[40]{};
    float floatVal = 1.0f;
    uint32_t uintVal = 0;

    static float __fastcall EvalFloat(FakeParser *s, void *, const char *txt)
    {
        Logf("evalF(%s) ", txt ? txt : "null");
        return s->floatVal;
    }
    static uint32_t __fastcall EvalUint(FakeParser *s, void *, const char *txt)
    {
        Logf("evalU(%s) ", txt ? txt : "null");
        return s->uintVal;
    }
    FakeParser()
    {
        vt[31] = reinterpret_cast<void *>(&EvalFloat);
        vt[33] = reinterpret_cast<void *>(&EvalUint);
    }
};

struct FakeFramework {
    void **vptr = vt;
    void *vt[8]{};
    void *sg = nullptr;
    void *world = nullptr;
    void *persist = nullptr;

    static bool __fastcall GetSystemService(FakeFramework *s, void *, uint32_t sid, uint32_t iid, void **out)
    {
        Logf("svc(%08x,%08x) ", sid, iid);
        if (sid == 0x9a353ce8u && iid == 0xfa353cdbu && s->sg) {
            *out = s->sg;
            return true;
        }
        if (sid == 0x4a037ee3u && iid == 0x49ff7d6fu && s->world) {
            *out = s->world;
            return true;
        }
        if (sid == 0x056b906eu && iid == 0x9af5e924u && s->persist) {
            *out = s->persist;
            return true;
        }
        return false;
    }
    FakeFramework() { vt[5] = reinterpret_cast<void *>(&GetSystemService); }
};

// ---- Fakes for DisplayAnimBillboard (0x3a06e0) ----
struct FakeBillboardAnimatable {
    struct UnkFace {
        void **vptr;
        FakeBillboardAnimatable *parent;
    };
    struct ObjFace {
        void **vptr;
        FakeBillboardAnimatable *parent;
    };
    void **vptr = animVt;
    int32_t *vbptr = vbt;
    int32_t vbt[3] = {-4, 0, 0};
    UnkFace unk{unkVt, this};
    ObjFace obj{objVt, this};
    void *animVt[4]{};
    void *unkVt[4]{};
    void *objVt[40]{};
    const char *tag = "SimBob";
    int id = 0;

    static uint32_t __fastcall Release(UnkFace *u, void *)
    {
        Logf("relA(%d) ", u->parent->id);
        return 0;
    }
    static bool __fastcall FindExtension(ObjFace *, void *, uint32_t, void **, void *) { return false; }
    static const char *__fastcall GetTag(ObjFace *o, void *) { return o->parent->tag; }
    FakeBillboardAnimatable()
    {
        vbt[1] = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&unk) - reinterpret_cast<uintptr_t>(&vbptr));
        vbt[2] = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&obj) - reinterpret_cast<uintptr_t>(&vbptr));
        unkVt[2] = reinterpret_cast<void *>(&Release);
        objVt[24] = reinterpret_cast<void *>(&FindExtension);
        objVt[26] = reinterpret_cast<void *>(&GetTag);
    }
};

struct FakeBillboardOwner {
    void **vptr = vt;
    void *vt[4]{};
    FakeBillboardAnimatable *anim = nullptr;
    static bool __fastcall QI(FakeBillboardOwner *s, void *, uint32_t iid, void **out)
    {
        if (iid == nTSSG::cIAnimatable::kIid && s->anim) {
            *out = s->anim;
            return true;
        }
        return false;
    }
    FakeBillboardOwner() { vt[0] = reinterpret_cast<void *>(&QI); }
};

struct FakeBillboardQueue {
    struct ExtFace {
        void **vptr;
        FakeBillboardQueue *parent;
    };
    void **vptr = qVt;
    int32_t *vbptr = vbt;
    int32_t vbt[2] = {-4, 0};
    ExtFace ext{extVt, this};
    void *qVt[64]{};
    void *extVt[24]{};
    FakeBillboardOwner *owner = nullptr;
    int id = 0;

    static void __fastcall SetBillboard(FakeBillboardQueue *s, void *, uint8_t on)
    {
        Logf("bb(%d)=%u ", s->id, on);
    }
    static int32_t __fastcall RequestCount(FakeBillboardQueue *, void *) { return 0; }
    static void *__fastcall GetOwner(ExtFace *e, void *) { return e->parent->owner; }

    FakeBillboardQueue()
    {
        vbt[1] = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&ext) - reinterpret_cast<uintptr_t>(&vbptr));
        qVt[38] = reinterpret_cast<void *>(&SetBillboard);
        qVt[58] = reinterpret_cast<void *>(&RequestCount);
        extVt[18] = reinterpret_cast<void *>(&GetOwner);
    }
};

struct FakeBillboardMgr {
    void **vptr = vt;
    void *vt[20]{};
    std::vector<FakeBillboardQueue *> queues;
    static void *__fastcall GetQueue(FakeBillboardMgr *s, void *, int32_t i) { return s->queues[i]; }
    static int32_t __fastcall QueueCount(FakeBillboardMgr *s, void *) { return static_cast<int32_t>(s->queues.size()); }
    FakeBillboardMgr()
    {
        vt[5] = reinterpret_cast<void *>(&GetQueue);
        vt[16] = reinterpret_cast<void *>(&QueueCount);
    }
};

// ---- Fakes for OverrideLotLightingState (0x3a0ea0) & SlowMotion (0x3a1540) ----
struct FakeWorldDB {
    void **vptr = vt;
    void *vt[40]{};
    static uint32_t __fastcall Release(FakeWorldDB *, void *)
    {
        Logf("relWorld ");
        return 0;
    }
    static void __fastcall SetName(FakeWorldDB *, void *, cIGZString *name)
    {
        Logf("worldSetName(%s) ", name ? name->ToChar() : "null");
    }
    FakeWorldDB()
    {
        vt[2] = reinterpret_cast<void *>(&Release);
        vt[33] = reinterpret_cast<void *>(&SetName);
    }
};

struct FakeLightingMgr {
    void **vptr = vt;
    void *vt[30]{};
    static bool __fastcall FindLightingFile(FakeLightingMgr *, void *, const char *name)
    {
        Logf("findLight(%s) ", name ? name : "null");
        return true;
    }
    FakeLightingMgr() { vt[22] = reinterpret_cast<void *>(&FindLightingFile); }
};

struct FakeAnimTimer {
    void **vptr = vt;
    void *vt[10]{};
    static void __fastcall SetMaxDelta(FakeAnimTimer *, void *, int32_t delta) { Logf("maxDelta(%d) ", delta); }
    FakeAnimTimer() { vt[1] = reinterpret_cast<void *>(&SetMaxDelta); }
};

struct FakeSGSystem {
    void **vptr = vt;
    void *vt[60]{};
    void *lightingMgr = nullptr;
    void *animMgr = nullptr;
    void *animTimer = nullptr;
    static uint32_t __fastcall Release(FakeSGSystem *, void *)
    {
        Logf("relSG ");
        return 0;
    }
    static void *__fastcall GetLightingManager(FakeSGSystem *s, void *) { return s->lightingMgr; }
    static void *__fastcall GetAnimManager(FakeSGSystem *s, void *) { return s->animMgr; }
    static void *__fastcall GetAnimTimer(FakeSGSystem *s, void *) { return s->animTimer; }
    FakeSGSystem()
    {
        vt[2] = reinterpret_cast<void *>(&Release);
        vt[49] = reinterpret_cast<void *>(&GetLightingManager);
        vt[51] = reinterpret_cast<void *>(&GetAnimManager);
        vt[52] = reinterpret_cast<void *>(&GetAnimTimer);
    }
};

// ---- Fakes for StretchSkeleton (0x3a16d0) & SetSimOverride (0x3a0ff0) ----
struct FakeScaleQueue {
    struct UnkFace {
        void **vptr;
        FakeScaleQueue *parent;
    };
    void **vptr = qVt;
    int32_t *vbptr = vbt;
    int32_t vbt[2] = {-4, 0};
    UnkFace unk{unkVt, this};
    void *qVt[4]{};
    void *unkVt[4]{};
    static uint32_t __fastcall Release(UnkFace *, void *)
    {
        Logf("relQ ");
        return 0;
    }
    FakeScaleQueue()
    {
        vbt[1] = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&unk) - reinterpret_cast<uintptr_t>(&vbptr));
        unkVt[2] = reinterpret_cast<void *>(&Release);
    }
};

struct FakePersonComp {
    struct UnkFace {
        void **vptr;
        FakePersonComp *parent;
    };
    struct ObjFace {
        void **vptr;
        FakePersonComp *parent;
    };
    void **vptr = pVt;
    int32_t *vbptr = vbt;
    int32_t vbt[3] = {-4, 0, 0};
    UnkFace unk{unkVt, this};
    ObjFace obj{objVt, this};
    void *pVt[16]{};
    void *unkVt[4]{};
    void *objVt[32]{};
    FakeScaleQueue *queue = nullptr;

    static void __fastcall ChangeOutfit(FakePersonComp *, void *, uint32_t cat, uint32_t a1, uint32_t a2, uint32_t a3,
                                        uint32_t a4)
    {
        Logf("chgOutfit(%u,%u,%u,%u,%u) ", cat, a1, a2, a3, a4);
    }
    static uint32_t __fastcall Release(UnkFace *, void *)
    {
        Logf("relPC ");
        return 0;
    }
    static bool __fastcall FindExtension(ObjFace *o, void *, uint32_t iid, void **out, void *)
    {
        Logf("findExt(%08x) ", iid);
        if (iid == nGZSceneDBAnim::cIChoreoQueue::kIid && o->parent->queue) {
            *out = o->parent->queue;
            return true;
        }
        return false;
    }

    FakePersonComp()
    {
        vbt[1] = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&unk) - reinterpret_cast<uintptr_t>(&vbptr));
        vbt[2] = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&obj) - reinterpret_cast<uintptr_t>(&vbptr));
        pVt[8] = reinterpret_cast<void *>(&ChangeOutfit);
        unkVt[2] = reinterpret_cast<void *>(&Release);
        objVt[24] = reinterpret_cast<void *>(&FindExtension);
    }
};

struct FakeFileRef {
    void **vptr = vt;
    void *vt[16]{};
    uint32_t group = 0x12345678u;
    static uint32_t __fastcall GetGroup(FakeFileRef *s, void *) { return s->group; }
    FakeFileRef() { vt[11] = reinterpret_cast<void *>(&GetGroup); }
};

struct FakeObjectInfo {
    void **vptr = vt;
    void *vt[72]{};
    FakeFileRef *fileRef = nullptr;
    static void *__fastcall GetFileRef(FakeObjectInfo *s, void *) { return s->fileRef; }
    FakeObjectInfo() { vt[67] = reinterpret_cast<void *>(&GetFileRef); }
};

struct FakeSimObj {
    void **vptr = vt;
    void *vt[64]{};
    FakePersonComp *comp = nullptr;
    FakeObjectInfo *info = nullptr;
    static uint8_t __fastcall FindModelInterface(FakeSimObj *s, void *, uint32_t cid, uint32_t iid, void **out)
    {
        Logf("findModel(%08x,%08x) ", cid, iid);
        if (cid == 0xfa1c39f7u && iid == 0x1a34f3f4u && s->comp) {
            *out = s->comp;
            return 1;
        }
        return 0;
    }
    static void *__fastcall GetObjectInfo(FakeSimObj *s, void *) { return s->info; }
    FakeSimObj()
    {
        vt[9] = reinterpret_cast<void *>(&FindModelInterface);
        vt[61] = reinterpret_cast<void *>(&GetObjectInfo);
    }
};

struct FakePerson {
    void **vptr = vt;
    void *vt[12]{};
    FakeSimObj *simObj = nullptr;
    static void *__fastcall GetSimObject(FakePerson *s, void *) { return s->simObj; }
    FakePerson() { vt[8] = reinterpret_cast<void *>(&GetSimObject); }
};

struct FakeObjectTable {
    void **vptr = vt;
    void *vt[44]{};
    FakePerson *selected = nullptr;
    static void *__fastcall GetSelectedPerson(FakeObjectTable *s, void *) { return s->selected; }
    FakeObjectTable() { vt[39] = reinterpret_cast<void *>(&GetSelectedPerson); }
};

struct FakeGlobals {
    void **vptr = vt;
    void *vt[30]{};
    FakeObjectTable *table = nullptr;
    static void *__fastcall GetObjectTable(FakeGlobals *s, void *) { return s->table; }
    FakeGlobals() { vt[26] = reinterpret_cast<void *>(&GetObjectTable); }
};

struct FakeOutfitData {
    void **vptr = vt;
    void *vt[76]{};
    static uint32_t __fastcall Release(FakeOutfitData *, void *)
    {
        Logf("relOutfit ");
        return 0;
    }
    static void __fastcall SetOutfitOverride(FakeOutfitData *, void *, uint32_t partMask, uint32_t catMask, void *key)
    {
        const auto *k = static_cast<const uint32_t *>(key);
        Logf("setOvr(p=%u,c=%u,k=%08x:%08x:%08x:%08x) ", partMask, catMask, k[0], k[1], k[2], k[3]);
    }
    FakeOutfitData()
    {
        vt[2] = reinterpret_cast<void *>(&Release);
        vt[71] = reinterpret_cast<void *>(&SetOutfitOverride);
    }
};

struct FakePersistSystem {
    void **vptr = vt;
    void *vt[20]{};
    FakeOutfitData *outfit = nullptr;
    static uint32_t __fastcall Release(FakePersistSystem *, void *)
    {
        Logf("relPersist ");
        return 0;
    }
    static uint8_t __fastcall GetResource(FakePersistSystem *s, void *, const void *key, uint32_t iid, void **out,
                                          uint32_t f1, uint32_t f2)
    {
        const auto *k = static_cast<const uint32_t *>(key);
        Logf("getRes(%08x:%08x:%08x:%08x,%08x,%u,%u) ", k[0], k[1], k[2], k[3], iid, f1, f2);
        if (s->outfit) {
            *out = s->outfit;
            return 1;
        }
        return 0;
    }
    static uint8_t __fastcall SaveResource(FakePersistSystem *, void *, void *res, void *seg)
    {
        Logf("saveRes(%d,%d) ", res ? 1 : 0, seg ? 1 : 0);
        return 1;
    }
    FakePersistSystem()
    {
        vt[2] = reinterpret_cast<void *>(&Release);
        vt[5] = reinterpret_cast<void *>(&GetResource);
        vt[16] = reinterpret_cast<void *>(&SaveResource);
    }
};

bool __cdecl ScaleSkeletonStub(void *skeleton, float scale, uint32_t skipModel)
{
    Logf("scale(%d,%.4f,%u) ", skeleton ? 1 : 0, scale, skipModel);
    return true;
}

} // namespace

DIFF_TEST(SG_Cheat_DisplayAnimBillboard, 0x3a06e0)
{
    const SavedCells guard;
    auto origFn = reinterpret_cast<void(__thiscall *)(void *, void *)>(GameAddress(0x3a06e0));

    const char *modes[] = {"on", "ON", "off", "OFF", "bogus"};
    const char *filters[] = {"Sim", "Chair", "Sim,Chair", "None"};

    for (int seed = 0; seed < 80; ++seed) {
        const char *mode = modes[seed % 5];
        const char *filter = filters[(seed / 5) % 4];
        const bool cachedSg = (seed & 1) != 0;
        const bool hasMgr = (seed % 7) != 0;

        FakeFramework fw;
        FakeSGSystem sg;
        FakeBillboardMgr mgr;
        fw.sg = &sg;
        sg.animMgr = hasMgr ? &mgr : nullptr;

        FakeBillboardAnimatable a0, a1;
        a0.id = 0;
        a0.tag = (seed % 4 == 0) ? "" : ((seed % 4 == 1) ? nullptr : "SimBob");
        a1.id = 1;
        a1.tag = "Chair";

        FakeBillboardOwner o0, o1;
        o0.anim = (seed % 6 == 0) ? nullptr : &a0;
        o1.anim = &a1;

        FakeBillboardQueue q0, q1;
        q0.id = 0;
        q0.owner = (seed % 8 == 0) ? nullptr : &o0;
        q1.id = 1;
        q1.owner = &o1;

        mgr.queues.clear();
        if (seed % 9 == 0) mgr.queues.push_back(nullptr);
        mgr.queues.push_back(&q0);
        mgr.queues.push_back(&q1);

        FakeArgs args;
        args.pos[0] = mode;
        args.pos[1] = filter;

        nTSSG::cDisplayAnimBillboardCheat cheat;

        auto run = [&](bool ours) {
            *FrameworkCell() = &fw;
            *SgSystemCell() = cachedSg ? &sg : nullptr;
            DumpVector()[0] = DumpVector()[1] = DumpVector()[2] = 0;
            ClearLog();
            bool threw = false;
            std::string errText;
            try {
                if (ours) cheat.Execute(args.AsIface());
                else origFn(&cheat, args.AsIface());
            } catch (const nGZCommandParser::cError &e) {
                threw = true;
                errText = e.GetText();
            }
            const auto names = ReadVectorTexts(DumpVector());
            DestroyVector(DumpVector());
            return std::tuple{threw, errText, std::string(gLog, gLen), names, *SgSystemCell()};
        };

        const auto rOrig = run(false);
        const auto rOurs = run(true);
        ++ctx.cases;
        if (rOrig != rOurs) {
            ctx.Fail("seed %d (mode=%s): orig(threw=%d,'%s','%s') != ours(threw=%d,'%s','%s')", seed, mode,
                     std::get<0>(rOrig), std::get<1>(rOrig).c_str(), std::get<2>(rOrig).c_str(), std::get<0>(rOurs),
                     std::get<1>(rOurs).c_str(), std::get<2>(rOurs).c_str());
            return;
        }
    }
}

DIFF_TEST(SG_Cheat_DisplayAnimList, 0x3a08e0)
{
    const SavedCells guard;
    auto origFn = reinterpret_cast<void(__thiscall *)(void *, void *)>(GameAddress(0x3a08e0));

    const std::vector<std::vector<const char *>> argSets = {
        {"displayAnimList"},
        {"displayAnimList", "SimBob"},
        {"displayAnimList", "-ticker"},
        {"displayAnimList", "-t", "SimBob,Chair"},
        {"displayAnimList", "-ticker", "-events", "SimBob"},
        {"displayAnimList", "-t", "-e"},
        {"displayAnimList", "-active"},
        {"displayAnimList", "-a", "SimBob"},
        {"displayAnimList", "-active", "-events", "Chair"},
        {"displayAnimList", "-events", "SimBob"},
        {"displayAnimList", "-e"},
        {"displayAnimList", "-ticker", "-active", "SimBob"},
        {"displayAnimList", "-other", "SimBob"},
    };

    FakeFramework fw;
    FakeSGSystem sg;
    FakeBillboardMgr mgr;
    fw.sg = &sg;
    sg.animMgr = &mgr;

    nTSSG::cDisplayAnimListCheat cheat;

    for (size_t i = 0; i < argSets.size(); ++i) {
        FakeArgs args;
        args.args = argSets[i];

        auto run = [&](bool ours) {
            *FrameworkCell() = &fw;
            *SgSystemCell() = &sg;
            TraceVector()[0] = TraceVector()[1] = TraceVector()[2] = 0;
            DumpVector()[0] = DumpVector()[1] = DumpVector()[2] = 0;
            *ReadyByte() = 0x55;
            ClearLog();
            if (ours) cheat.Execute(args.AsIface());
            else origFn(&cheat, args.AsIface());
            const auto tNames = ReadVectorTexts(TraceVector());
            const auto dNames = ReadVectorTexts(DumpVector());
            const uint8_t ready = *ReadyByte();
            DestroyVector(TraceVector());
            DestroyVector(DumpVector());
            return std::tuple{std::string(gLog, gLen), tNames, dNames, ready};
        };

        const auto rOrig = run(false);
        const auto rOurs = run(true);
        ++ctx.cases;
        if (rOrig != rOurs) {
            ctx.Fail("case %zu: log '%s' vs '%s' ready %u/%u", i, std::get<0>(rOrig).c_str(),
                     std::get<0>(rOurs).c_str(), std::get<3>(rOrig), std::get<3>(rOurs));
            return;
        }
    }
}

DIFF_TEST(SG_Cheat_OverrideLotLightingState, 0x3a0ea0)
{
    const SavedCells guard;
    auto origFn = reinterpret_cast<void(__thiscall *)(void *, void *)>(GameAddress(0x3a0ea0));

    struct Case {
        std::vector<const char *> args;
        bool hasFw;
        bool hasWorld;
        bool cachedWorld;
    };
    const Case cases[] = {
        {{"cmd"}, true, true, true},
        {{"cmd", "a", "b"}, true, true, true},
        {{"cmd", ""}, true, true, true},
        {{"cmd", "custom.txt"}, false, false, false},
        {{"cmd", "custom.txt"}, true, false, false},
        {{"cmd", "custom.txt"}, true, true, false},
        {{"cmd", "clear"}, true, true, true},
        {{"cmd", "very_long_lighting_override_filename_past_sso.txt"}, true, true, false},
    };

    nTSSG::cOverrideLotLightingState cheat;
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        const auto &c = cases[i];
        FakeFramework fw;
        FakeWorldDB world;
        FakeLightingMgr lm;
        FakeSGSystem sg;
        sg.lightingMgr = &lm;
        fw.world = c.hasWorld ? &world : nullptr;
        fw.sg = &sg;

        FakeArgs args;
        args.args = c.args;

        auto run = [&](bool ours) {
            *FrameworkCell() = c.hasFw ? &fw : nullptr;
            *WorldDbCell() = c.cachedWorld ? &world : nullptr;
            *SgSystemCell() = &sg;
            ClearLog();
            if (ours) cheat.Execute(args.AsIface());
            else origFn(&cheat, args.AsIface());
            return std::tuple{std::string(gLog, gLen), *WorldDbCell()};
        };

        const auto rOrig = run(false);
        const auto rOurs = run(true);
        ++ctx.cases;
        if (rOrig != rOurs) {
            ctx.Fail("case %zu: log '%s' vs '%s'", i, std::get<0>(rOrig).c_str(), std::get<0>(rOurs).c_str());
            return;
        }
    }
}

DIFF_TEST(SG_Cheat_SlowMotion, 0x3a1540)
{
    const SavedCells guard;
    auto origFn = reinterpret_cast<void(__thiscall *)(void *, void *)>(GameAddress(0x3a1540));

    const uint32_t speeds[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 42, 0xffffffffu};
    nTSSG::cSlowMotionCheat cheat;

    for (int mode = 0; mode < 6; ++mode) {
        for (uint32_t speed : speeds) {
            FakeFramework fw;
            FakeGlobals globals;
            FakeAnimTimer timer;
            FakeSGSystem sg;
            FakeParser parser;
            parser.uintVal = speed;
            sg.animTimer = (mode == 3) ? nullptr : &timer;
            fw.sg = (mode == 2) ? nullptr : &sg;

            FakeArgs args;
            if (mode == 4) args.args = {"slowMotion"};
            else args.args = {"slowMotion", "3"};

            cheat.SetContext(reinterpret_cast<nGZCommandParser::cIBaseParser *>(&parser), nullptr);

            auto run = [&](bool ours) {
                *FrameworkCell() = &fw;
                *GlobalsCell() = (mode == 0) ? nullptr : &globals;
                *SgSystemCell() = (mode == 1 || mode == 2) ? nullptr : &sg;
                ClearLog();
                if (ours) cheat.Execute(args.AsIface());
                else origFn(&cheat, args.AsIface());
                return std::tuple{std::string(gLog, gLen), *SgSystemCell()};
            };

            const auto rOrig = run(false);
            const auto rOurs = run(true);
            ++ctx.cases;
            if (rOrig != rOurs) {
                ctx.Fail("mode %d speed %u: log '%s' vs '%s'", mode, speed, std::get<0>(rOrig).c_str(),
                         std::get<0>(rOurs).c_str());
                return;
            }
        }
    }
}

DIFF_TEST(SG_Cheat_StretchSkeleton, 0x3a16d0)
{
    const SavedCells guard;
    auto origFn = reinterpret_cast<void(__thiscall *)(void *, void *)>(GameAddress(0x3a16d0));

    const shape::StandIn scaleStub(0xae3cd0, &nGZSceneGraph::ScaleSkeleton, &ScaleSkeletonStub);

    const float factors[] = {-10.0f, 0.0f, 0.01f, 0.02f, 0.5f, 1.0f, 2.5f, 50.0f, 50.01f, 999.0f};
    nTSSG::cStretchSkeletonCheat cheat;

    for (int mode = 0; mode < 7; ++mode) {
        for (float factor : factors) {
            FakeScaleQueue queue;
            FakePersonComp comp;
            comp.queue = (mode == 4) ? nullptr : &queue;
            FakeSimObj simObj;
            simObj.comp = (mode == 3) ? nullptr : &comp;
            FakePerson person;
            person.simObj = &simObj;
            FakeObjectTable table;
            table.selected = (mode == 2) ? nullptr : &person;
            FakeGlobals globals;
            globals.table = (mode == 1) ? nullptr : &table;
            FakeParser parser;
            parser.floatVal = factor;

            FakeArgs args;
            if (mode == 5) args.args = {"stretchSkeleton"};
            else args.args = {"stretchSkeleton", "1.5"};

            cheat.SetContext(reinterpret_cast<nGZCommandParser::cIBaseParser *>(&parser), nullptr);

            auto run = [&](bool ours) {
                *GlobalsCell() = (mode == 0) ? nullptr : &globals;
                ClearLog();
                if (ours) cheat.Execute(args.AsIface());
                else origFn(&cheat, args.AsIface());
                return std::string(gLog, gLen);
            };

            const std::string lOrig = run(false);
            const std::string lOurs = run(true);
            ++ctx.cases;
            if (lOrig != lOurs) {
                ctx.Fail("mode %d factor %.4f: log '%s' vs '%s'", mode, factor, lOrig.c_str(), lOurs.c_str());
                return;
            }
        }
    }
}

DIFF_TEST(SG_Cheat_SetSimOverride, 0x3a0ff0)
{
    const SavedCells guard;
    auto origFn = reinterpret_cast<void(__thiscall *)(void *, void *)>(GameAddress(0x3a0ff0));

    const char *categories[] = {
        "-category:everyday", "-category:swimwear", "-category:SLEEP",     "-category:formal", "-category:undies",
        "-category:maternity", "-category:athletic", "-category:tryon",    "-category:outerwear", "swimwear",
    };
    const char *outfits[] = {"-outfit:top", "-outfit:BOTTOM", "-outfit:body", "-outfit:hair", "top"};
    const char *keys[] = {
        "-key:0x10,0x20,0x30",
        "-key:100,200,300",
        "-key:100,200",
        "-key:100",
        "0xaa,0xbb,0xcc",
    };

    nTSSG::cSetSimOverrideCheat cheat;

    // 1. Cover every guard/early-return branch.
    for (int guardCase = 0; guardCase < 10; ++guardCase) {
        FakeOutfitData outfitData;
        FakePersistSystem persist;
        persist.outfit = (guardCase == 9) ? nullptr : &outfitData;
        FakeFramework fw;
        fw.persist = &persist;
        FakeFileRef fileRef;
        FakeObjectInfo objInfo;
        objInfo.fileRef = &fileRef;
        FakePersonComp comp;
        FakeSimObj simObj;
        simObj.comp = (guardCase == 3) ? nullptr : &comp;
        simObj.info = &objInfo;
        FakePerson person;
        person.simObj = &simObj;
        FakeObjectTable table;
        table.selected = (guardCase == 2) ? nullptr : &person;
        FakeGlobals globals;
        globals.table = (guardCase == 1) ? nullptr : &table;

        FakeArgs args;
        args.switchCount = (guardCase == 4) ? 2 : 3;
        args.args = {
            "setSimOutfitOverride",
            (guardCase == 5) ? nullptr : "-category:formal",
            (guardCase == 6) ? nullptr : "-outfit:top",
            (guardCase == 7) ? nullptr : "-key:1,2,3",
        };

        auto run = [&](bool ours) {
            *FrameworkCell() = (guardCase == 8) ? nullptr : &fw;
            *GlobalsCell() = (guardCase == 0) ? nullptr : &globals;
            ClearLog();
            if (ours) cheat.Execute(args.AsIface());
            else origFn(&cheat, args.AsIface());
            return std::string(gLog, gLen);
        };

        // Note: guardCase 8 (null framework -> null persist) only safe when we don't reach GetResource; here
        // guardCase 8 uses switchCount 2 so persist is null and safely released.
        if (guardCase == 8) args.switchCount = 2;

        const std::string lOrig = run(false);
        const std::string lOurs = run(true);
        ++ctx.cases;
        if (lOrig != lOurs) {
            ctx.Fail("guardCase %d: log '%s' vs '%s'", guardCase, lOrig.c_str(), lOurs.c_str());
            return;
        }
    }

    // 2. Cover all category x outfit x key combinations.
    for (const char *cat : categories) {
        for (const char *outfit : outfits) {
            for (const char *key : keys) {
                FakeOutfitData outfitData;
                FakePersistSystem persist;
                persist.outfit = &outfitData;
                FakeFramework fw;
                fw.persist = &persist;
                FakeFileRef fileRef;
                fileRef.group = 0xfeedfaceu;
                FakeObjectInfo objInfo;
                objInfo.fileRef = &fileRef;
                FakePersonComp comp;
                FakeSimObj simObj;
                simObj.comp = &comp;
                simObj.info = &objInfo;
                FakePerson person;
                person.simObj = &simObj;
                FakeObjectTable table;
                table.selected = &person;
                FakeGlobals globals;
                globals.table = &table;

                FakeArgs args;
                args.switchCount = 3;
                args.args = {"setSimOutfitOverride", cat, outfit, key};

                auto run = [&](bool ours) {
                    *FrameworkCell() = &fw;
                    *GlobalsCell() = &globals;
                    ClearLog();
                    if (ours) cheat.Execute(args.AsIface());
                    else origFn(&cheat, args.AsIface());
                    return std::string(gLog, gLen);
                };

                const std::string lOrig = run(false);
                const std::string lOurs = run(true);
                ++ctx.cases;
                if (lOrig != lOurs) {
                    ctx.Fail("cat=%s outfit=%s key=%s: log '%s' vs '%s'", cat, outfit, key, lOrig.c_str(),
                             lOurs.c_str());
                    return;
                }
            }
        }
    }
}
