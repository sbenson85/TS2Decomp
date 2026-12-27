// Differential tests for cTSAudioAmbienceSceneCache (src/audio/cTSAudioAmbienceSceneCache.size.cpp)
// and cTSAudioAmbienceScenePartition (src/audio/cTSAudioAmbienceScenePartition.size.cpp).
//
// Covers all 23 own functions across both classes:
//   cTSAudioAmbienceScenePartition: ctor 0x243d65, dtor 0x243e3f, deleting dtor 0x243e4d (slot 12),
//     folded QueryInterface/AddRef/Release/GetPosition/GetBoundBox/GetNodes (slots 0..2, 9..11),
//     ContainsPosition 0x243fc0 (slot 3), AddNode 0x243e6c (slot 4), HasTypeMask 0x243faf (slot 5),
//     HasFlagsMask 0x243f9e (slot 6), RemoveNode 0x244075 (slot 7), ClearNodes 0x243f47 (slot 8),
//     and helper FindNodeByType 0x243f75.
//   cTSAudioAmbienceSceneCache: ctor 0x23e694, dtor 0x23e6ea, deleting dtor 0x23e704 (slot 11),
//     folded QueryInterface/AddRef/Release/Init/GetActivePartitions (slots 0..3, 9),
//     Shutdown 0x23efb9 (slot 4), SetupPartitions 0x23ea24 (slot 5), Clear 0x23ef09 (slot 6),
//     AddNode 0x23e723 (slot 7), RemoveNode 0x23ef6d (slot 8), QueryActivePartitions 0x23efc1 (slot 10),
//     and helpers GetPartitionRange 0x23e780, FindPartitionContainingNode 0x23ecce,
//     FindPartitionContainingPosition 0x23edc5, IsPartitionAboveMinZ 0x23eec4.
#include "audio/cTSAudioAmbienceSceneCache.h"
#include "audio/cTSAudioAmbienceScenePartition.h"
#include "difftest.h"
#include "free_recorder.h"
#include "game/game.h"
#include "game/original.h"
#include "game/owned.h"
#include "game/vtable.h"
#include "rz/cRZStd.h"
#include "ts_services_fixture.h"
#include "shape.h"
#include "vt_pairs.h"

#include <windows.h>

#include <cmath>
#include <cstdint>
#include <cstring>
#include <random>
#include <string>
#include <vector>

TS2_OWNED_STATIC(const char *, ff5f10);

namespace {

const void *OwnSceneCacheVTable()
{
    cTSAudioAmbienceSceneCache sample;
    const void *vt = nullptr;
    std::memcpy(&vt, &sample, sizeof(vt));
    return vt;
}

const void *OwnScenePartitionVTable()
{
    const nGZCompGeom::Vec3 zero{0.0f, 0.0f, 0.0f};
    cTSAudioAmbienceScenePartition sample(&zero, 1.0f);
    const void *vt = nullptr;
    std::memcpy(&vt, &sample, sizeof(vt));
    return vt;
}

const vtpair::Entry kAudioAmbienceScenePairs[] = {
    {"cTSAudioAmbienceSceneCache", cTSAudioAmbienceSceneCache::kVTable, &OwnSceneCacheVTable},
    {"cTSAudioAmbienceScenePartition", cTSAudioAmbienceScenePartition::kVTable, &OwnScenePartitionVTable},
};
REGISTER_VT_PAIRS(kAudioAmbienceScenePairs);

// Patch a single vtable slot in the game image (RAII).
struct VtablePatch {
    void **slot;
    void *saved;
    DWORD savedProtect;
    VtablePatch(uint32_t vtable, unsigned index, void *stand) : slot(GameAddress<void *>(vtable + index * 4))
    {
        VirtualProtect(slot, 4, PAGE_READWRITE, &savedProtect);
        saved = *slot;
        *slot = stand;
    }
    ~VtablePatch()
    {
        *slot = saved;
        DWORD ignored = 0;
        VirtualProtect(slot, 4, savedProtect, &ignored);
    }
    VtablePatch(const VtablePatch &) = delete;
    VtablePatch &operator=(const VtablePatch &) = delete;
};

struct ReportRecord {
    uint32_t line = 0;
    uint32_t mode = 0;
    std::string file;
    std::string group;
    int32_t level = 0;
    std::string format;

