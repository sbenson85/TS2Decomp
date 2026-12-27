// Differential tests for nGZSceneDBAnim::cChoreoHandlerEvent (src/sg/cChoreoHandlerEvent.h, lane 261215p).
// Covers Create (0xa24aa0), Construct (0xa24980), Destruct (0xa24a30), DeletingDestructor (0xa24a80),
// QueryInterface (0xa24ca0, behind fused vtordisp thunk 0xa24c89), Handle (0xa24b20, behind vtordisp thunk 0xa24b16),
// and folded SetOwner (0xa232a0) + Kind (slot 15 = 4) through both sides' vtables.
#include "code_patch.h"
#include "difftest.h"
#include "game/game.h"
#include "rz/StaticGetters.h"
#include "sg/cChoreoHandlerEvent.h"
#include "shape.h"
#include "vt_pairs.h"

#include <cstring>
#include <new>
#include <random>
#include <vector>

namespace {

template <class Fn> Fn GameFunction(uint32_t rva) { return reinterpret_cast<Fn>(GameAddress(rva)); }

using namespace nGZSceneDBAnim;

void *__cdecl GameNew(size_t size) { return ::operator new(size, std::nothrow); }
void __cdecl GameDelete(void *p, size_t size) { ::operator delete(p, size); }

std::vector<uint32_t> gLog;
void Log(uint32_t a, uint32_t b = 0, uint32_t c = 0)
{
    gLog.push_back(a);
    gLog.push_back(b);
    gLog.push_back(c);
}

// ---- Fake cIActiveAnimEvent (vbptr at +0, word 1 -> cIGZUnknown at +4, word 2 -> cIActiveAnim at +8) ----
struct FakeActiveAnim {
    const int32_t *eventVbptr; // +0 (cIActiveAnimEvent face)
    void **unknownVt;          // +4 (cIGZUnknown face)
    void **animVt;             // +8 (cIActiveAnim face)
    const int32_t *animVbptr;  // +12 (cIActiveAnim's vbptr)
    int32_t refCount = 0;
    uint32_t updateOrder = 0;
    void *owner = nullptr;
    void *ownerList = nullptr;
    uint32_t id = 0;
};
const int32_t kEventVb[] = {0, 4, 8};
const int32_t kAnimVb[] = {0, -8};

FakeActiveAnim *AnimFromUnknown(void *p)
{
    return reinterpret_cast<FakeActiveAnim *>(static_cast<uint8_t *>(p) - offsetof(FakeActiveAnim, unknownVt));
}
FakeActiveAnim *AnimFromFace(void *p)
{
    return reinterpret_cast<FakeActiveAnim *>(static_cast<uint8_t *>(p) - offsetof(FakeActiveAnim, animVt));
}

uint32_t __fastcall FakeAnimAddRef(void *u, void *)
{
    FakeActiveAnim *const a = AnimFromUnknown(u);
    ++a->refCount;
    return static_cast<uint32_t>(a->refCount);
}
uint32_t __fastcall FakeAnimRelease(void *u, void *)
{
    FakeActiveAnim *const a = AnimFromUnknown(u);
    --a->refCount;
    return static_cast<uint32_t>(a->refCount);
}
void __fastcall FakeAnimSetOwnerList(void *f, void *, void *list)
{
    FakeActiveAnim *const a = AnimFromFace(f);
    a->ownerList = list;
    Log(12, a->id, list != nullptr ? 1u : 0u);
}
void __fastcall FakeAnimSetOwner(void *f, void *, void *owner)
{
    FakeActiveAnim *const a = AnimFromFace(f);
    a->owner = owner;
    Log(13, a->id, owner != nullptr ? 1u : 0u);
}
void __fastcall FakeAnimUpdate(void *f, void *)
{
    Log(14, AnimFromFace(f)->id, 0);
}
void *__fastcall FakeAnimOwner(void *f, void *)
{
    return AnimFromFace(f)->owner;
}
void __fastcall FakeAnimClearChannels(void *f, void *, uint32_t flags)
{
    Log(15, AnimFromFace(f)->id, flags);
}
uint32_t __fastcall FakeAnimUpdateOrder(void *f, void *)
{
    return AnimFromFace(f)->updateOrder;
}

// ---- Fake cIChoreoRequest + cIChoreoRequestLoco ----
struct FakeLoco {
    void **vt;                // +0
    const int32_t *vbptr;     // +4 (word 1 -> unknown at +8)
    void **unknownVt;         // +8
    int32_t refCount = 0;
    void *path = nullptr;
};
const int32_t kLocoVb[] = {0, 4};

FakeLoco *LocoFromUnknown(void *u)
{
    return reinterpret_cast<FakeLoco *>(static_cast<uint8_t *>(u) - offsetof(FakeLoco, unknownVt));
}
uint32_t __fastcall FakeLocoRelease(void *u, void *)
{
    FakeLoco *const l = LocoFromUnknown(u);
    --l->refCount;
    Log(20, static_cast<uint32_t>(l->refCount), 0);
    return static_cast<uint32_t>(l->refCount);
}
void *__fastcall FakeLocoPath(void *f, void *)
{
    FakeLoco *const l = static_cast<FakeLoco *>(f);
    Log(21, l->path != nullptr ? 1u : 0u, 0);
    return l->path;
}

struct FakeRequest {
    void **vt;            // +0
    const int32_t *vbptr; // +4 (word 1 -> unknown at +8)
    void **unknownVt;     // +8
    uint32_t kind = 0;
    bool hasLoco = false;
    void *animation = nullptr;
    FakeLoco *loco = nullptr;
};
const int32_t kReqVb[] = {0, 4};

FakeRequest *ReqFromUnknown(void *u)
{
    return reinterpret_cast<FakeRequest *>(static_cast<uint8_t *>(u) - offsetof(FakeRequest, unknownVt));
}
bool __fastcall FakeReqQI(void *u, void *, uint32_t iid, void **out)
{
    FakeRequest *const r = ReqFromUnknown(u);
    Log(30, iid, r->hasLoco ? 1u : 0u);
    if (iid == cChoreoHandlerEvent::kIidRequestLoco && r->hasLoco && r->loco) {
        ++r->loco->refCount;
        *out = r->loco;
        return true;
    }
    return false;
}
uint32_t __fastcall FakeReqKind(void *f, void *)
{
    FakeRequest *const r = static_cast<FakeRequest *>(f);
    Log(31, r->kind, 0);
    return r->kind;
}
void *__fastcall FakeReqAnimation(void *f, void *)
{
    FakeRequest *const r = static_cast<FakeRequest *>(f);
    Log(32, r->animation != nullptr ? 1u : 0u, 0);
    return r->animation;
}

// ---- Fake cIGZCOM ----
struct FakeCOM {
    void **vt;
    FakeActiveAnim *nextAnim = nullptr;
} gCom;

bool __fastcall FakeGetClassObject(void *, void *, uint32_t clsid, uint32_t iid, void **out)
{
    Log(40, clsid, iid);
    if (clsid == cChoreoHandlerEvent::kClassEvent && iid == cChoreoHandlerEvent::kIidEvent && gCom.nextAnim) {
        ++gCom.nextAnim->refCount;
        *out = gCom.nextAnim;
        return true;
    }
    return false;
}

cIGZCOM *__cdecl StandGZCOM() { return reinterpret_cast<cIGZCOM *>(&gCom); }

void *gAnimUnknownVt[8] = {};
void *gAnimFaceVt[24] = {};
void *gLocoVt[24] = {};
void *gLocoUnknownVt[8] = {};
void *gReqVt[40] = {};
void *gReqUnknownVt[8] = {};
void *gComVt[8] = {};

void InitVTables()
{
    static bool done = false;
    if (done) return;
    done = true;
    gAnimUnknownVt[1] = reinterpret_cast<void *>(&FakeAnimAddRef);
    gAnimUnknownVt[2] = reinterpret_cast<void *>(&FakeAnimRelease);
    gAnimFaceVt[2] = reinterpret_cast<void *>(&FakeAnimSetOwner);
    gAnimFaceVt[4] = reinterpret_cast<void *>(&FakeAnimSetOwnerList);
    gAnimFaceVt[10] = reinterpret_cast<void *>(&FakeAnimUpdate);
    gAnimFaceVt[11] = reinterpret_cast<void *>(&FakeAnimClearChannels);
    gAnimFaceVt[12] = reinterpret_cast<void *>(&FakeAnimOwner);
    gAnimFaceVt[17] = reinterpret_cast<void *>(&FakeAnimUpdateOrder);

    gLocoVt[18] = reinterpret_cast<void *>(&FakeLocoPath);
    gLocoUnknownVt[2] = reinterpret_cast<void *>(&FakeLocoRelease);

    gReqVt[27] = reinterpret_cast<void *>(&FakeReqKind);
    gReqVt[34] = reinterpret_cast<void *>(&FakeReqAnimation);
    gReqUnknownVt[0] = reinterpret_cast<void *>(&FakeReqQI);

    gComVt[3] = reinterpret_cast<void *>(&FakeGetClassObject);
    gCom.vt = gComVt;
}

struct EventEnv {
    shape::CodePatch gameNew{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624, shape::CodeOf(&GameDelete)};
    shape::StandIn gzcom{0x1ae18d, &GZCOM, &StandGZCOM};
    EventEnv() { InitVTables(); }
};

cChoreoHandlerEvent *CreateHandler(int side)
{
    void *const unk = side ? cChoreoHandlerEvent::Create() : GameFunction<void *(__cdecl *)()>(0xa24aa0)();
    return reinterpret_cast<cChoreoHandlerEvent *>(static_cast<uint8_t *>(unk) - cChoreoHandlerEvent::kUnknown);
}

std::vector<uint32_t> DumpObjectWords(const cChoreoHandlerEvent *obj)
{
    std::vector<uint32_t> words(sizeof(cChoreoHandlerEvent) / 4);
    std::memcpy(words.data(), obj, sizeof(cChoreoHandlerEvent));
    for (uint32_t &w : words) w = vtpair::ToGame(w);
    return words;
}

} // namespace

