#pragma once
// Neighbourhood road occupants (neighbourhood campaign, lane 261216f): cTSNHoodRoadOccupant (0x98 bytes, 2-face MI:
// cTSNHoodOccupant at +0x00, cITSNHoodRoadOccupant at +0x28; vtables 0xdd478c / 0xdd47d8) and
// cTSNHoodRoadOccupantWithModel (0xc4 bytes, 3-face MI: cTSNHoodRoadOccupant at +0x00/+0x28,
// cITSNHoodRoadOccupantWithModel at +0x98; vtables 0xdd4848 / 0xdd4894 / 0xdd4904). RVAs 1.18.0.187.
//
// Standalone shape (docs/standalone-shape.md): real C++ classes deriving from their RTTI interfaces in order, with
// compiler-emitted vtables. cTSNHoodOccupantManager::CreateRoadOccupant / CreateModelRoadOccupant construct our C++
// classes directly, so no live original code creates either class with game vtables (all own >=5B bodies and adjustor
// thunks are in effect through callers and trapped).
#include "compgeom/CompGeom.h"
#include "gz/cIGZUnknown.h"
#include "misc/Quaternion.h"
#include "rz/GameAllocator.h"
#include "ts/cTSNHoodOccupant.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cIGZString;

namespace ifaces {
class cIGZIStream;
class cIGZOStream;
} // namespace ifaces

// One corner of a road quad (0x14 bytes: 3D world position + 2D texture coordinates).
struct cTSNHoodRoadCorner {
    nGZCompGeom::Vec3 mPosition = {0.0f, 0.0f, 0.0f}; // +0x00
    nGZCompGeom::Vec2 mUV = {0.0f, 0.0f};             // +0x0c
};
static_assert(sizeof(cTSNHoodRoadCorner) == 0x14, "cTSNHoodRoadCorner size");
static_assert(offsetof(cTSNHoodRoadCorner, mPosition) == 0x00);
static_assert(offsetof(cTSNHoodRoadCorner, mUV) == 0x0c);

// One extra mesh triangle attached to a road occupant (0x40 bytes: type word, 3 vertex positions, 3 vertex UVs).
struct cTSNHoodRoadTriangle {
    uint32_t mType = 0;                 // +0x00
    nGZCompGeom::Vec3 mPositions[3]{};  // +0x04
    nGZCompGeom::Vec2 mUVs[3]{};        // +0x28
};
static_assert(sizeof(cTSNHoodRoadTriangle) == 0x40, "cTSNHoodRoadTriangle size");
static_assert(offsetof(cTSNHoodRoadTriangle, mType) == 0x00);
static_assert(offsetof(cTSNHoodRoadTriangle, mPositions) == 0x04);
static_assert(offsetof(cTSNHoodRoadTriangle, mUVs) == 0x28);

// Tile-grid corner coordinate (8 bytes) used by GetConnectedTileCorners (0x559950) and grown via the allocator service.
struct cTSNHoodRoadTileCoord {
    int32_t mX = 0; // +0x00
    int32_t mY = 0; // +0x04
};
static_assert(sizeof(cTSNHoodRoadTileCoord) == 8, "cTSNHoodRoadTileCoord size");

using cTSNHoodRoadTileCoordVector = std::vector<cTSNHoodRoadTileCoord, GZServiceAllocator<cTSNHoodRoadTileCoord>>;
static_assert(sizeof(cTSNHoodRoadTileCoordVector) == 12, "cTSNHoodRoadTileCoordVector size");