    bool operator==(const ReportRecord &o) const
    {
        return line == o.line && mode == o.mode && file == o.file && group == o.group && level == o.level &&
               format == o.format;
    }
};

std::vector<ReportRecord> gReports;

int32_t __cdecl CaptureReport(cRZStd *self, const char *group, int32_t level, const char *format, ...)
{
    ReportRecord r;
    r.line = self->mLine;
    r.mode = self->Mode();
    r.file = self->mFile ? self->mFile : "";
    r.group = group ? group : "";
    r.level = level;
    r.format = format ? format : "";
    gReports.push_back(std::move(r));
    return 0;
}

// Recording fake cITSAudioAmbienceSceneNode.
class FakeSceneNode : public cITSAudioAmbienceSceneNode {
public:
    uint32_t mId = 0;
    uint32_t mTypeId = 0;
    uint32_t mFlags = 0;
    uint32_t mSlot5 = 0;
    nGZCompGeom::Vec3 mPos{};
    uint32_t mRefs = 1;
    std::vector<uint32_t> *mEvents = nullptr;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        if (mEvents) {
            mEvents->push_back(0xA000u | mId);
        }
        return ++mRefs;
    }
    uint32_t Release() override
    {
        if (mEvents) {
            mEvents->push_back(0xB000u | mId);
        }
        return --mRefs;
    }
    uint32_t GetTypeId() override
    {
        if (mEvents) mEvents->push_back(0x3000u | mId);
        return mTypeId;
    }
    uint32_t GetFlags() override
    {
        if (mEvents) mEvents->push_back(0x4000u | mId);
        return mFlags;
    }
    uint32_t GetUnidentified10() override { return mSlot5; }
    const nGZCompGeom::Vec3 *GetPosition() override
    {
        if (mEvents) mEvents->push_back(0x6000u | mId);
        return &mPos;
    }
    void SetPosition(const nGZCompGeom::Vec3 *position) override
    {
        if (mEvents) mEvents->push_back(0x7000u | mId);
        mPos = *position;
    }
};

cITSAudioAmbienceScenePartition *ConstructPartitionSide(bool ours, const nGZCompGeom::Vec3 *center, float size,
                                                        uint8_t fill)
{
    void *mem = ::operator new(cTSAudioAmbienceScenePartition::kSize);
    std::memset(mem, fill, cTSAudioAmbienceScenePartition::kSize);
    if (ours) return ::new (mem) cTSAudioAmbienceScenePartition(center, size);
    return OriginalFunction<cITSAudioAmbienceScenePartition *(__thiscall *)(void *, const nGZCompGeom::Vec3 *, float),
                            0x243d65>()(mem, center, size);
}

cITSAudioAmbienceSceneCache *ConstructCacheSide(bool ours, uint8_t fill)
{
    void *mem = ::operator new(cTSAudioAmbienceSceneCache::kSize);
    std::memset(mem, fill, cTSAudioAmbienceSceneCache::kSize);
    if (ours) return ::new (mem) cTSAudioAmbienceSceneCache;
    return OriginalFunction<cITSAudioAmbienceSceneCache *(__thiscall *)(void *), 0x23e694>()(mem);
}

bool SameFloatBits(float a, float b)
{
    uint32_t ba = 0, bb = 0;
    std::memcpy(&ba, &a, 4);
    std::memcpy(&bb, &b, 4);
    return ba == bb;
}

bool SameVec3(const nGZCompGeom::Vec3 &a, const nGZCompGeom::Vec3 &b)
{
    return SameFloatBits(a.x, b.x) && SameFloatBits(a.y, b.y) && SameFloatBits(a.z, b.z);
}

bool SameBox(const nGZCompGeom::BoundBox &a, const nGZCompGeom::BoundBox &b)
{
    return SameVec3(a.min, b.min) && SameVec3(a.max, b.max);
}

bool SamePartitionState(const cITSAudioAmbienceScenePartition *origP, const cITSAudioAmbienceScenePartition *oursP,
                        const std::vector<FakeSceneNode> &origNodes, const std::vector<FakeSceneNode> &oursNodes)
{
    const auto *o = reinterpret_cast<const cTSAudioAmbienceScenePartition *>(origP);
    const auto *u = reinterpret_cast<const cTSAudioAmbienceScenePartition *>(oursP);
    uint32_t vtO = 0, vtU = 0;
    std::memcpy(&vtO, o, 4);
    std::memcpy(&vtU, u, 4);
    if (!vtpair::Same(vtO, vtU)) return false;
    if (o->mRefCount != u->mRefCount) return false;
    if (!SameVec3(o->mCenter, u->mCenter)) return false;
    if (!SameFloatBits(o->mBoundingRadius, u->mBoundingRadius)) return false;
    if (!SameBox(o->mBoundBox, u->mBoundBox)) return false;
    if (o->mTypeMask != u->mTypeMask || o->mFlagsMask != u->mFlagsMask) return false;
    if (o->mNodes.size() != u->mNodes.size()) return false;
    auto itO = o->mNodes.begin();
    auto itU = u->mNodes.begin();
    for (; itO != o->mNodes.end(); ++itO, ++itU) {
        const auto idxO = static_cast<const FakeSceneNode *>(*itO) - origNodes.data();
        const auto idxU = static_cast<const FakeSceneNode *>(*itU) - oursNodes.data();
        if (idxO != idxU) return false;
    }
    return true;
}

} // namespace