// Tests Create (0xa24aa0) and Construct (0xa24980): compares every word of the constructed object (with vtables and
// vbtables normalized via vtpair::ToGame) and verifies Create returns the cIGZUnknown face (+0x30).
DIFF_TEST(ChoreoHandlerEvent_CreateAndConstruct, 0xa24aa0)
{
    // Also reached: 0xa24980.
    EventEnv env;
    std::vector<uint32_t> words[2];
    ptrdiff_t faceOffsets[2] = {};
    for (int side = 0; side < 2; ++side) {
        void *const unk = side ? cChoreoHandlerEvent::Create() : GameFunction<void *(__cdecl *)()>(0xa24aa0)();
        auto *const obj =
            reinterpret_cast<cChoreoHandlerEvent *>(static_cast<uint8_t *>(unk) - cChoreoHandlerEvent::kUnknown);
        faceOffsets[side] = static_cast<uint8_t *>(unk) - reinterpret_cast<uint8_t *>(obj);
        words[side] = DumpObjectWords(obj);
        // Clean up via Release after AddRef.
        static_cast<cIGZUnknown *>(unk)->AddRef();
        static_cast<cIGZUnknown *>(unk)->Release();
    }
    ++ctx.cases;
    if (words[0] != words[1] || faceOffsets[0] != faceOffsets[1])
        ctx.Fail("Create/Construct layout mismatch");
}

