#pragma once
// The placement validator's findings (lane 261213zn; band 0x7efe60-0x7f0e40 of the world module,
// docs/subsystems/world-lot.md): a SnapErrorReport is one reason a placement fails (a code, where, which object, and a
// kind), and a SnapState collects them under four orders at once (all reports; one per code, the highest code first; one
// per position; one per object), so the caller can ask for the worst one, the one at a spot, or the one about an object.
// ValidateMultiTile 0x7e84b0 and ValidateSingle 0x7e8d10 (src/world/ObjectPlacement.cpp) fill one.
//
// The containers are the game's own std::set / std::map (the library the image was built with is the one we build with:
// the same red-black tree, node layout and comparator calls), over GZServiceAllocator. Their library code (insert,
// operator[], _Erase, the tree destructors) is never ours.
//
// simantics' SnapErrorReport and SnapStateReports (src/simantics/SnapReport.h) and the local views in
// src/sg/LocomotableSegments.cpp, src/simantics/PrimT71.cpp and PrimX2E.cpp are layout views of these two types; folding
// them in is left to a later lane (notes/feedback/261213zn.md).
#include <cstddef>
#include <cstdint>
#include <map>
#include <set>

#include "compgeom/CompGeom.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cTSObject.h"
#include "rz/GameAllocator.h"

namespace nTSWorld {
struct WorldTile;
}
namespace worldmath {
struct TileQuadrant;
}

namespace ObjectPlacement {

using nGZCompGeom::BoundBox;
using nGZCompGeom::Vec3;
using ObjectRef = cRZAutoRefCount<ifaces::cTSObject>;

// Selects the constructors that put the report's position on the ground (worldmath::WithGroundHeight 0x7dddc0).
struct OnGround {};
inline constexpr OnGround kOnGround{};
// The same for a tile named by its corner (x, y) rather than its centre.
struct OnGroundAtCorner {};
inline constexpr OnGroundAtCorner kOnGroundAtCorner{};

class SnapErrorReport {
public:
    // 0x7f02d0 (__thiscall): code, object and kind zero; the position is left as it is (std::map's operator[] builds
    // its new values with this and assigns over them).
    SnapErrorReport() {}
    // 0x7efe60 (__thiscall, ret 4).
    explicit SnapErrorReport(int32_t code) : mCode(code) {}
    // 0x7efe80 (__thiscall, ret 8): the position as given.
    SnapErrorReport(int32_t code, const Vec3 &position) : mCode(code), mPosition(position) {}
    // 0x7eff40 (__thiscall, ret 8): the position's x and y with the ground height under them.
    SnapErrorReport(int32_t code, OnGround, const Vec3 &position);
    // 0x7effb0 (__thiscall, ret 0x10): as above, about `object` (counted only after the ground height is read).
    SnapErrorReport(int32_t code, OnGround, const Vec3 &position, ifaces::cTSObject *object, uint32_t kind);
    // 0x7f0070 (__thiscall, ret 8): at the centre of the tile (worldmath::TileCentre, the level as it is), on the ground.
    SnapErrorReport(int32_t code, OnGround, const nTSWorld::WorldTile &tile);
    // 0x7efec0 (__thiscall, ret 8): at the centre of one quadrant of a tile (worldmath::QuadrantCentre), on the ground.
    SnapErrorReport(int32_t code, OnGround, const worldmath::TileQuadrant &quadrant);
    // 0x7f00f0 (__thiscall, ret 8): at the tile's corner (worldmath::TileToFloats), on the ground.
    SnapErrorReport(int32_t code, OnGroundAtCorner, const nTSWorld::WorldTile &tile);
    // 0x7f0170 (__thiscall, ret 8): at the middle of the box's x and y, on the ground (the height read at min.z).
    SnapErrorReport(int32_t code, OnGround, const BoundBox &box);
    // 0x7f0220 (__thiscall, ret 0xc): about `object` (may be null), at its placed position (cTSObject::GetPlacedPosition,
    // as it is) when there is one.
    SnapErrorReport(int32_t code, ifaces::cTSObject *object, uint32_t kind);

    SnapErrorReport(const SnapErrorReport &other) = default;
    // 0x7f05a0 (__thiscall, ret 4; returns this): member by member (the object counted).
    SnapErrorReport &operator=(const SnapErrorReport &other);
    ~SnapErrorReport() = default;

    int32_t Code() const { return mCode; }                     // 0x2ecf00 (3 bytes, inlined)
    const Vec3 &Position() const { return mPosition; }         // the image's copy returns it by value (0x18f5f0, shared)
    ifaces::cTSObject *Object() const { return mObject.Get(); } // 0x149cf0 (shared)
    uint32_t GetKind() const { return mKind; }                 // 0x149d00 (shared)

private:
    int32_t mCode = 0;     // +0
    Vec3 mPosition;        // +4
    ObjectRef mObject;     // +0x10
    uint32_t mKind = 0;    // +0x14