// Exercises all 13 vtable slots, ctor 0x243d65, dtor 0x243e3f, deleting dtor 0x243e4d, and FindNodeByType 0x243f75.
DIFF_TEST(AudioAmbienceScenePartition_Run, 0x243d65)
{
    svcfx::AllocatorScope allocator;
    std::mt19937 rng(0x243d65u);
    std::uniform_real_distribution<float> coordDist(-100.0f, 100.0f);
    std::uniform_real_distribution<float> sizeDist(1.0f, 50.0f);

    for (uint32_t seed = 1; seed <= 100; ++seed) {
        const nGZCompGeom::Vec3 center{coordDist(rng), coordDist(rng), coordDist(rng)};
        const float size = sizeDist(rng);
        const uint8_t fill = static_cast<uint8_t>(0x5Au ^ seed);

        cITSAudioAmbienceScenePartition *const orig = ConstructPartitionSide(false, &center, size, fill);
        cITSAudioAmbienceScenePartition *const ours = ConstructPartitionSide(true, &center, size, fill);

        std::vector<uint32_t> evOrig, evOurs;
        std::vector<FakeSceneNode> nOrig(5), nOurs(5);
        for (uint32_t i = 0; i < 5; ++i) {
            nOrig[i].mId = nOurs[i].mId = i + 1;
            nOrig[i].mTypeId = nOurs[i].mTypeId = (i == 3) ? nOrig[1].mTypeId : (1u << (i * 3));
            nOrig[i].mFlags = nOurs[i].mFlags = 1u << (i * 2 + 1);
            nOrig[i].mPos = nOurs[i].mPos = {center.x + float(i) - 2.0f, center.y + float(i) * 0.5f, center.z - 0.25f};
            nOrig[i].mEvents = &evOrig;
            nOurs[i].mEvents = &evOurs;
        }

        if (!SamePartitionState(orig, ours, nOrig, nOurs)) {
            ctx.Fail("seed %u: post-ctor partition mismatch", seed);
            return;
        }

        // Slot 0: QueryInterface (IID 1 and unknown).
        for (uint32_t iid : {0u, 1u, 0x12345678u}) {
            void *pO = reinterpret_cast<void *>(0x22222222u);
            void *pU = reinterpret_cast<void *>(0x22222222u);
            const bool rO = orig->QueryInterface(iid, &pO);
            const bool rU = ours->QueryInterface(iid, &pU);
            if (rO != rU || (rO && (pO != orig || pU != ours)) || (!rO && (pO != pU))) {
                ctx.Fail("seed %u: QI(0x%x) mismatch", seed, iid);
                return;
            }
        }

        // Slot 1 & 2: AddRef / Release.
        if (orig->AddRef() != ours->AddRef() || orig->Release() != ours->Release()) {
            ctx.Fail("seed %u: AddRef/Release mismatch", seed);
            return;
        }

        // Slot 9, 10, 11: GetPosition, GetBoundBox, GetNodes.
        if (!SameVec3(*orig->GetPosition(), *ours->GetPosition()) ||
            !SameBox(*orig->GetBoundBox(), *ours->GetBoundBox()) ||
            orig->GetNodes()->size() != ours->GetNodes()->size()) {
            ctx.Fail("seed %u: accessors mismatch", seed);
            return;
        }

        // Slot 3: ContainsPosition (center, inside, box corner, outside box inside sphere, outside sphere).
        const float half = size * 0.5f;
        const nGZCompGeom::Vec3 probes[] = {
            center,
            {center.x + half * 0.9f, center.y - half * 0.9f, center.z},
            {center.x + half, center.y + half, center.z + half},
            {center.x + half + 0.1f, center.y, center.z},             // outside box, inside sqrt(2)*size sphere
            {center.x + size * 2.0f, center.y, center.z},             // outside sphere
            {center.x, center.y - half - 0.05f, center.z},            // outside box y
            {center.x, center.y, center.z + half + 0.05f},            // outside box z
        };
        for (const auto &p : probes) {
            const bool cO = orig->ContainsPosition(&p);
            const bool cU = ours->ContainsPosition(&p);
            if (cO != cU) {
                ctx.Fail("seed %u: ContainsPosition mismatch (%d vs %d)", seed, cO, cU);
                return;
            }
        }

        // Slot 4: AddNode (merge=false, merge=true miss, merge=true hit averaging position).
        orig->AddNode(&nOrig[0], false);
        ours->AddNode(&nOurs[0], false);
        orig->AddNode(&nOrig[1], true); // no existing node with n[1]'s type -> adds
        ours->AddNode(&nOurs[1], true);
        orig->AddNode(&nOrig[2], false);
        ours->AddNode(&nOurs[2], false);
        orig->AddNode(&nOrig[3], true); // same type as n[1] -> merges position!
        ours->AddNode(&nOurs[3], true);
        orig->AddNode(&nOrig[3], false); // merge=false -> adds even with duplicate type
        ours->AddNode(&nOurs[3], false);

        if (evOrig != evOurs || !SamePartitionState(orig, ours, nOrig, nOurs) ||
            !SameVec3(nOrig[1].mPos, nOurs[1].mPos)) {
            ctx.Fail("seed %u: AddNode mismatch", seed);
            return;
        }

        // Helper 0x243f75: FindNodeByType (hit first, hit duplicate type returning FIRST match, hit middle, miss).
        // Note: n[1] and n[3] share the same mTypeId and are both in mNodes (n[1] before n[3]).
        for (uint32_t t : {nOrig[0].mTypeId, nOrig[1].mTypeId, nOrig[2].mTypeId, 0x99999999u}) {
            auto *fO = OriginalFunction<cITSAudioAmbienceSceneNode *(__thiscall *)(void *, uint32_t), 0x243f75>()(
                orig, t);
            auto *fU = reinterpret_cast<cTSAudioAmbienceScenePartition *>(ours)->FindNodeByType(t);
            const intptr_t idxO = fO ? (static_cast<FakeSceneNode *>(fO) - nOrig.data()) : -1;
            const intptr_t idxU = fU ? (static_cast<FakeSceneNode *>(fU) - nOurs.data()) : -1;
            if (idxO != idxU || evOrig != evOurs) {
                ctx.Fail("seed %u: FindNodeByType(0x%x) mismatch (%d vs %d)", seed, t, int(idxO), int(idxU));
                return;
            }
        }

        // Slot 5 & 6: HasTypeMask / HasFlagsMask.
        const uint32_t masks[] = {0u, nOrig[0].mTypeId, nOrig[0].mTypeId | nOrig[1].mTypeId, 0xffffffffu,
                                  nOrig[1].mFlags, nOrig[0].mFlags | nOrig[2].mFlags, 0x80000000u};
        for (uint32_t m : masks) {
            if (orig->HasTypeMask(m) != ours->HasTypeMask(m) || orig->HasFlagsMask(m) != ours->HasFlagsMask(m)) {
                ctx.Fail("seed %u: HasTypeMask/HasFlagsMask(0x%x) mismatch", seed, m);
                return;
            }
        }

        // Slot 7: RemoveNode (absent, then present middle, then absent again).
        orig->RemoveNode(&nOrig[4]);
        ours->RemoveNode(&nOurs[4]);
        orig->RemoveNode(&nOrig[1]);
        ours->RemoveNode(&nOurs[1]);
        orig->RemoveNode(&nOrig[1]);
        ours->RemoveNode(&nOurs[1]);
        if (evOrig != evOurs || !SamePartitionState(orig, ours, nOrig, nOurs)) {
            ctx.Fail("seed %u: RemoveNode mismatch", seed);
            return;
        }

        // Slot 8: ClearNodes (populated, then empty).
        orig->ClearNodes();
        ours->ClearNodes();
        orig->ClearNodes();
        ours->ClearNodes();
        if (evOrig != evOurs || !SamePartitionState(orig, ours, nOrig, nOurs)) {
            ctx.Fail("seed %u: ClearNodes mismatch", seed);
            return;
        }

        // Release to 0 -> invokes slot 12 deleting dtor (0x243e4d -> 0x243e3f).
        bool freedO = false, freedU = false;
        {
            difftest::FreeRecorder rec;
            while (orig->Release() != 0) {}
            rec.Stop();
            freedO = rec.Freed(orig);
        }
        {
            difftest::FreeRecorder rec;
            while (ours->Release() != 0) {}
            rec.Stop();
            freedU = rec.Freed(ours);
        }
        if (freedO != freedU || !freedU) {
            ctx.Fail("seed %u: partition Release(0) free mismatch (%d vs %d)", seed, freedO, freedU);
            return;
        }
    }
}