// Tests Destruct (0xa24a30) and DeletingDestructor (0xa24a80) with empty and populated handlers.
DIFF_TEST(ChoreoHandlerEvent_Destruct, 0xa24a30)
{
    // Also reached: 0xa24a80.
    EventEnv env;
    for (int mode = 0; mode < 4; ++mode) {
        std::vector<uint32_t> logs[2];
        int32_t animRefs[2] = {};
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            FakeActiveAnim anim{kEventVb, gAnimUnknownVt, gAnimFaceVt, kAnimVb, 1, 5, nullptr, nullptr, 1};
            cChoreoHandlerEvent *const obj = CreateHandler(side);
            auto *const face = reinterpret_cast<cIChoreoHandler *>(reinterpret_cast<uint8_t *>(obj) +
                                                                   cChoreoHandlerEvent::kFace);
            if (mode & 1) face->Insert(reinterpret_cast<cIActiveAnim *>(&anim.animVt), nullptr);
            if (mode < 2) {
                // Direct Destruct adapter (0xa24a30) + manual free.
                if (side)
                    cChoreoHandlerEventAdapters::Destruct(obj, nullptr);
                else
                    GameFunction<void(__thiscall *)(void *)>(0xa24a30)(obj);
                ::operator delete(obj, cChoreoHandlerEvent::kSize);
            } else {
                // DeletingDestructor (0xa24a80) with flags=1 (and flags=0 tested via placement).
                if (side)
                    cChoreoHandlerEventAdapters::DeletingDestructor(obj, nullptr, 1);
                else
                    GameFunction<cChoreoHandlerEvent *(__thiscall *)(void *, uint32_t)>(0xa24a80)(obj, 1);
            }
            logs[side] = gLog;
            animRefs[side] = anim.refCount;
        }
        ++ctx.cases;
        if (logs[0] != logs[1] || animRefs[0] != animRefs[1] || animRefs[0] != 1)
            ctx.Fail("mode %d: destruct mismatch (refs %d / %d)", mode, animRefs[0], animRefs[1]);
    }

    // Also test DeletingDestructor with flags=0 (no free).
    std::vector<uint32_t> noFreeLogs[2];
    for (int side = 0; side < 2; ++side) {
        gLog.clear();
        void *const raw = ::operator new(cChoreoHandlerEvent::kSize);
        cChoreoHandlerEvent *const obj =
            side ? new (raw) cChoreoHandlerEvent
                 : GameFunction<cChoreoHandlerEvent *(__thiscall *)(void *, int)>(0xa24980)(raw, 1);
        cChoreoHandlerEvent *const ret =
            side ? cChoreoHandlerEventAdapters::DeletingDestructor(obj, nullptr, 0)
                 : GameFunction<cChoreoHandlerEvent *(__thiscall *)(void *, uint32_t)>(0xa24a80)(obj, 0);
        noFreeLogs[side].push_back(ret == obj ? 1u : 0u);
        ::operator delete(raw, cChoreoHandlerEvent::kSize);
    }
    ++ctx.cases;
    if (noFreeLogs[0] != noFreeLogs[1]) ctx.Fail("DeletingDestructor flags=0 mismatch");
}