// Secondary interface of cTSNHoodRoadOccupant (+0x28, interface id 0xabd4c3f4, 27 slots).
class cITSNHoodRoadOccupant : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xabd4c3f4;

    virtual cITSNHoodOccupant *AsOccupant() = 0;                                                                   // slot 3 (0x558d80)
    virtual void SetQuad(const cTSNHoodRoadCorner *corners) = 0;                                                   // slot 4 (0x55a730)
    virtual void GetQuad(cTSNHoodRoadCorner *outCorners) = 0;                                                      // slot 5 (0x5598e0)
    virtual void SetRoadType(uint32_t type) = 0;                                                                   // slot 6 (folded 0x55a5e0)
    virtual uint32_t GetRoadType() = 0;                                                                            // slot 7 (folded 0x16e970)
    // UNKNOWN: +0x80 word stored by cSC4Importer from its tile record's +0x64 word; set/read by 0x1fc130/0x1dff70 and persisted by 0x55a940/0x55a250.
    virtual void SetUnidentified80(uint32_t value) = 0;                                                            // slot 8 (folded 0x1fc130)
    virtual uint32_t GetUnidentified80() = 0;                                                                      // slot 9 (folded 0x1dff70)
    virtual void SetOrientation(uint8_t rotation, bool flipped) = 0;                                               // slot 10 (0x55a7a0)
    virtual void GetOrientation(uint8_t *outRotation, bool *outFlipped) = 0;                                       // slot 11 (0x559930); writes rotation/flipped out-params (eax-ignored: scratch pointer left in eax)
    // UNKNOWN: bit 0 of +0x85 byte; cSC4Importer sets it true on every road piece it places, set/read by 0x55a560/0x558d70, persisted by 0x55a940/0x55a250.
    virtual void SetUnidentifiedFlag(bool set) = 0;                                                                // slot 12 (0x55a560)
    virtual bool GetUnidentifiedFlag() = 0;                                                                        // slot 13 (0x558d70)
    virtual void AddTriangle(const cTSNHoodRoadTriangle *tri) = 0;                                                 // slot 14 (0x558d10)
    virtual uint32_t GetTriangleCount() = 0;                                                                       // slot 15 (0x559d60)
    virtual bool GetTriangle(uint32_t index, cTSNHoodRoadTriangle *outTri) = 0;                                    // slot 16 (0x559340)
    virtual void SetConnectionMask(uint8_t mask) = 0;                                                              // slot 17 (0x55a580)
    virtual bool HasRoadConnection(uint32_t side) = 0;                                                             // slot 18 (0x559d40)
    virtual bool IsIntersection() = 0;                                                                             // slot 19 (0x559cf0)
    virtual void SnapToTerrain() = 0;                                                                              // slot 20 (0x5592c0)
    virtual bool Write(ifaces::cIGZOStream *stream) = 0;                                                           // slot 21 (thunk 0x55aa3a -> 0x55a940)
    virtual bool Read(ifaces::cIGZIStream *stream, uint32_t subVersion) = 0;                                       // slot 22 (0x55a250)
    virtual void SetGroupMark(uint8_t mark) = 0;                                                                   // slot 23 (0x55a7c0)
    virtual void IncrementGroupMark() = 0;                                                                         // slot 24 (0x559c80)
    virtual uint8_t GetGroupMark() = 0;                                                                            // slot 25 (folded 0x3736c0)
    virtual void GetConnectedTileCorners(const cTSNHoodRoadTileCoord *tile, cTSNHoodRoadTileCoordVector *out) = 0; // slot 26 (0x559950)
};

// Tertiary interface of cTSNHoodRoadOccupantWithModel (+0x98, interface id 0x6bd4d6ce, 11 slots).
class cITSNHoodRoadOccupantWithModel : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x6bd4d6ce;

    virtual cITSNHoodRoadOccupant *AsRoadOccupant() = 0;                     // slot 3 (0x558d90)
    virtual void SetModelPosition(const float *pos) = 0;                     // slot 4 (0x55a710)
    virtual void GetModelPosition(float *outPos) = 0;                        // slot 5 (folded 0x5598c0)
    virtual void GetModelName(cIGZString *outName) = 0;                      // slot 6 (0x559810)
    virtual void SetModelRotation(const float *quat) = 0;                    // slot 7 (folded 0x1f0e70)
    virtual void GetModelRotation(float *outQuat) = 0;                       // slot 8 (folded 0x147790); writes 4-float quaternion out-param (eax-ignored: scratch pointer left in eax)
    virtual bool Write(ifaces::cIGZOStream *stream) = 0;                     // slot 9 (thunk 0x55aaa0 -> 0x55aa50)
    virtual bool Read(ifaces::cIGZIStream *stream, uint32_t subVersion) = 0; // slot 10 (thunk 0x55a522 -> 0x55a480)
};

