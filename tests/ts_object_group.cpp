// Differential tests for cTSObjectGroup (src/ts/cTSObjectGroup.h, src/ts/cTSObjectGroup.cpp).
// Covers ctor 0x5499b0, deleting dtor 0x5499e0 (slot 9), QueryInterface 0x549aa0 (slot 0),
// folded AddRef/Release (slots 1, 2), Save 0x549b80 (slot 3), Load 0x549ad0 (slot 4),
// AddMember 0x549a50 (slot 5), RemoveMember 0x549b40 (slot 6), GetMemberId 0x549a90 (slot 7),
// GetMemberCount 0x549a80 (slot 8), and the hooked construct adapter.
#include "difftest.h"
#include "free_recorder.h"
#include "game/game.h"
#include "game/original.h"
#include "game/vtable.h"
#include "ts_services_fixture.h"
#include "shape.h"
#include "ts/cTSObjectGroup.h"
#include "vt_pairs.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <vector>

namespace {

const void *OwnObjectGroupVTable()
{
    cTSObjectGroup sample;
    const void *vt = nullptr;
    std::memcpy(&vt, &sample, sizeof(vt));
    return vt;
}

const vtpair::Entry kTSObjectGroupPairs[] = {
    {"cTSObjectGroup", cTSObjectGroup::kVTable, &OwnObjectGroupVTable},
};
REGISTER_VT_PAIRS(kTSObjectGroupPairs);

// Recording fake cIGZOStream for Save (0x549b80).
class FakeOStream : public cIGZOStream {
public:
    std::vector<uint32_t> mLog;
    uint32_t mError = 0;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint32_t Flush() override { return 0; }
    uint32_t SetSint8(int8_t) override { return 0; }
    uint32_t SetUint8(uint8_t) override { return 0; }
    uint32_t SetSint16(int16_t value) override
    {
        mLog.push_back(0x16u);
        mLog.push_back(static_cast<uint16_t>(value));
        return 1;
    }
    uint32_t SetUint16(uint16_t) override { return 0; }
    uint32_t SetSint32(int32_t value) override
    {
        mLog.push_back(0x32u);
        mLog.push_back(static_cast<uint32_t>(value));
        return 1;
    }
    uint32_t SetUint32(uint32_t) override { return 0; }
    uint32_t SetSint64(int64_t) override { return 0; }
    uint32_t SetUint64(uint64_t) override { return 0; }
    uint32_t SetFloat32(float) override { return 0; }
    uint32_t SetFloat64(double) override { return 0; }
    uint8_t SetRZCharStr(const char *) override { return 0; }
    uint32_t SetGZStr(const cIGZString *) override { return 0; }
    uint32_t SetGZSerializable(cIGZSerializable *) override { return 0; }
    uint32_t SetVoid(const void *, uint32_t) override { return 0; }
    uint32_t GetError() override
    {
        mLog.push_back(0xEEu);
        return mError;
    }
    void *SetOwner(cIGZVariant *) override { return nullptr; }
    cIGZVariant *GetOwner() override { return nullptr; }
    bool SetByteOrder(uint32_t) override { return true; }
    bool Reset() override { return true; }
};

// Recording fake cIGZIStream for Load (0x549ad0).
class FakeIStream : public cIGZIStream {
public:
    int32_t mCount = 0;
    std::vector<int16_t> mValues;
    size_t mCursor = 0;
    uint32_t mError = 0;
    std::vector<uint32_t> mLog;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint32_t Skip(uint32_t) override { return 0; }
    bool GetSint8(int8_t *) override { return false; }
    bool GetUint8(uint8_t *) override { return false; }
    bool GetSint16(int16_t *value) override
    {
        mLog.push_back(0x16u);
        *value = (mCursor < mValues.size()) ? mValues[mCursor++] : 0;
        return true;
    }
    bool GetUint16(uint16_t *) override { return false; }
    bool GetSint32(int32_t *value) override
    {
        mLog.push_back(0x32u);
        *value = mCount;
        return true;
    }
    bool GetUint32(uint32_t *) override { return false; }
    bool GetSint64(int64_t *) override { return false; }
    bool GetUint64(uint64_t *) override { return false; }
    bool GetFloat32(float *) override { return false; }
    bool GetFloat64(double *) override { return false; }
    uint8_t GetRZCharStr(char *, uint32_t) override { return 0; }
    uint8_t GetGZStr(cIGZString *) override { return 0; }
    uint32_t GetGZSerializable(cIGZSerializable *) override { return 0; }
    uint32_t GetVoid(void *, uint32_t) override { return 0; }
    uint32_t GetError() override
    {
        mLog.push_back(0xEEu);
        return mError;
    }
    void *SetOwner(cIGZVariant *) override { return nullptr; }
    cIGZVariant *GetOwner() override { return nullptr; }
    bool SetByteOrder(uint32_t) override { return true; }
    bool Reset() override { return true; }
};

cITSObjectGroup *ConstructSide(bool ours, uint8_t fill)
{
    void *mem = ::operator new(cTSObjectGroup::kSize);
    std::memset(mem, fill, cTSObjectGroup::kSize);
    if (ours) return cTSObjectGroupAdapters::Construct(mem, nullptr);
    return OriginalFunction<cITSObjectGroup *(__thiscall *)(void *), 0x5499b0>()(mem);
}

struct GroupSnapshot {
    uint32_t vtable = 0;
    uint32_t refCount = 0;
    std::vector<int16_t> members;
};

GroupSnapshot Snap(const cITSObjectGroup *obj)
{
    const auto *g = reinterpret_cast<const cTSObjectGroup *>(obj);
    GroupSnapshot s;
    std::memcpy(&s.vtable, g, sizeof(s.vtable));
    s.refCount = g->mRefCount;
    s.members = g->mMembers;
    return s;
}

bool SameSnap(const GroupSnapshot &orig, const GroupSnapshot &ours)
{
    return vtpair::Same(orig.vtable, ours.vtable) && orig.refCount == ours.refCount && orig.members == ours.members;
}

} // namespace