// Tests QueryInterface (0xa24ca0 body and 0xa24c89 fused vtordisp thunk via vtable) for null out,
// cIChoreoHandlerEvent::kIid, cIChoreoHandler::kIid, cIGZUnknown (1), and unknown IID.
DIFF_TEST(ChoreoHandlerEvent_QueryInterface, 0xa24ca0)
{
    EventEnv env;
    const uint32_t kIids[] = {cIChoreoHandlerEvent::kIid, cIChoreoHandler::kIid, 1u, 0xdeadbeefu, 0u};
    for (uint32_t iid : kIids) {
        for (int route = 0; route < 2; ++route) { // 0: vtable (0xa24c89 thunk), 1: direct body (0xa24ca0)
            std::vector<uint32_t> logs[2];
            for (int side = 0; side < 2; ++side) {
                cChoreoHandlerEvent *const obj = CreateHandler(side);
                auto *const unk = reinterpret_cast<cIGZUnknown *>(reinterpret_cast<uint8_t *>(obj) +
                                                                  cChoreoHandlerEvent::kUnknown);
                unk->AddRef();

                // Null out pointer.
                const bool nullRes =
                    route == 0 ? unk->QueryInterface(iid, nullptr)
                               : (side ? cChoreoHandlerEventAdapters::QueryInterface(unk, nullptr, iid, nullptr)
                                       : GameFunction<bool(__thiscall *)(void *, uint32_t, void **)>(0xa24ca0)(unk, iid,
                                                                                                        nullptr));
                logs[side].push_back(nullRes ? 1u : 0u);

                // Non-null out pointer.
                void *out = reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e));
                const bool res =
                    route == 0 ? unk->QueryInterface(iid, &out)
                               : (side ? cChoreoHandlerEventAdapters::QueryInterface(unk, nullptr, iid, &out)
                                       : GameFunction<bool(__thiscall *)(void *, uint32_t, void **)>(0xa24ca0)(unk, iid, &out));
                logs[side].push_back(res ? 1u : 0u);
                logs[side].push_back(obj->mRefCount);
                if (res) {
                    logs[side].push_back(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(out) -
                                                               reinterpret_cast<uintptr_t>(obj)));
                    unk->Release();
                } else {
                    logs[side].push_back(out == reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e)) ? 0u : 1u);
                }
                logs[side].push_back(unk->Release());
            }
            ++ctx.cases;
            if (logs[0] != logs[1]) {
                ctx.Fail("iid %#x route %d: QI mismatch", iid, route);
                return;
            }
        }
    }
}

