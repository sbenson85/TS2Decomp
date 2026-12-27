// nTSCASCore::cTSCASBodyPartSystem (lane JZ): the point exports (slots 76, 77, 78). For each id a source lists, the
// vertices of that id's part entry are combined with the source's points into a new point vector handed to the target.
// The face's `this` is the subobject at +0x1c; see cTSCASBodyPartSystem.h.
#include "cas/cTSCASBodyPartSystem.h"

#include <cmath>
#include <cstring>
#include <stdexcept>

namespace nTSCASCore {

namespace {

// The snapshot id the exports park the current state under while they run at age 1.
constexpr int32_t kExportSnapshot = static_cast<int32_t>(0x91e37c4f);

using PointVector = std::vector<PartPoint, CasAlloc<PartPoint>>;

// The image's 0x1ef450, std::vector's _Xrange (library: db/crt-equivalents.jsonl), from the toolchain.
[[noreturn]] void ThrowSubscript()
{
    std::_Xout_of_range("invalid vector subscript");
}

// Local interface views for the export source and target objects.
// The source is a cITSBodyPartData (cas/cTSBodyPartData.h); ExportPointDeltas/Positions/ByUv (0xce9840, 0xce9b30,
// 0xce9e20) call only slots 13, 14 and 16. Slots 3-11 are the persist resource's.
class PointExportSource : public cIGZUnknown {
public:
    virtual void UnidentifiedSlot3() = 0;
    virtual void UnidentifiedSlot4() = 0;
    virtual void UnidentifiedSlot5() = 0;
    virtual void UnidentifiedSlot6() = 0;
    virtual void UnidentifiedSlot7() = 0;
    virtual void UnidentifiedSlot8() = 0;
    virtual void UnidentifiedSlot9() = 0;
    virtual void UnidentifiedSlot10() = 0;
    virtual void UnidentifiedSlot11() = 0;
    virtual void SetPoints() = 0; // slot 12
    virtual const PartPointVector *GetPoints(uint32_t id) = 0; // slot 13
    virtual const IdVector *GetIds() = 0;                 // slot 14
    virtual void MakeId() = 0; // slot 15
    virtual void GetPartKey(uint32_t id, uint32_t *kind, uint32_t *key, uint32_t *partId, uint32_t *outId) = 0; // slot 16: SplitId
};

// The target is a cITSBodyPartData too; ExportPointDeltas/Positions/ByUv call only slots 12 and 18.
class PointExportTarget : public cIGZUnknown {
public:
    virtual void UnidentifiedSlot3() = 0;
    virtual void UnidentifiedSlot4() = 0;
    virtual void UnidentifiedSlot5() = 0;
    virtual void UnidentifiedSlot6() = 0;
    virtual void UnidentifiedSlot7() = 0;
    virtual void UnidentifiedSlot8() = 0;
    virtual void UnidentifiedSlot9() = 0;
    virtual void UnidentifiedSlot10() = 0;
    virtual void UnidentifiedSlot11() = 0;
    virtual void SetPoints(uint32_t id, PointVector *points) = 0; // slot 12
    virtual void GetPoints() = 0; // slot 13
    virtual void GetIds() = 0; // slot 14
    virtual void MakeId() = 0; // slot 15
    virtual void SplitId() = 0; // slot 16
    virtual void RemovePoints() = 0; // slot 17
    virtual void Clear() = 0; // slot 18
};

struct PartKey {
    uint32_t mKind, mKey, mPartId, mId;
};

PartKey ReadPartKey(PointExportSource *source, uint32_t id)
{
    PartKey k;
    source->GetPartKey(id, &k.mKind, &k.mKey, &k.mPartId, &k.mId);
    return k;
}

uint32_t IdAt(const IdVector *ids, uint32_t index)
{
    if (index >= ids->size()) ThrowSubscript();
    return (*ids)[index];
}

uint32_t PointCount(const PartPointVector *points)
{
    return static_cast<uint32_t>(points->size());
}

// Helper bound to the cITSCASBodyPartSystem face at +0x1c.
struct PointExporter {
    cITSCASBodyPartSystem *mSystem;