// Neighbourhood road occupant (0x98 bytes, game vtables 0xdd478c +0x00 / 0xdd47d8 +0x28).
class cTSNHoodRoadOccupant : public cTSNHoodOccupant, public cITSNHoodRoadOccupant {
public:
    static constexpr uint32_t kVTable = 0xdd478c;
    static constexpr uint32_t kFaceVTable = 0xdd47d8;
    static constexpr uint8_t kOccupantType = 2;
    static constexpr uint32_t kLayer = 1;
    // Stream format versions: v1 used 8-unit tiles (rescaled x1.25 on read); v2 used 10-unit tiles with inline
    // mPosition; v3 delegates base fields (including mPosition) to cTSNHoodOccupant::Write/Read and prefixes its own
    // version byte.
    static constexpr uint8_t kRoadVersion = 3;

    cTSNHoodRoadOccupant();            // 0x558990
    ~cTSNHoodRoadOccupant() override;  // 0x558af0 (non-deleting), 0x558ca0 (deleting, slot 14)

    // cIGZUnknown / cITSNHoodOccupant (+0x00)
    bool QueryInterface(uint32_t riid, void **out) override;                     // slot 0, 0x559e60 (thunk 0x559ea9)
    uint32_t AddRef() override { return cTSNHoodOccupant::AddRef(); }            // slot 1, folded 0x146a40
    uint32_t Release() override { return cTSNHoodOccupant::Release(); }          // slot 2, 0x55a530
    uint8_t GetOccupantType() override { return kOccupantType; }                 // slot 3, folded 0x559c60
    uint32_t GetLayer() override { return kLayer; }                              // slot 4, folded 0x15e510
    bool Write(ifaces::cIGZOStream *stream) override;                            // slot 15 / +0x28 slot 21, 0x55a940 (thunk 0x55aa3a)
    void ComputeBounds(float *outMin, float *outMax) override;                   // slot 17, 0x558e50

    // cITSNHoodRoadOccupant (+0x28)
    cITSNHoodOccupant *AsOccupant() override { return static_cast<cTSNHoodOccupant *>(this); } // slot 3, folded 0x558d80
    void SetQuad(const cTSNHoodRoadCorner *corners) override;                                  // slot 4, 0x55a730
    void GetQuad(cTSNHoodRoadCorner *outCorners) override;                                     // slot 5, 0x5598e0
    void SetRoadType(uint32_t type) override { mRoadType = type; }                             // slot 6, folded 0x55a5e0
    uint32_t GetRoadType() override { return mRoadType; }                                      // slot 7, folded 0x16e970
    void SetUnidentified80(uint32_t value) override { mUnidentified80 = value; }               // slot 8, folded 0x1fc130
    uint32_t GetUnidentified80() override { return mUnidentified80; }                          // slot 9, folded 0x1dff70
    void SetOrientation(uint8_t rotation, bool flipped) override;                              // slot 10, 0x55a7a0
    void GetOrientation(uint8_t *outRotation, bool *outFlipped) override;                      // slot 11, 0x559930
    void SetUnidentifiedFlag(bool set) override;                                               // slot 12, 0x55a560
    bool GetUnidentifiedFlag() override { return (mUnidentifiedFlags & 1u) != 0; }             // slot 13, 0x558d70
    void AddTriangle(const cTSNHoodRoadTriangle *tri) override;                                // slot 14, 0x558d10
    uint32_t GetTriangleCount() override { return static_cast<uint32_t>(mTriangles.size()); }  // slot 15, 0x559d60
    bool GetTriangle(uint32_t index, cTSNHoodRoadTriangle *outTri) override;                   // slot 16, 0x559340
    void SetConnectionMask(uint8_t mask) override { mConnectionMask = mask; }                  // slot 17, 0x55a580
    bool HasRoadConnection(uint32_t side) override;                                            // slot 18, 0x559d40
    bool IsIntersection() override;                                                            // slot 19, 0x559cf0
    void SnapToTerrain() override;                                                             // slot 20, 0x5592c0
    bool Read(ifaces::cIGZIStream *stream, uint32_t subVersion) override;                      // slot 22, 0x55a250
    void SetGroupMark(uint8_t mark) override { mGroupMark = mark; }                            // slot 23, 0x55a7c0
    void IncrementGroupMark() override { ++mGroupMark; }                                       // slot 24, 0x559c80
    uint8_t GetGroupMark() override { return mGroupMark; }                                     // slot 25, folded 0x3736c0
    void GetConnectedTileCorners(const cTSNHoodRoadTileCoord *tile, cTSNHoodRoadTileCoordVector *out) override; // slot 26, 0x559950