// Exercises all 12 vtable slots, ctor 0x23e694, dtor 0x23e6ea, deleting dtor 0x23e704, and all 4 helpers
// (GetPartitionRange 0x23e780, FindPartitionContainingNode 0x23ecce, FindPartitionContainingPosition 0x23edc5,
// IsPartitionAboveMinZ 0x23eec4) of cTSAudioAmbienceSceneCache.
DIFF_TEST(AudioAmbienceSceneCache_Run, 0x23e694)
{
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    // Both original (*GameAddress<const char *>(0xff5f10)) and ours (ts2_rva_ff5f10) read the audio channel global.
    const char *const kTestChannel = "TSAudio";
    globals.SetWord(0xff5f10, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(kTestChannel)));
    const char *const savedOwnedChannel = ts2_rva_ff5f10;
    ts2_rva_ff5f10 = kTestChannel;
    struct RestoreOwnedChannel {
        const char *saved;
        ~RestoreOwnedChannel() { ts2_rva_ff5f10 = saved; }
    } restoreChannel{savedOwnedChannel};

    VtablePatch logPatch(cRZStd::kVTable, 2, reinterpret_cast<void *>(&CaptureReport));
    vtpair::MirrorSlots mirrorLog(cRZStd::kVTable, GameAddress<void *>(cRZStd::kVTable), {2});

    auto checkCacheState = [&](const cITSAudioAmbienceSceneCache *origC, const cITSAudioAmbienceSceneCache *oursC,
                               bool compareBoundsAndPos, const char *where) -> bool {
        const auto *o = reinterpret_cast<const cTSAudioAmbienceSceneCache *>(origC);
        const auto *u = reinterpret_cast<const cTSAudioAmbienceSceneCache *>(oursC);
        uint32_t vtO = 0, vtU = 0;
        std::memcpy(&vtO, o, 4);
        std::memcpy(&vtU, u, 4);
        if (!vtpair::Same(vtO, vtU)) {
            ctx.Fail("%s: vtable mismatch", where);
            return false;
        }
        if (o->mRefCount != u->mRefCount || !SameFloatBits(o->mCachedMinZ, u->mCachedMinZ) ||
            !SameFloatBits(o->mCachedRadius, u->mCachedRadius) || !SameFloatBits(o->mPartitionSize, u->mPartitionSize) ||
            o->mCountX != u->mCountX || o->mCountY != u->mCountY || o->mCountZ != u->mCountZ ||
            o->mTotalPartitions != u->mTotalPartitions || o->mPartitions.size() != u->mPartitions.size() ||
            o->mActivePartitions.size() != u->mActivePartitions.size()) {
            ctx.Fail("%s: cache header mismatch", where);
            return false;
        }
        if (compareBoundsAndPos) {
            if (!SameVec3(o->mCachedPosition, u->mCachedPosition) || !SameBox(o->mBounds, u->mBounds)) {
                ctx.Fail("%s: cached pos / bounds mismatch", where);
                return false;
            }
        }
        for (size_t i = 0; i < o->mPartitions.size(); ++i) {
            const auto *pO = reinterpret_cast<const cTSAudioAmbienceScenePartition *>(o->mPartitions[i]);
            const auto *pU = reinterpret_cast<const cTSAudioAmbienceScenePartition *>(u->mPartitions[i]);
            if (!SameVec3(pO->mCenter, pU->mCenter) || !SameBox(pO->mBoundBox, pU->mBoundBox) ||
                pO->mRefCount != pU->mRefCount || pO->mNodes.size() != pU->mNodes.size() ||
                pO->mTypeMask != pU->mTypeMask || pO->mFlagsMask != pU->mFlagsMask) {
                ctx.Fail("%s: partition[%u] mismatch", where, unsigned(i));
                return false;
            }
        }
        // Compare active partitions by their index in mPartitions.
        auto idxOf = [](const cTSAudioAmbienceSceneCache *c, cITSAudioAmbienceScenePartition *p) -> int {
            for (size_t i = 0; i < c->mPartitions.size(); ++i) {
                if (c->mPartitions[i] == p) return static_cast<int>(i);
            }
            return -1;
        };
        auto itO = o->mActivePartitions.begin();
        auto itU = u->mActivePartitions.begin();
        for (; itO != o->mActivePartitions.end(); ++itO, ++itU) {
            if (idxOf(o, *itO) != idxOf(u, *itU)) {
                ctx.Fail("%s: active partition index mismatch", where);
                return false;
            }
        }
        return true;
    };

    for (uint32_t seed = 1; seed <= 40; ++seed) {
        const uint8_t fill = static_cast<uint8_t>(0x3Cu ^ seed);
        cITSAudioAmbienceSceneCache *const orig = ConstructCacheSide(false, fill);
        cITSAudioAmbienceSceneCache *const ours = ConstructCacheSide(true, fill);

        // Post-ctor: mCachedPosition (+0x08..+0x13) and mBounds (+0x30..+0x47) are unwritten by original 0x23e694.
        if (!checkCacheState(orig, ours, false, "post-ctor")) return;

        // Slot 0: QueryInterface (IID 1 and unknown).
        for (uint32_t iid : {0u, 1u, 0xabcdef01u}) {
            void *pO = reinterpret_cast<void *>(0x33333333u);
            void *pU = reinterpret_cast<void *>(0x33333333u);
            if (orig->QueryInterface(iid, &pO) != ours->QueryInterface(iid, &pU) ||
                (iid == 1u && (pO != orig || pU != ours)) || (iid != 1u && pO != pU)) {
                ctx.Fail("seed %u: cache QI(0x%x) mismatch", seed, iid);
                return;
            }
        }

        // Slot 1, 2, 3, 9: AddRef, Release, Init, GetActivePartitions.
        if (orig->AddRef() != ours->AddRef() || orig->Release() != ours->Release() ||
            orig->Init() != ours->Init() ||
            orig->GetActivePartitions()->size() != ours->GetActivePartitions()->size()) {
            ctx.Fail("seed %u: basic slots mismatch", seed);
            return;
        }

        // Slot 7 & 8 before SetupPartitions (mTotalPartitions == 0): both sides must return null partition and log.
        {
            FakeSceneNode preO, preU;
            preO.mId = preU.mId = 9;
            preO.mPos = preU.mPos = {1.0f, 2.0f, 3.0f};
            gReports.clear();
            orig->AddNode(&preO, false);
            orig->RemoveNode(&preO);
            const std::vector<ReportRecord> preRepO = gReports;
            gReports.clear();
            ours->AddNode(&preU, false);
            ours->RemoveNode(&preU);
            const std::vector<ReportRecord> preRepU = gReports;
            if (preRepO != preRepU || preRepO.size() != 2) {
                ctx.Fail("seed %u: AddNode/RemoveNode before SetupPartitions mismatch", seed);
                return;
            }
        }

        // Slot 5: SetupPartitions with >= 4000 partitions cap (e.g. 20x20x10 = 4000).
        {
            const nGZCompGeom::BoundBox huge{{0.0f, 0.0f, 0.0f}, {200.0f, 200.0f, 100.0f}};
            orig->SetupPartitions(&huge, 10.0f);
            ours->SetupPartitions(&huge, 10.0f);
            if (!checkCacheState(orig, ours, false, "setup>=4000")) return;
        }

        // Slot 10: QueryActivePartitions when mTotalPartitions == 0.
        {
            const nGZCompGeom::Vec3 qPos{5.0f, 5.0f, 5.0f};
            auto *lO = orig->QueryActivePartitions(&qPos, 0.0f, 25.0f);
            auto *lU = ours->QueryActivePartitions(&qPos, 0.0f, 25.0f);
            if (lO->size() != lU->size() || !checkCacheState(orig, ours, false, "query-empty")) return;
        }

        // Slot 5: SetupPartitions with a real 3D grid (varies per seed, including fractional extents for ceil).
        const float cellSize = 4.0f + float(seed % 5) * 1.5f;
        const nGZCompGeom::BoundBox bounds{
            {-10.0f + float(seed % 3), -5.0f, 0.0f},
            {-10.0f + float(seed % 3) + cellSize * (2.3f + float(seed % 3)), -5.0f + cellSize * 2.7f,
             cellSize * 2.0f},
        };
        orig->SetupPartitions(&bounds, cellSize);
        ours->SetupPartitions(&bounds, cellSize);
        if (!checkCacheState(orig, ours, false, "setup-grid")) return;

        // Slot 7 & 8: AddNode / RemoveNode (in-bounds, duplicate merge, and out-of-bounds error logging).
        std::vector<uint32_t> evO, evU;
        FakeSceneNode inNodeO, inNodeU, dupNodeO, dupNodeU, outNodeO, outNodeU;
        inNodeO.mId = inNodeU.mId = 1;
        inNodeO.mTypeId = inNodeU.mTypeId = 0x10u;
        inNodeO.mFlags = inNodeU.mFlags = 0x01u;
        inNodeO.mPos = inNodeU.mPos = {bounds.min.x + cellSize * 0.6f, bounds.min.y + cellSize * 0.4f,
                                       bounds.min.z + cellSize * 0.5f};
        inNodeO.mEvents = &evO;
        inNodeU.mEvents = &evU;

        dupNodeO = inNodeO;
        dupNodeU = inNodeU;
        dupNodeO.mId = dupNodeU.mId = 2;
        dupNodeO.mPos = dupNodeU.mPos = {bounds.min.x + cellSize * 0.8f, bounds.min.y + cellSize * 0.6f,
                                         bounds.min.z + cellSize * 0.5f};

        outNodeO.mId = outNodeU.mId = 3;
        outNodeO.mTypeId = outNodeU.mTypeId = 0x20u;
        outNodeO.mPos = outNodeU.mPos = {bounds.max.x + 500.0f, bounds.max.y + 500.0f, bounds.max.z + 500.0f};
        outNodeO.mEvents = &evO;
        outNodeU.mEvents = &evU;

        gReports.clear();
        orig->AddNode(&inNodeO, false);
        orig->AddNode(&dupNodeO, true);
        orig->AddNode(&outNodeO, false);
        orig->RemoveNode(&outNodeO);
        orig->RemoveNode(&inNodeO);
        const std::vector<ReportRecord> repOrig = gReports;

        gReports.clear();
        ours->AddNode(&inNodeU, false);
        ours->AddNode(&dupNodeU, true);
        ours->AddNode(&outNodeU, false);
        ours->RemoveNode(&outNodeU);
        ours->RemoveNode(&inNodeU);
        const std::vector<ReportRecord> repOurs = gReports;

        if (repOrig != repOurs || repOrig.size() != 2 || evO != evU || !SameVec3(inNodeO.mPos, inNodeU.mPos) ||
            !checkCacheState(orig, ours, false, "add-remove-node")) {
            ctx.Fail("seed %u: AddNode/RemoveNode mismatch (reports %u vs %u)", seed, unsigned(repOrig.size()),
                     unsigned(repOurs.size()));
            return;
        }

        // Pin ORIGINAL-BUG in 0x23edc5: ix == mCountX (at bounds.min.x + mCountX * cellSize) wraps into next row.
        {
            const auto *oCache = reinterpret_cast<const cTSAudioAmbienceSceneCache *>(orig);
            const nGZCompGeom::Vec3 wrapPos{bounds.min.x + float(oCache->mCountX) * cellSize,
                                            bounds.min.y + cellSize * 0.5f, bounds.min.z + cellSize * 0.5f};
            auto *pO = OriginalFunction<cITSAudioAmbienceScenePartition *(__thiscall *)(void *, const nGZCompGeom::Vec3 *),
                                        0x23edc5>()(orig, &wrapPos);
            auto *pU = reinterpret_cast<cTSAudioAmbienceSceneCache *>(ours)->FindPartitionContainingPosition(&wrapPos);
            const auto *uCache = reinterpret_cast<const cTSAudioAmbienceSceneCache *>(ours);
            int idxO = -1, idxU = -1;
            for (size_t i = 0; i < oCache->mPartitions.size(); ++i) {
                if (oCache->mPartitions[i] == pO) idxO = static_cast<int>(i);
                if (uCache->mPartitions[i] == pU) idxU = static_cast<int>(i);
            }
            if (idxO != idxU || idxO < 0) {
                ctx.Fail("seed %u: FindPartitionContainingPosition row-wrap mismatch (%d vs %d)", seed, idxO, idxU);
                return;
            }
            // Also test huge coordinate guard (beyond kMaxGridCoord) and a far-Z out-of-bounds coordinate.
            const nGZCompGeom::Vec3 hugePos{1e9f, 0.0f, 0.0f};
            auto *hU = reinterpret_cast<cTSAudioAmbienceSceneCache *>(ours)->FindPartitionContainingPosition(&hugePos);
            const nGZCompGeom::Vec3 farZPos{bounds.min.x, bounds.min.y, bounds.min.z + 2000000.0f * cellSize};
            auto *fU = reinterpret_cast<cTSAudioAmbienceSceneCache *>(ours)->FindPartitionContainingPosition(&farZPos);
            if (hU != nullptr || fU != nullptr) {
                ctx.Fail("seed %u: huge/far-Z coord should return nullptr", seed);
                return;
            }
        }

        // Direct check of helper 0x23eec4 (IsPartitionAboveMinZ) with nullptr and real partitions.
        {
            const bool nO = OriginalFunction<bool(__thiscall *)(void *, void *), 0x23eec4>()(orig, nullptr);
            const bool nU = reinterpret_cast<cTSAudioAmbienceSceneCache *>(ours)->IsPartitionAboveMinZ(nullptr);
            if (nO != nU || nO != false) {
                ctx.Fail("seed %u: IsPartitionAboveMinZ(nullptr) mismatch", seed);
                return;
            }
        }

        // Direct check of helper 0x23e780 (GetPartitionRange) across all 6 separated axis faces and an overlap.
        {
            const nGZCompGeom::Vec3 mid{
                (bounds.min.x + bounds.max.x) * 0.5f,
                (bounds.min.y + bounds.max.y) * 0.5f,
                (bounds.min.z + bounds.max.z) * 0.5f,
            };
            const nGZCompGeom::Vec3 rangeQueries[] = {
                {bounds.max.x + 20.0f, mid.y, mid.z},
                {bounds.min.x - 20.0f, mid.y, mid.z},
                {mid.x, bounds.max.y + 20.0f, mid.z},
                {mid.x, bounds.min.y - 20.0f, mid.z},
                {mid.x, mid.y, bounds.max.z + 20.0f},
                {mid.x, mid.y, bounds.min.z - 20.0f},
                mid,
            };
            auto origRange = OriginalFunction<bool(__thiscall *)(void *, const nGZCompGeom::Vec3 *, float, int32_t *,
                                                                 int32_t *),
                                              0x23e780>();
            for (const nGZCompGeom::Vec3 &q : rangeQueries) {
                int32_t minO[3] = {-9, -9, -9}, maxO[3] = {-9, -9, -9};
                int32_t minU[3] = {-9, -9, -9}, maxU[3] = {-9, -9, -9};
                const bool rO = origRange(orig, &q, 1.0f, minO, maxO);
                const bool rU = reinterpret_cast<cTSAudioAmbienceSceneCache *>(ours)->GetPartitionRange(&q, 1.0f, minU,
                                                                                                        maxU);
                if (rO != rU || std::memcmp(minO, minU, sizeof(minO)) != 0 ||
                    std::memcmp(maxO, maxU, sizeof(maxO)) != 0) {
                    ctx.Fail("seed %u: GetPartitionRange mismatch (ret %d vs %d)", seed, int(rO), int(rU));
                    return;
                }
            }
        }

        // Slot 10: QueryActivePartitions across hits, misses, out-of-bounds, and minZ cutoffs.
        struct QueryCase {
            nGZCompGeom::Vec3 pos;
            float minZ;
            float radius;
        };
        const QueryCase queries[] = {
            {{bounds.min.x + cellSize, bounds.min.y + cellSize, bounds.min.z + cellSize * 0.5f},
             bounds.min.z + cellSize * 0.5f, cellSize * 1.6f},
            // Same query (cache hit)
            {{bounds.min.x + cellSize, bounds.min.y + cellSize, bounds.min.z + cellSize * 0.5f},
             bounds.min.z + cellSize * 0.5f, cellSize * 1.6f},
            // Only minZ changed -> cache miss, minZ above all boxes
            {{bounds.min.x + cellSize, bounds.min.y + cellSize, bounds.min.z + cellSize * 0.5f},
             bounds.max.z + 10.0f, cellSize * 1.6f},
            // Exact top-layer corner Z (pins corner.z >= mCachedMinZ vs > in IsPartitionAboveMinZ)
            {{bounds.min.x + cellSize, bounds.min.y + cellSize, bounds.min.z + cellSize * 0.5f},
             bounds.min.z + cellSize * 2.0f, cellSize * 10.0f},
            // Only radius changed -> cache miss, large radius covering everything
            {{bounds.min.x + cellSize, bounds.min.y + cellSize, bounds.min.z + cellSize * 0.5f},
             bounds.min.z - 5.0f, cellSize * 10.0f},
            // Out-of-bounds query -> GetPartitionRange returns false
            {{bounds.max.x + 200.0f, bounds.max.y + 200.0f, bounds.max.z + 200.0f}, 0.0f, 5.0f},
            // Partially overlapping min corner
            {{bounds.min.x - 1.0f, bounds.min.y - 1.0f, bounds.min.z - 1.0f}, bounds.min.z, cellSize * 2.0f},
        };
        for (size_t qi = 0; qi < sizeof(queries) / sizeof(queries[0]); ++qi) {
            orig->QueryActivePartitions(&queries[qi].pos, queries[qi].minZ, queries[qi].radius);
            ours->QueryActivePartitions(&queries[qi].pos, queries[qi].minZ, queries[qi].radius);
            if (!checkCacheState(orig, ours, true, "query")) return;
        }

        // Direct check of helper 0x23e780 (GetPartitionRange) for hit, exact-max-edge (pins 0.0001f clamp), and miss.
        {
            const nGZCompGeom::Vec3 edgePos{bounds.max.x, bounds.max.y, bounds.max.z};
            const nGZCompGeom::Vec3 rangePos[] = {queries[0].pos, edgePos};
            const float rangeRad[] = {queries[0].radius, cellSize * 0.5f};
            for (int k = 0; k < 2; ++k) {
                int32_t minO[3] = {}, maxO[3] = {}, minU[3] = {}, maxU[3] = {};
                const bool rO = OriginalFunction<bool(__thiscall *)(void *, const nGZCompGeom::Vec3 *, float, int32_t *,
                                                                    int32_t *),
                                                 0x23e780>()(orig, &rangePos[k], rangeRad[k], minO, maxO);
                const bool rU = reinterpret_cast<cTSAudioAmbienceSceneCache *>(ours)->GetPartitionRange(
                    &rangePos[k], rangeRad[k], minU, maxU);
                if (rO != rU || std::memcmp(minO, minU, sizeof(minO)) != 0 ||
                    std::memcmp(maxO, maxU, sizeof(maxO)) != 0) {
                    ctx.Fail("seed %u: GetPartitionRange[%d] mismatch", seed, k);
                    return;
                }
            }
        }

        // Re-add a node before Shutdown so Clear() exercises partition->ClearNodes() + node Release().
        orig->AddNode(&inNodeO, false);
        ours->AddNode(&inNodeU, false);

        // Slot 4: Shutdown (calls Clear virtually, returns true).
        if (orig->Shutdown() != ours->Shutdown() || evO != evU || !checkCacheState(orig, ours, true, "shutdown")) {
            ctx.Fail("seed %u: Shutdown mismatch", seed);
            return;
        }

        // Release to 0 -> invokes slot 11 deleting dtor (0x23e704 -> 0x23e6ea).
        bool freedO = false, freedU = false;
        {
            difftest::FreeRecorder rec;
            while (orig->Release() != 0) {}
            rec.Stop();
            freedO = rec.Freed(orig);
        }
        {
            difftest::FreeRecorder rec;
            while (ours->Release() != 0) {}
            rec.Stop();
            freedU = rec.Freed(ours);
        }
        if (freedO != freedU || !freedU) {
            ctx.Fail("seed %u: cache Release(0) free mismatch (%d vs %d)", seed, freedO, freedU);
            return;
        }
    }

    // Verify int64_t linear-index overflow guard: 32x32x1 grid (1024 partitions, cell 1.0) with iz = 2^22 = 4194304
    // (32 * 2^22 * 32 = 2^32 wraps to 0 in int32_t, which would return mPartitions[0]; int64_t returns nullptr).
    {
        auto *cache = new cTSAudioAmbienceSceneCache;
        cache->AddRef();
        const nGZCompGeom::BoundBox grid32x32{{0.0f, 0.0f, 0.0f}, {32.0f, 32.0f, 1.0f}};
        cache->SetupPartitions(&grid32x32, 1.0f);
        const nGZCompGeom::Vec3 overflowZ{0.5f, 0.5f, 4194304.0f};
        if (cache->FindPartitionContainingPosition(&overflowZ) != nullptr) {
            ctx.Fail("32x32x1 far-Z int32 wrap guard failed");
            return;
        }
        cache->Shutdown();
        cache->Release();
    }
}