// Tests Handle (0xa24b20 body and 0xa24b16 vtordisp thunk via vtable) across all request kinds, loco/non-loco,
// null/non-null path/animation, and add/remove.
DIFF_TEST(ChoreoHandlerEvent_Handle, 0xa24b20)
{
    // Also reached: 0xa24b16.
    EventEnv env;
    int dummyPath = 1, dummyAnim = 2;

    for (uint32_t kind = 0; kind <= 4; ++kind) {
        for (int add = 0; add <= 1; ++add) {
            for (int hasLoco = 0; hasLoco <= 1; ++hasLoco) {
                for (int hasTarget = 0; hasTarget <= 1; ++hasTarget) {
                    for (int route = 0; route < 2; ++route) { // 0: vtable (0xa24b16 thunk), 1: direct body (0xa24b20)
                        std::vector<uint32_t> logs[2];
                        for (int side = 0; side < 2; ++side) {
                            gLog.clear();
                            FakeActiveAnim anim{kEventVb, gAnimUnknownVt, gAnimFaceVt, kAnimVb, 1, 10, nullptr, nullptr, 7};
                            gCom.nextAnim = &anim;
                            FakeLoco loco{gLocoVt, kLocoVb, gLocoUnknownVt, 1, hasTarget ? &dummyPath : nullptr};
                            FakeRequest req{gReqVt, kReqVb, gReqUnknownVt, kind, hasLoco != 0,
                                            hasTarget ? &dummyAnim : nullptr, &loco};

                            cChoreoHandlerEvent *const obj = CreateHandler(side);
                            auto *const unk = reinterpret_cast<cIGZUnknown *>(reinterpret_cast<uint8_t *>(obj) +
                                                                              cChoreoHandlerEvent::kUnknown);
                            auto *const face = reinterpret_cast<cIChoreoHandler *>(reinterpret_cast<uint8_t *>(obj) +
                                                                                   cChoreoHandlerEvent::kFace);
                            unk->AddRef();

                            // For remove case, pre-insert an animation owned by &req so base Handle actually removes it.
                            if (!add) face->Insert(reinterpret_cast<cIActiveAnim *>(&anim.animVt), &req);

                            const bool res =
                                route == 0
                                    ? face->Handle(&req, add != 0)
                                    : (side ? cChoreoHandlerEventAdapters::Handle(face, nullptr, &req, add != 0)
                                            : GameFunction<bool(__thiscall *)(void *, void *, bool)>(0xa24b20)(face, &req,
                                                                                                        add != 0));
                            logs[side] = gLog;
                            logs[side].push_back(res ? 1u : 0u);
                            logs[side].push_back(static_cast<uint32_t>(face->Count()));
                            logs[side].push_back(static_cast<uint32_t>(anim.refCount));
                            logs[side].push_back(static_cast<uint32_t>(loco.refCount));
                            unk->Release();
                        }
                        ++ctx.cases;
                        if (logs[0] != logs[1]) {
                            ctx.Fail("kind=%u add=%d loco=%d target=%d route=%d: Handle mismatch", kind, add, hasLoco,
                                     hasTarget, route);
                            return;
                        }
                    }
                }
            }
        }
    }
}

// Tests inherited & folded slots through both sides' vtables: SetOwner (0xa232a0), Owner, Kind (4), SetTick/Tick,
// AddRef/Release, Count.
DIFF_TEST(ChoreoHandlerEvent_Slots, 0xa232a0)
{
    // Also reached: 0xa24b16, 0xa24ca0, 0xa24a80.
    EventEnv env;
    int ownerTag1 = 1, ownerTag2 = 2;
    void *const owners[] = {nullptr, &ownerTag1, &ownerTag2};

    for (void *owner : owners) {
        std::vector<uint32_t> logs[2];
        for (int side = 0; side < 2; ++side) {
            cChoreoHandlerEvent *const obj = CreateHandler(side);
            auto *const unk = reinterpret_cast<cIGZUnknown *>(reinterpret_cast<uint8_t *>(obj) +
                                                              cChoreoHandlerEvent::kUnknown);
            auto *const face = reinterpret_cast<cIChoreoHandler *>(reinterpret_cast<uint8_t *>(obj) +
                                                                   cChoreoHandlerEvent::kFace);
            logs[side].push_back(unk->AddRef());
            face->SetOwner(owner);
            logs[side].push_back(face->Owner() == owner ? 1u : 0u);
            logs[side].push_back(obj->mOwner == owner ? 1u : 0u);
            logs[side].push_back(face->Kind());
            logs[side].push_back(static_cast<uint32_t>(face->Tick()));
            obj->SetTick(12345);
            logs[side].push_back(static_cast<uint32_t>(face->Tick()));
            logs[side].push_back(static_cast<uint32_t>(face->Count()));
            logs[side].push_back(unk->Release());
        }
        ++ctx.cases;
        if (logs[0] != logs[1]) {
            ctx.Fail("Slots mismatch for owner %p", owner);
            return;
        }
    }
}
