// The diagonal roof types' construction and destruction (lane 261116j, row LT3h2 of docs/subsystems/scenegraph.md):
// cBaseRoofType's constructor, the base diagonal's and its init, the corner order they share with the sun height map,
// and each cDiagonal* type's constructor, destructor and deleting destructor. Declared in src/world/cBaseDiagonalRoof.h
// (cBaseRoofType's in src/world/cBaseRoofType.h).
#include "world/cBaseDiagonalRoof.h"

#include "compgeom/Dot2.h"
#include "game/game.h"
#include "gz/cGZAny.h"
#include "gz/cIGZPropertySet.h" // GZServiceString
#include "rz/RZFrameworkHelpers.h"
#include "rz/Singleton_20ddfb.h"
#include "world/RoofMath.h"

#include <cstring>

namespace nTSWorld {

namespace {

using roof::Magnitude;
using roof::SubS;
using roof::kAxisU;
using roof::kAxisV;

constexpr float kHalf = 0.5f;           // the pitch's and the eaves' default
constexpr float kPagodaEave = 1.5f;     // the curved types' eaves without the settings (both families)
constexpr int32_t kHalfHippedType = 0xe;
constexpr int32_t kTallGableType = 0xb;
constexpr int32_t kGablePagoda = 0x14;
constexpr int32_t kHalfGablePagoda = 0x15;
constexpr int32_t kHippedPagoda = 0x13;

constexpr uint32_t kSettingsClass = 0x0ac1887e;
constexpr uint32_t kSettingsIid = 0x4bb0d269;
constexpr const char *kEaveXName = "diagonalPagodaEaveX"; // the image's 0xe04398
constexpr const char *kEaveYName = "diagonalPagodaEaveY"; // 0xe043ac

// The settings service as the pagoda constructors hold it: released when the holder goes out of scope.
struct HeldService : ScopedRef {
    HeldService() { mObject = nullptr; }
    ~HeldService() { ReleaseObject(); }
};

// The vertex counts of the diagonal base itself (not dispatched).
uint32_t VertexCount(const cBaseDiagonalRoof &type)
{
    return static_cast<uint32_t>(type.cBaseDiagonalRoof::XVertexCount()) *
           static_cast<uint32_t>(type.cBaseDiagonalRoof::YVertexCount());
}

// The two types' flag at +0x2d: the cells along axis0 at least (or fewer than) those along axis1, unsigned.
uint8_t AxisFlag(const cBaseDiagonalRoof &type, bool atLeast)
{
    const uint32_t u = static_cast<uint32_t>(type.mCountU);
    const uint32_t v = static_cast<uint32_t>(type.mCountV);
    return static_cast<uint8_t>(atLeast ? u >= v : u < v);
}

} // namespace

void __cdecl OrderRoofCorners(const float *a, const float *b, float *x0, float *y0, float *x1, float *y1)
{
    const float ax = a[0];
    const float ay = a[1];
    const float bx = b[0];
    const float by = b[1];
    const float dx = Magnitude(SubS(ax, bx));
    const float dy = Magnitude(SubS(ay, by));
    const bool aFirst = dy > dx ? by > ay : bx > ax;
    float *const firstX = aFirst ? x0 : x1;
    float *const firstY = aFirst ? y0 : y1;
    float *const secondX = aFirst ? x1 : x0;
    float *const secondY = aFirst ? y1 : y0;
    *firstX = ax;
    *firstY = a[1];
    *secondX = b[0];
    *secondY = b[1];
}

cBaseRoofType::cBaseRoofType(uint32_t roofId, const tRoofCorner &corner0, const tRoofCorner &corner1, int32_t type,
                             uint8_t hasEaves)
    : mBaseElevation(0.0f)
{
    mRoofId = roofId;
    mX0 = corner0.x;
    mY0 = corner0.y;
    mLevel = corner0.level;
    mX1 = corner1.x;
    mY1 = corner1.y;
    mLevel1 = corner1.level;
    mType = type;
    mHasEaves = hasEaves;
    mRidgeAlongX = 0;
    mPitch = kHalf;
    mEavesX = kHalf;
    mEavesY = kHalf;
    mNoEavesX = static_cast<uint8_t>(SubS(mX1, mX0) >= 0.0f);
    mNoEavesY = static_cast<uint8_t>(SubS(mY1, mY0) >= 0.0f);
}

cBaseDiagonalRoof::cBaseDiagonalRoof(uint32_t roofId, const tRoofCorner &corner0, const tRoofCorner &corner1, int32_t type)
    : cBaseRoofType(roofId, corner0, corner1, type, 1)
{
    mEavesY = kHalf;
    mEavesX = kHalf;
    Init();
    mHeights.resize(VertexCount(*this), 0.0f);
}

cBaseDiagonalRoof::~cBaseDiagonalRoof() = default;

void cBaseDiagonalRoof::Init()
{
    const float c0[2] = {mX0, mY0};
    const float c1[2] = {mX1, mY1};
    float x0, y0, x1, y1;
    OrderRoofCorners(c0, c1, &x0, &y0, &x1, &y1);
    const float d[2] = {SubS(mX1, mX0), SubS(mY1, mY0)};
    const float v = static_cast<float>(nGZCompGeom::Dot2X87(d, kAxisV));
    const float u = static_cast<float>(nGZCompGeom::Dot2X87(d, kAxisU));
    mNoEavesX = static_cast<uint8_t>(u >= 0.0f);
    mNoEavesY = static_cast<uint8_t>(v >= 0.0f);
    SetCorners({x0, y0, mLevel}, {x1, y1, mLevel1});
}

void cBaseRoofType::ReadEaveSettings(ScopedRef &service, const char *xName, const char *yName)
{
    service.mObject = nullptr;
    if (cIGZFrameWork *framework = RZFramework())
        framework->GetSystemService(kSettingsClass, kSettingsIid, &service.mObject);
    gz::AnyFloat32 eaveX(kPagodaEave);
    gz::AnyFloat32 eaveY(kPagodaEave);
    const auto read = [&service](const char *name, gz::AnyFloat32 *value) {
        GZServiceString key(name);
        // The settings property set (class 0x0ac1887e) reads a float by name.
        static_cast<cIGZPropertySetString *>(service.mObject)->GetPropertyValue(&key, value);
    };
    if (service.mObject) {
        read(xName, &eaveX);
        read(yName, &eaveY);
    }
    mEavesX = eaveX.mValue;
    mEavesY = eaveY.mValue;
}

void cBaseRoofType::ReadEaveSettings(const char *xName, const char *yName)
{
    HeldService service;
    ReadEaveSettings(service, xName, yName);
}

void cBaseDiagonalRoof::ReadPagodaEaves()
{
    HeldService service; // released after the grid is laid out again
    ReadEaveSettings(service, kEaveXName, kEaveYName);
    Init();
    mHeights.resize(VertexCount(*this), 0.0f);
}

// The types' constructors and destructors.

cDiagonalGableRoofType::cDiagonalGableRoofType(uint32_t roofId, const tRoofCorner &corner0, const tRoofCorner &corner1, int32_t type)
    : cBaseDiagonalRoof(roofId, corner0, corner1, type)
{
    mRidgeAlongX = AxisFlag(*this, true);
    if (type == kGablePagoda) ReadPagodaEaves();
}

cDiagonalGableRoofType::~cDiagonalGableRoofType() = default;

cDiagonalHalfGableRoofType::cDiagonalHalfGableRoofType(uint32_t roofId, const tRoofCorner &corner0, const tRoofCorner &corner1, int32_t type)
    : cBaseDiagonalRoof(roofId, corner0, corner1, type)
{
    mRidgeAlongX = AxisFlag(*this, true);
    if (type == kHalfGablePagoda) ReadPagodaEaves();
}

cDiagonalHalfGableRoofType::~cDiagonalHalfGableRoofType() = default;

cDiagonalHalfHippedRoofType::cDiagonalHalfHippedRoofType(uint32_t roofId, const tRoofCorner &corner0, const tRoofCorner &corner1)
    : cBaseDiagonalRoof(roofId, corner0, corner1, kHalfHippedType)
{
    mRidgeAlongX = AxisFlag(*this, false);
}

cDiagonalHalfHippedRoofType::~cDiagonalHalfHippedRoofType() = default;

cDiagonalHippedRoofType::cDiagonalHippedRoofType(uint32_t roofId, const tRoofCorner &corner0, const tRoofCorner &corner1, int32_t type)
    : cBaseDiagonalRoof(roofId, corner0, corner1, type)
{
    mRidgeAlongX = AxisFlag(*this, true);
    if (type == kHippedPagoda) ReadPagodaEaves();
}

cDiagonalHippedRoofType::~cDiagonalHippedRoofType() = default;

cDiagonalTallGableRoofType::cDiagonalTallGableRoofType(uint32_t roofId, const tRoofCorner &corner0, const tRoofCorner &corner1)
    : cBaseDiagonalRoof(roofId, corner0, corner1, kTallGableType)
{
    mRidgeAlongX = AxisFlag(*this, false);
}

cDiagonalTallGableRoofType::~cDiagonalTallGableRoofType() = default;

} // namespace nTSWorld