    using cTSNHoodOccupant::Read;

    // Deviation: 0x558990 leaves mCorners (+0x2c..+0x7b), mRoadType (+0x7c), mUnidentified80 (+0x80),
    // mOrientation (+0x84), and mConnectionMask (+0x86) uninitialised; our constructor zero-initialises them.
    cTSNHoodRoadCorner mCorners[4]{};            // +0x2c
    uint32_t mRoadType = 0;                      // +0x7c
    // UNKNOWN: +0x80 word; set/read by 0x1fc130/0x1dff70 (cSC4Importer tile +0x64) and persisted by 0x55a940/0x55a250.
    uint32_t mUnidentified80 = 0;                // +0x80
    uint8_t mOrientation = 0;                    // +0x84 (low 7 bits = rotation, bit 7 = flipped)
    // UNKNOWN: +0x85 byte; bit 0 set/queried by slots 12/13 (cSC4Importer sets true), whole byte persisted in Write/Read.
    uint8_t mUnidentifiedFlags = 0;              // +0x85
    uint8_t mConnectionMask = 0;                 // +0x86 (4-bit neighbour connection bitmask, sides 0..3)
    std::vector<cTSNHoodRoadTriangle> mTriangles; // +0x88
    uint8_t mGroupMark = 0;                      // +0x94
};

static_assert(sizeof(cTSNHoodRoadOccupant) == 0x98, "cTSNHoodRoadOccupant size");
static_assert(offsetof(cTSNHoodRoadOccupant, mCorners) == 0x2c);
static_assert(offsetof(cTSNHoodRoadOccupant, mRoadType) == 0x7c);
static_assert(offsetof(cTSNHoodRoadOccupant, mUnidentified80) == 0x80);
static_assert(offsetof(cTSNHoodRoadOccupant, mOrientation) == 0x84);
static_assert(offsetof(cTSNHoodRoadOccupant, mUnidentifiedFlags) == 0x85);
static_assert(offsetof(cTSNHoodRoadOccupant, mConnectionMask) == 0x86);
static_assert(offsetof(cTSNHoodRoadOccupant, mTriangles) == 0x88);
static_assert(offsetof(cTSNHoodRoadOccupant, mGroupMark) == 0x94);

// Neighbourhood road occupant with an attached 3D model (bridges, etc.; 0xc4 bytes, game vtables 0xdd4848 +0x00 /
// 0xdd4894 +0x28 / 0xdd4904 +0x98).
class cTSNHoodRoadOccupantWithModel : public cTSNHoodRoadOccupant, public cITSNHoodRoadOccupantWithModel {
public:
    static constexpr uint32_t kVTable = 0xdd4848;
    static constexpr uint32_t kRoadFaceVTable = 0xdd4894;
    static constexpr uint32_t kModelFaceVTable = 0xdd4904;
    static constexpr uint8_t kOccupantType = 4;
    static constexpr uint32_t kLayer = 2;
    // Stream format versions: v1 rescaled mModelPosition/mUnidentifiedB8 XY by 1.25; v2 stored 10-unit coordinates;
    // v3 prefixes its own version byte after cTSNHoodRoadOccupant's payload.
    static constexpr uint8_t kModelRoadVersion = 3;