    friend struct SnapLayout;
};

// 0x7f0c70 (__cdecl): the code a report sorts and reports under: kind 1 means code 5, kind 2 code 9, any other its code.
int32_t __cdecl EffectiveCode(const SnapErrorReport &report);

// 0x78e05a (__thiscall, ret 0x18): positions by z, then x, then y; z and x count as equal within NearlyEqual's few ulps
// (an ordered comparison: a NaN is never less). The SnapState's and other position maps' comparator.
struct PositionLess {
    bool operator()(Vec3 a, Vec3 b) const;
};

// 0x7f0660 (__thiscall, ret 8): reports by effective code, then object address, then position (PositionLess).
struct ReportLess {
    bool operator()(const SnapErrorReport &a, const SnapErrorReport &b) const;
};

// 0x7f0600 (__thiscall, ret 8): codes, the higher first (so the by-code map starts with the worst finding).
struct CodeGreater {
    bool operator()(int32_t a, int32_t b) const;
};

// Inlined in the by-object map's library code: objects by their 16-bit id (cTSObject slot 47), signed.
struct ObjectIdLess {
    bool operator()(const ObjectRef &a, const ObjectRef &b) const
    {
        const int16_t right = static_cast<int16_t>(b->GetObjectId()); // the original asks the right-hand object first
        const int16_t left = static_cast<int16_t>(a->GetObjectId());
        return left < right;
    }
};

class SnapState {
public:
    template <class T> using Allocator = GZServiceAllocator<T>;
    using ReportSet = std::set<SnapErrorReport, ReportLess, Allocator<SnapErrorReport>>;
    using ByCode = std::map<int32_t, SnapErrorReport, CodeGreater, Allocator<std::pair<const int32_t, SnapErrorReport>>>;
    using ByPosition = std::map<Vec3, SnapErrorReport, PositionLess, Allocator<std::pair<const Vec3, SnapErrorReport>>>;
    using ByObject =
        std::map<ObjectRef, SnapErrorReport, ObjectIdLess, Allocator<std::pair<const ObjectRef, SnapErrorReport>>>;

    // 0x7f0720 (__thiscall, ret 4): files the report under all four orders (the by-object one only when it names an
    // object); a code, position or object seen before keeps its first report in the set and takes the new one in the maps.
    void Add(const SnapErrorReport &report);
    // 0x7f0ad0 (__thiscall): forgets every report (the maps, then the set).
    void Reset();
    // 0x7f0b60 (__thiscall, ret 8): whether a report with `code` (its own code, not the effective one) is filed; the first
    // in the set's order gives its position to `position` when that is not null. Callers read al.
    bool FindPosition(int32_t code, Vec3 *position) const;

    const ReportSet &Reports() const { return mReports; }
    const ByCode &ReportsByCode() const { return mByCode; }
    const ByPosition &ReportsByPosition() const { return mByPosition; }
    const ByObject &ReportsByObject() const { return mByObject; }

private:
    ReportSet mReports;     // +0
    ByCode mByCode;         // +8
    ByPosition mByPosition; // +0x10
    ByObject mByObject;     // +0x18

    friend struct SnapLayout;
};

// The trees' node allocators (GZServiceAllocator<node>::allocate, __thiscall (allocator, count, hint), ret 8): count
// nodes from the cached allocator service's slot 3, no overflow check. 0x2e5870 is shared by every tree of 0x28-byte
// nodes (the report set's among them), 0x7f0da0 by those of 0x2c-byte nodes (by code, by object), 0x7f0d00 the
// by-position map's 0x34-byte nodes.
struct SnapNodeAllocatorAdapters {
    static void *__fastcall Allocate28(void *allocator, void *edx, uint32_t count, const void *hint);
    static void *__fastcall Allocate2C(void *allocator, void *edx, uint32_t count, const void *hint);
    static void *__fastcall Allocate34(void *allocator, void *edx, uint32_t count, const void *hint);
};

// The SnapState constructor and destructor entry points for the hook table: the original constructs and destroys
// SnapState in place (0x7f02f0 / 0x7f04e0).
struct SnapStateAdapters {
    static SnapState *__fastcall Construct(void *memory, void *);
    static void __fastcall Destruct(SnapState *state, void *);
};

// The report constructors' entry points for the hook table: the original constructs reports in place everywhere.
struct SnapErrorReportAdapters {
    static SnapErrorReport *__fastcall Construct(void *memory, void *);
    static SnapErrorReport *__fastcall ConstructCode(void *memory, void *, int32_t code);
    static SnapErrorReport *__fastcall ConstructAt(void *memory, void *, int32_t code, const Vec3 *position);
    static SnapErrorReport *__fastcall ConstructOnGround(void *memory, void *, int32_t code, const Vec3 *position);
    static SnapErrorReport *__fastcall ConstructOnGroundAbout(void *memory, void *, int32_t code, const Vec3 *position,
                                                              ifaces::cTSObject *object, uint32_t kind);
    static SnapErrorReport *__fastcall ConstructOnGroundOfTile(void *memory, void *, int32_t code,
                                                               const nTSWorld::WorldTile *tile);
    static SnapErrorReport *__fastcall ConstructOnGroundOfQuadrant(void *memory, void *, int32_t code,
                                                                   const worldmath::TileQuadrant *quadrant);
    static SnapErrorReport *__fastcall ConstructOnGroundOfBox(void *memory, void *, int32_t code, const BoundBox *box);
    static SnapErrorReport *__fastcall ConstructAbout(void *memory, void *, int32_t code, ifaces::cTSObject *object,
                                                      uint32_t kind);
};

struct SnapLayout {
    static_assert(sizeof(SnapErrorReport) == 0x18);
    static_assert(offsetof(SnapErrorReport, mPosition) == 4);
    static_assert(offsetof(SnapErrorReport, mObject) == 0x10);
    static_assert(offsetof(SnapErrorReport, mKind) == 0x14);
    static_assert(sizeof(SnapState) == 0x20);
    static_assert(offsetof(SnapState, mByCode) == 8);
    static_assert(offsetof(SnapState, mByPosition) == 0x10);
    static_assert(offsetof(SnapState, mByObject) == 0x18);
};

} // namespace ObjectPlacement