// Exercises all 10 slots of cTSObjectGroup through both vtables, plus ctor 0x5499b0 and deleting dtor 0x5499e0.
DIFF_TEST(TSObjectGroup_Run, 0x5499b0)
{
    svcfx::AllocatorScope allocator;
    std::mt19937 rng(0x5499b0u);

    for (uint32_t seed = 1; seed <= 200; ++seed) {
        const uint8_t fill = static_cast<uint8_t>(0xA5u ^ seed);
        cITSObjectGroup *const orig = ConstructSide(false, fill);
        cITSObjectGroup *const ours = ConstructSide(true, fill);

        if (!SameSnap(Snap(orig), Snap(ours))) {
            ctx.Fail("seed %u: post-ctor state mismatch", seed);
            return;
        }

        // Slot 0: QueryInterface with unknown, cIGZUnknown (1), and cITSObjectGroup (0xec0da1c2).
        const uint32_t iids[] = {0u, 1u, cITSObjectGroup::kInterfaceId, 0xdeadbeefu};
        for (uint32_t iid : iids) {
            void *outOrig = reinterpret_cast<void *>(0x11111111u);
            void *outOurs = reinterpret_cast<void *>(0x11111111u);
            const bool rOrig = orig->QueryInterface(iid, &outOrig);
            const bool rOurs = ours->QueryInterface(iid, &outOurs);
            if (rOrig != rOurs) {
                ctx.Fail("seed %u: QI(0x%x) ret %d vs %d", seed, iid, rOrig, rOurs);
                return;
            }
            if (rOrig) {
                if (outOrig != orig || outOurs != ours) {
                    ctx.Fail("seed %u: QI(0x%x) out ptr mismatch", seed, iid);
                    return;
                }
            } else {
                if (outOrig != reinterpret_cast<void *>(0x11111111u) ||
                    outOurs != reinterpret_cast<void *>(0x11111111u)) {
                    ctx.Fail("seed %u: QI(0x%x) clobbered out on failure", seed, iid);
                    return;
                }
            }
        }

        // Slot 1 & 2: AddRef / Release (non-zero).
        const uint32_t aOrig = orig->AddRef();
        const uint32_t aOurs = ours->AddRef();
        const uint32_t relOrig = orig->Release();
        const uint32_t relOurs = ours->Release();
        if (aOrig != aOurs || relOrig != relOurs || !SameSnap(Snap(orig), Snap(ours))) {
            ctx.Fail("seed %u: AddRef/Release mismatch (%u/%u vs %u/%u)", seed, aOrig, relOrig, aOurs, relOurs);
            return;
        }

        // Slot 6 on empty group: RemoveMember no-op.
        orig->RemoveMember(static_cast<int16_t>(seed));
        ours->RemoveMember(static_cast<int16_t>(seed));
        if (!SameSnap(Snap(orig), Snap(ours))) {
            ctx.Fail("seed %u: RemoveMember on empty mismatch", seed);
            return;
        }

        // Slot 5: AddMember (including non-adjacent duplicates and boundary int16 values).
        const int16_t edges[] = {-32768, 42, 0, 1, 42, -1, 32767};
        const size_t nAdd = (seed % 16) + 1;
        for (size_t i = 0; i < nAdd; ++i) {
            const int16_t val = (i < 7 && (seed & 1)) ? edges[i] : static_cast<int16_t>(rng());
            orig->AddMember(val);
            ours->AddMember(val);
            if (!SameSnap(Snap(orig), Snap(ours))) {
                ctx.Fail("seed %u: AddMember(%d) mismatch", seed, val);
                return;
            }
        }

        // Slot 8 & 7: GetMemberCount and GetMemberId (with upper bits on index = 0..count-1).
        const int32_t cOrig = orig->GetMemberCount();
        const int32_t cOurs = ours->GetMemberCount();
        if (cOrig != cOurs) {
            ctx.Fail("seed %u: GetMemberCount %d vs %d", seed, cOrig, cOurs);
            return;
        }
        for (int32_t i = 0; i < cOrig; ++i) {
            const int16_t idOrig = orig->GetMemberId(static_cast<uint32_t>(i));
            const int16_t idOurs = ours->GetMemberId(static_cast<uint32_t>(i));
            if (idOrig != idOurs) {
                ctx.Fail("seed %u: GetMemberId(%d) %d vs %d", seed, i, idOrig, idOurs);
                return;
            }
        }

        // Slot 3: Save with error = 0, 1, 0x100 (low byte 0), 0x101.
        const uint32_t errCodes[] = {0u, 1u, 0x100u, 0x101u};
        const uint32_t err = errCodes[seed % 4];
        FakeOStream oOrig, oOurs;
        oOrig.mError = err;
        oOurs.mError = err;
        const bool sOrig = orig->Save(&oOrig);
        const bool sOurs = ours->Save(&oOurs);
        if (sOrig != sOurs || oOrig.mLog != oOurs.mLog) {
            ctx.Fail("seed %u: Save(err=0x%x) mismatch (%d vs %d)", seed, err, sOrig, sOurs);
            return;
        }

        // Slot 6: RemoveMember (existing first/middle/last, non-adjacent duplicate, and absent).
        if (cOrig > 0) {
            const int16_t victim = (seed & 1)
                                       ? static_cast<int16_t>(42)
                                       : orig->GetMemberId(static_cast<uint32_t>(seed % static_cast<uint32_t>(cOrig)));
            orig->RemoveMember(victim);
            ours->RemoveMember(victim);
            orig->RemoveMember(static_cast<int16_t>(0x5555));
            ours->RemoveMember(static_cast<int16_t>(0x5555));
            if (!SameSnap(Snap(orig), Snap(ours))) {
                ctx.Fail("seed %u: RemoveMember mismatch", seed);
                return;
            }
        }

        // Slot 4: Load (count < 0, 0, 1, 5; appends to existing members; error codes).
        const int32_t loadCounts[] = {-3, 0, 1, 5};
        FakeIStream iOrig, iOurs;
        iOrig.mCount = iOurs.mCount = loadCounts[seed % 4];
        iOrig.mError = iOurs.mError = errCodes[(seed + 1) % 4];
        for (int k = 0; k < 5; ++k) {
            const int16_t v = static_cast<int16_t>(rng());
            iOrig.mValues.push_back(v);
            iOurs.mValues.push_back(v);
        }
        const bool lOrig = orig->Load(&iOrig);
        const bool lOurs = ours->Load(&iOurs);
        if (lOrig != lOurs || iOrig.mLog != iOurs.mLog || !SameSnap(Snap(orig), Snap(ours))) {
            ctx.Fail("seed %u: Load(count=%d, err=0x%x) mismatch", seed, iOrig.mCount, iOrig.mError);
            return;
        }

        // Release remaining refs down to 0 -> invokes slot 9 deleting destructor on both sides.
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
            ctx.Fail("seed %u: Release(0) free mismatch (%d vs %d)", seed, freedO, freedU);
            return;
        }
    }

    // Also test Release(0) on a large vector (>4096 bytes) to exercise the MSVC big-allocation free path in dtor.
    {
        cITSObjectGroup *const orig = ConstructSide(false, 0xCC);
        cITSObjectGroup *const ours = ConstructSide(true, 0xCC);
        orig->AddRef();
        ours->AddRef();
        for (int i = 0; i < 2500; ++i) {
            orig->AddMember(static_cast<int16_t>(i));
            ours->AddMember(static_cast<int16_t>(i));
        }
        if (!SameSnap(Snap(orig), Snap(ours))) {
            ctx.Fail("large vector mismatch");
            return;
        }
        orig->Release();
        ours->Release();
    }
}