    cTSNHoodRoadOccupantWithModel();            // 0x558a10
    ~cTSNHoodRoadOccupantWithModel() override;  // 0x558cd0 (deleting, slot 14)

    // cIGZUnknown / cITSNHoodOccupant (+0x00)
    bool QueryInterface(uint32_t riid, void **out) override;                     // slot 0, 0x559ec0 (thunks 0x559f33, 0x559f3b)
    uint32_t AddRef() override { return cTSNHoodOccupant::AddRef(); }            // slot 1, folded 0x146a40
    uint32_t Release() override { return cTSNHoodOccupant::Release(); }          // slot 2, 0x55a530
    uint8_t GetOccupantType() override { return kOccupantType; }                 // slot 3, 0x559c70
    uint32_t GetLayer() override { return kLayer; }                              // slot 4, folded 0x15e570 (differs from base's 1)
    bool Write(ifaces::cIGZOStream *stream) override;                            // slot 15 / +0x28 slot 21 / +0x98 slot 9, 0x55aa50 (thunks 0x55aa98, 0x55aaa0)

    // cITSNHoodRoadOccupant (+0x28) / cITSNHoodRoadOccupantWithModel (+0x98)
    bool Read(ifaces::cIGZIStream *stream, uint32_t subVersion) override;        // +0x28 slot 22 / +0x98 slot 10, 0x55a480 (thunk 0x55a522)

    // cITSNHoodRoadOccupantWithModel (+0x98)
    cITSNHoodRoadOccupant *AsRoadOccupant() override { return static_cast<cITSNHoodRoadOccupant *>(this); } // slot 3, 0x558d90
    void SetModelPosition(const float *pos) override;                                                        // slot 4, 0x55a710
    void GetModelPosition(float *outPos) override;                                                           // slot 5, folded 0x5598c0
    void GetModelName(cIGZString *outName) override;                                                         // slot 6, 0x559810
    void SetModelRotation(const float *quat) override;                                                       // slot 7, folded 0x1f0e70
    void GetModelRotation(float *outQuat) override;                                                          // slot 8, folded 0x147790

    using cTSNHoodOccupant::Read;

    // Deviation: 0x558a10 leaves mModelPosition (+0x9c) and mUnidentifiedB8 (+0xb8) uninitialised; our constructor
    // zero-initialises them.
    nGZCompGeom::Vec3 mModelPosition = {0.0f, 0.0f, 0.0f};      // +0x9c
    math::Quaternion mModelRotation = {0.0f, 0.0f, 0.0f, 1.0f}; // +0xa8
    // UNKNOWN: +0xb8 Vec3; persisted in Write (0x55aa50) and Read (0x55a480), where XY are rescaled by 1.25 for
    // version < 2 (like a world position/offset), but no slot on cITSNHoodRoadOccupantWithModel reads or writes it.
    nGZCompGeom::Vec3 mUnidentifiedB8 = {0.0f, 0.0f, 0.0f};     // +0xb8
};

static_assert(sizeof(cTSNHoodRoadOccupantWithModel) == 0xc4, "cTSNHoodRoadOccupantWithModel size");
static_assert(offsetof(cTSNHoodRoadOccupantWithModel, mModelPosition) == 0x9c);
static_assert(offsetof(cTSNHoodRoadOccupantWithModel, mModelRotation) == 0xa8);
static_assert(offsetof(cTSNHoodRoadOccupantWithModel, mUnidentifiedB8) == 0xb8);