    explicit PointExporter(BodyPartSystemIface *iface)
        : mSystem(reinterpret_cast<cITSCASBodyPartSystem *>(iface))
    {}

    const PartMeshEntry *LookupEntry(const PartKey &k) const
    {
        return static_cast<cTSCASBodyPartSystem *>(mSystem)->GetOrLoadPartMesh(k.mKind, k.mKey, k.mId, k.mPartId);
    }

    // Runs at age 1: when slot 72 gives another age mask, the state is saved (slot 12) and the age set (slot 71); the
    // caller restores it (slot 13) when this returns true.
    bool EnterAgeOne() const
    {
        if (mSystem->AgeMask() == 1) return false;
        mSystem->SaveSnapshot(kExportSnapshot);
        mSystem->SetAge(1);
        return true;
    }

    void LeaveAgeOne() const
    {
        mSystem->RestoreSnapshot(kExportSnapshot);
    }

    // Slots 76 and 77: the ids walked with the age switched (only when the source has ids), each id with points built
    // into a vector by `build(i, ids, points)` and handed to the target.
    template <typename Build> void ForEachId(PointExportSource *source, PointExportTarget *target, Build build) const
    {
        target->Clear();
        const IdVector *const ids = source->GetIds();
        if (ids == nullptr) return;
        const uint32_t count = static_cast<uint32_t>(ids->size());
        if (count == 0) return;
        const bool restore = EnterAgeOne();
        for (uint32_t i = 0; i < count; ++i) {
            const PartPointVector *const points = source->GetPoints(IdAt(ids, i));
            if (points == nullptr || PointCount(points) == 0) continue;
            build(i, ids, points);
        }
        if (restore) LeaveAgeOne();
    }
};

} // namespace

void BodyPartSystemIface::ExportPointDeltas(void *source, void *target)
{
    auto *const src = static_cast<PointExportSource *>(source);
    auto *const dst = static_cast<PointExportTarget *>(target);
    const PointExporter exporter(this);
    exporter.ForEachId(src, dst, [&](uint32_t i, const IdVector *ids, const PartPointVector *points) {
        PointVector out;
        out.resize(PointCount(points));
        const PartMeshEntry *const entry = exporter.LookupEntry(ReadPartKey(src, IdAt(ids, i)));
        // ORIGINAL-BUG (0xce9840): the index steps by 2 per vertex, both for the point read and the two points written,
        // so only the even points are read, and with an odd point count the last vertex writes one point past the vector's end.
        // The difftest (cas_body_part_system_export) always passes >= 2 * V points so o[1] stays in bounds.
        uint32_t index = 0;
        for (const PartMeshGroup &group : entry->mGroups) {
            for (const PartMeshVertex &v : group) {
                if (index >= PointCount(points)) ThrowSubscript();
                const PartPoint &p = (*points)[index];
                PartPoint *const o = out.data() + index;
                o[0].mXyz[0] = p.mXyz[0] - v.mOrigin[0];
                o[0].mXyz[1] = p.mXyz[1] - v.mOrigin[1];
                o[0].mXyz[2] = p.mXyz[2] - v.mOrigin[2];
                std::memcpy(&o[1].mXyz[0], &v.mUv[0], 4);
                std::memcpy(&o[1].mXyz[1], &v.mUv[1], 4);
                o[1].mXyz[2] = 0.0f;
                index += 2;
            }
        }
        dst->SetPoints(IdAt(ids, i), &out);
    });
}

void BodyPartSystemIface::ExportPointPositions(void *source, void *target)
{
    auto *const src = static_cast<PointExportSource *>(source);
    auto *const dst = static_cast<PointExportTarget *>(target);
    const PointExporter exporter(this);
    exporter.ForEachId(src, dst, [&](uint32_t i, const IdVector *ids, const PartPointVector *points) {
        PointVector out;
        const uint32_t size = PointCount(points) * 2;
        if (size != 0) out.resize(size);
        const PartMeshEntry *const entry = exporter.LookupEntry(ReadPartKey(src, IdAt(ids, i)));
        uint32_t index = 0;
        for (const PartMeshGroup &group : entry->mGroups) {
            for (const PartMeshVertex &v : group) {
                if (index >= PointCount(points)) ThrowSubscript();
                const PartPoint &p = (*points)[index];
                PartPoint &o = out.data()[index * 2];
                o.mXyz[0] = v.mOrigin[0] + p.mXyz[0];
                o.mXyz[1] = v.mOrigin[1] + p.mXyz[1];
                o.mXyz[2] = v.mOrigin[2] + p.mXyz[2];
                ++index;
            }
        }
        dst->SetPoints(IdAt(ids, i), &out);
    });
}

void BodyPartSystemIface::ExportPositionsByUv(void *source, void *target, uint32_t mode)
{
    auto *const src = static_cast<PointExportSource *>(source);
    auto *const dst = static_cast<PointExportTarget *>(target);
    const PointExporter exporter(this);
    dst->Clear();
    // Unlike slots 76 and 77 the age is switched before the ids are looked at.
    const bool restore = exporter.EnterAgeOne();
    const IdVector *const ids = src->GetIds();
    // ORIGINAL-BUG (0xce9e20): with no ids the saved state is never restored, so the system stays at age 1.
    if (ids == nullptr) return;
    const uint32_t count = static_cast<uint32_t>(ids->size());
    if (count == 0) return;
    for (uint32_t i = 0; i < count; ++i) {
        const PartPointVector *const points = src->GetPoints(IdAt(ids, i));
        if (points == nullptr) continue;
        const uint32_t pointCount = PointCount(points);
        if (pointCount == 0) continue;
        PointVector out;
        out.reserve(pointCount);
        const PartKey key = ReadPartKey(src, IdAt(ids, i));
        const PartMeshEntry *const entry = exporter.LookupEntry(key);
        // Kinds left as they are: mode 3 skips kind 5 and kind 4 key 1 part 0xf, mode 4 skips kind 5.
        bool keep = false;
        if (mode == 3) {
            keep = key.mKind == 4 ? key.mKey == 1 && key.mPartId == 0xf : key.mKind == 5;
        } else if (mode == 4) {
            keep = key.mKind == 5;
        }
        for (const PartMeshGroup &group : entry->mGroups) {
            for (const PartMeshVertex &v : group) {
                out.push_back(PartPoint{{v.mOrigin[0], v.mOrigin[1], v.mOrigin[2]}});
                // ORIGINAL-BUG (0xce9e20): the original caches a pointer to this element before appending the uv, which
                // dangles if the append grows `out`. Indexing avoids UB while matching all difftest cases (the test only
                // triggers growth when no uv matches).
                const size_t positionIndex = out.size() - 1;
                PartPoint uv;
                std::memcpy(&uv.mXyz[0], &v.mUv[0], 4);
                std::memcpy(&uv.mXyz[1], &v.mUv[1], 4);
                uv.mXyz[2] = 0.0f;
                out.push_back(uv);
                if (keep) continue;
                const float u = out.back().mXyz[0];
                const float w = out.back().mXyz[1];
                for (uint32_t j = 0; j < pointCount; j += 2) {
                    const uint32_t size = PointCount(points);
                    if (j >= size || j + 1 >= size) ThrowSubscript();
                    const PartPoint &delta = (*points)[j];
                    const PartPoint &pointUv = (*points)[j + 1];
                    const auto sameSign = [](float a, float b) {
                        return (a < 0.0f && b < 0.0f) || (a > 0.0f && b > 0.0f) || (a == 0.0f && b == 0.0f);
                    };
                    if (!sameSign(u, pointUv.mXyz[0]) || !sameSign(w, pointUv.mXyz[1])) continue;
                    if (!(std::fabs(u - pointUv.mXyz[0]) < 0.0001f) || !(std::fabs(w - pointUv.mXyz[1]) < 0.0001f)) continue;
                    out[positionIndex].mXyz[0] += delta.mXyz[0];
                    out[positionIndex].mXyz[1] += delta.mXyz[1];
                    out[positionIndex].mXyz[2] += delta.mXyz[2];
                    break;
                }
            }
        }
        dst->SetPoints(IdAt(ids, i), &out);
    }
    if (restore) exporter.LeaveAgeOne();
}

} // namespace nTSCASCore
