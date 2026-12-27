// The placement validator's findings (lane 261213zn): src/world/SnapState.h.
#include "world/SnapState.h"

#include <functional>
#include <new>

#include "rz/GameAllocator.h"
#include "simantics/SimGeometry.h"
#include "world/WorldTileMath.h"
#include "world/cWorldDB.h"

namespace ObjectPlacement {

namespace {

Vec3 OnGroundAt(const Vec3 &where)
{
    Vec3 grounded;
    worldmath::WithGroundHeight(&grounded.x, &where.x);
    return grounded;
}

} // namespace

// 0x7eff40
SnapErrorReport::SnapErrorReport(int32_t code, OnGround, const Vec3 &position) : mCode(code), mPosition(OnGroundAt(position))
{
}

// 0x7effb0
SnapErrorReport::SnapErrorReport(int32_t code, OnGround, const Vec3 &position, ifaces::cTSObject *object, uint32_t kind)
    : mCode(code), mKind(kind)
{
    mPosition = OnGroundAt(position);
    mObject = object;
}

// 0x7f0070
SnapErrorReport::SnapErrorReport(int32_t code, OnGround, const nTSWorld::WorldTile &tile) : mCode(code)
{
    Vec3 centre;
    simgeom::TileCentre(&centre.x, &tile.x);
    mPosition = OnGroundAt(centre);
}

// 0x7efec0
SnapErrorReport::SnapErrorReport(int32_t code, OnGround, const worldmath::TileQuadrant &quadrant) : mCode(code)
{
    Vec3 centre;
    worldmath::QuadrantCentre(&centre.x, &quadrant);
    mPosition = OnGroundAt(centre);
}

// 0x7f00f0
SnapErrorReport::SnapErrorReport(int32_t code, OnGroundAtCorner, const nTSWorld::WorldTile &tile) : mCode(code)
{
    Vec3 corner;
    worldmath::TileToFloats(&corner.x, &tile.x);
    mPosition = OnGroundAt(corner);
}

// 0x7f0170
SnapErrorReport::SnapErrorReport(int32_t code, OnGround, const BoundBox &box) : mCode(code)
{
    const Vec3 middle{(box.max.x + box.min.x) * 0.5f, (box.max.y + box.min.y) * 0.5f, box.min.z};
    mPosition = OnGroundAt(middle);
}

// 0x7f0220
SnapErrorReport::SnapErrorReport(int32_t code, ifaces::cTSObject *object, uint32_t kind) : mCode(code), mKind(kind)
{
    if (!object) return;
    float placed[3];
    const float *const at = object->GetPlacedPosition(placed);
    mPosition = Vec3{at[0], at[1], at[2]};
    mObject = object;
}

// 0x7f05a0
SnapErrorReport &SnapErrorReport::operator=(const SnapErrorReport &other)
{
    mCode = other.mCode;
    mPosition = other.mPosition;
    mObject = other.mObject;
    mKind = other.mKind;
    return *this;
}

// 0x7f0c70
int32_t __cdecl EffectiveCode(const SnapErrorReport &report)
{
    switch (report.GetKind()) {
    case 1: return 5;
    case 2: return 9;
    default: return report.Code();
    }
}

// 0x78e05a
// ORIGINAL-BUG (0x78e05a): NearlyEqual is non-transitive, so this comparator is not a strict weak ordering on
// nearly-equal coordinates; kept to match the original std::map/std::set tree layout on valid lot positions.
bool PositionLess::operator()(Vec3 a, Vec3 b) const
{
    if (!nGZCompGeom::NearlyEqual(a.z, b.z)) return a.z < b.z;
    if (!nGZCompGeom::NearlyEqual(a.x, b.x)) return a.x < b.x;
    return a.y < b.y;
}

// 0x7f0660
bool ReportLess::operator()(const SnapErrorReport &a, const SnapErrorReport &b) const
{
    const int32_t codeA = EffectiveCode(a);
    const int32_t codeB = EffectiveCode(b);
    if (codeA != codeB) return codeA < codeB;
    if (a.Object() != b.Object()) return std::less<const ifaces::cTSObject *>()(a.Object(), b.Object());
    return PositionLess()(a.Position(), b.Position());
}

// 0x7f0600: the original makes a code-only report of each side and compares their EffectiveCode, which for a report of
// kind 0 is the code itself.
bool CodeGreater::operator()(int32_t a, int32_t b) const
{
    return b < a;
}

// 0x7f0720
void SnapState::Add(const SnapErrorReport &report)
{
    mReports.insert(report);
    mByCode[report.Code()] = report;
    mByPosition[report.Position()] = report;
    if (report.Object()) {
        const ObjectRef key(report.Object());
        mByObject[key] = report;
    }
}

// 0x7f0ad0
void SnapState::Reset()
{
    mByCode.clear();
    mByPosition.clear();
    mByObject.clear();
    mReports.clear();
}

// 0x7f0b60
bool SnapState::FindPosition(int32_t code, Vec3 *position) const
{
    for (const SnapErrorReport &report : mReports) {
        if (report.Code() != code) continue;
        if (position) *position = report.Position();
        return true;
    }
    return false;
}

namespace {

// A tree node of the given size, as the allocator sees it (the library's _Tree_node: three links, colour, nil flag,
// then the value).
template <size_t Size> struct NodeBytes {
    uint8_t bytes[Size];
};

// ORIGINAL-BUG (0x2e5870 / 0x7f0da0 / 0x7f0d00): the original multiplies count * Size without overflow check before
// calling the allocator service; valid tree allocations always pass count == 1.
template <size_t Size> void *AllocateNodes(uint32_t count)
{
    return GZServiceAllocator<NodeBytes<Size>>().allocate(count);
}

} // namespace

// 0x2e5870
void *__fastcall SnapNodeAllocatorAdapters::Allocate28(void * /*allocator*/, void *, uint32_t count, const void * /*hint*/)
{
    return AllocateNodes<0x28>(count);
}

// 0x7f0da0
void *__fastcall SnapNodeAllocatorAdapters::Allocate2C(void * /*allocator*/, void *, uint32_t count, const void * /*hint*/)
{
    return AllocateNodes<0x2c>(count);
}

// 0x7f0d00
void *__fastcall SnapNodeAllocatorAdapters::Allocate34(void * /*allocator*/, void *, uint32_t count, const void * /*hint*/)
{
    return AllocateNodes<0x34>(count);
}

// noinline: caller differential tests stand in on these entry points
__declspec(noinline) SnapState *__fastcall SnapStateAdapters::Construct(void *memory, void *)
{
    return new (memory) SnapState;
}

__declspec(noinline) void __fastcall SnapStateAdapters::Destruct(SnapState *state, void *)
{
    state->~SnapState();
}

SnapErrorReport *__fastcall SnapErrorReportAdapters::Construct(void *memory, void *)
{
    return new (memory) SnapErrorReport;
}

SnapErrorReport *__fastcall SnapErrorReportAdapters::ConstructCode(void *memory, void *, int32_t code)
{
    return new (memory) SnapErrorReport(code);
}

SnapErrorReport *__fastcall SnapErrorReportAdapters::ConstructAt(void *memory, void *, int32_t code, const Vec3 *position)
{
    return new (memory) SnapErrorReport(code, *position);
}

SnapErrorReport *__fastcall SnapErrorReportAdapters::ConstructOnGround(void *memory, void *, int32_t code,
                                                                       const Vec3 *position)
{
    return new (memory) SnapErrorReport(code, kOnGround, *position);
}

SnapErrorReport *__fastcall SnapErrorReportAdapters::ConstructOnGroundAbout(void *memory, void *, int32_t code,
                                                                            const Vec3 *position,
                                                                            ifaces::cTSObject *object, uint32_t kind)
{
    return new (memory) SnapErrorReport(code, kOnGround, *position, object, kind);
}

SnapErrorReport *__fastcall SnapErrorReportAdapters::ConstructOnGroundOfTile(void *memory, void *, int32_t code,
                                                                            const nTSWorld::WorldTile *tile)
{
    return new (memory) SnapErrorReport(code, kOnGround, *tile);
}

SnapErrorReport *__fastcall SnapErrorReportAdapters::ConstructOnGroundOfQuadrant(void *memory, void *, int32_t code,
                                                                                const worldmath::TileQuadrant *quadrant)
{
    return new (memory) SnapErrorReport(code, kOnGround, *quadrant);
}

SnapErrorReport *__fastcall SnapErrorReportAdapters::ConstructOnGroundOfBox(void *memory, void *, int32_t code,
                                                                            const BoundBox *box)
{
    return new (memory) SnapErrorReport(code, kOnGround, *box);
}

SnapErrorReport *__fastcall SnapErrorReportAdapters::ConstructAbout(void *memory, void *, int32_t code,
                                                                    ifaces::cTSObject *object, uint32_t kind)
{
    return new (memory) SnapErrorReport(code, object, kind);
}

} // namespace ObjectPlacement
