// The lot imposter's pagoda roof shells, plain and diagonal (src/sg/RoofImposterMesh.h): six rings of four points from
// the eaves to the top, at the heights of a Bezier curve shaped by the settings' "pagodaSlopeControlX" / "Y", and a
// band of faces between each pair of rings.
#include "sg/RoofImposterMeshParts.h"

#include "game/game.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cGZAny.h"
#include "gz/cIGZPropertySet.h" // GZServiceString
#include "ifaces/tRoofObject.h"
#include "rz/Singleton_20ddfb.h"

namespace nTSSG {
namespace ImposterRoof {

using namespace detail;

namespace {

using nTSWorld::roof::FromUnsigned;

constexpr uint32_t kSettingsClass = 0x0ac1887e;
constexpr uint32_t kSettingsIid = 0x4bb0d269; // cIGZPropertySetString
constexpr const char *kSlopeControlXName = "pagodaSlopeControlX"; // the image's 0xdc2000
constexpr const char *kSlopeControlYName = "pagodaSlopeControlY"; // 0xdc2014

constexpr double kHalfD = 0.5;              // 0xda1870
constexpr double kOneD = 1.0;               // 0xda1878
constexpr double kPagodaLiftD = 0.8;        // 0xdb2978
constexpr float kPagodaLift = 0.8f;         // 0xdb13e8
constexpr float kPagodaGableZ = -0.8f;      // the gables' curve start (an immediate)
constexpr float kFive = 5.0f;               // 0xda8654
constexpr float kTen = 10.0f;               // 0xda8658
constexpr float kFifth = 0.2f;              // 0xda7160
constexpr float kTenth = 0.1f;              // 0xda74f0
constexpr uint32_t kPagodaRings = 6;        // rings of four points, the eaves to the top
constexpr uint32_t kHalfPagodaSamples = 11; // the half gables' heights: both ends of each ring's slope
constexpr uint32_t kCurvePoints = 6;        // the curve: start, control point, end, (x, z) each
// The four sides of a band between two rings (0xdc1fc0): the upper ring's two corners, then the lower ring's, for the
// side on each ring edge 3-0, 0-1, 1-2 and 2-3, offset by the band's lower ring's first point.
constexpr uint32_t kPagodaSides[4][4] = {{4, 7, 3, 0}, {5, 4, 0, 1}, {6, 5, 1, 2}, {7, 6, 2, 3}};

// The pagoda settings (the settings property set's "pagodaSlopeControlX" / "Y", 1 when it has none): the curve's
// control point as fractions of its run and rise. The settings are held to the writer's end (or a throw), as the original
// keeps them.
class PagodaSlopes {
public:
    PagodaSlopes()
    {
        // The reference is held (released on a throw) only once GetSystemService has returned.
        // ORIGINAL-BUG: a throw from GetSystemService after it has stored the reference leaks it.
        void *settings = nullptr;
        if (cIGZFrameWork *framework = RZFramework())
            framework->GetSystemService(kSettingsClass, kSettingsIid, &settings);
        mService.mObject = settings;
        gz::AnyFloat32 x(1.0f);
        gz::AnyFloat32 y(1.0f);
        if (mService.mObject) {
            Read(kSlopeControlXName, &x);
            Read(kSlopeControlYName, &y);
        }
        mX = x.mValue;
        mY = y.mValue;
    }
    PagodaSlopes(const PagodaSlopes &) = delete;
    PagodaSlopes &operator=(const PagodaSlopes &) = delete;
    float X() const { return mX; }
    float Y() const { return mY; }

private:
    void Read(const char *name, gz::AnyFloat32 *value)
    {
        GZServiceString key(name);
        static_cast<cIGZPropertySetString *>(mService.mObject)->GetPropertyValue(&key, value);
    }

    // The reference, released when the writer ends or a call throws (GetSystemService's or a read's included).
    struct Held : ScopedRef {
        Held() : ScopedRef{nullptr} {}
        ~Held() { ReleaseObject(); }
        Held(const Held &) = delete;
        Held &operator=(const Held &) = delete;
    };

    Held mService;
    float mX = 0.0f, mY = 0.0f;
};

// The pagoda's top: the x87 sum of the drop (st0) and the float rise over `run`, stored as a float.
float PagodaTop(float pitch, float run)
{
    return static_cast<float>(nTSWorld::RoofEavesDrop(pitch) + static_cast<double>(MulS(AddS(pitch, pitch), run)));
}

// i steps of `step`.
float Steps(uint32_t i, float step) { return MulS(FromUnsigned(i), step); }

// The curve's heights at `count` steps of `step` from its start.
void SampleCurve(float *heights, const float *curve, uint32_t count, float step)
{
    for (uint32_t i = 0; i < count; ++i) {
        float point[2];
        heights[i] = nTSWorld::RoofBezierPoint(point, curve, Steps(i, step))[1];
    }
}

// A ring on the footprint, in from its sides by ox along x and oy along y: (min, min), (max, min), (max, max), (min,
// max), at heights z.
void AddFootprintRing(cIIndexedMeshBuilder *mesh, const Footprint &f, float ox, float oy, const float (&z)[4])
{
    const float lowX = AddS(ox, f.minX), lowY = AddS(oy, f.minY), highX = SubS(f.maxX, ox), highY = SubS(f.maxY, oy);
    AddPoint(mesh, lowX, lowY, z[0]);
    AddPoint(mesh, highX, lowY, z[1]);
    AddPoint(mesh, highX, highY, z[2]);
    AddPoint(mesh, lowX, highY, z[3]);
}

// A ring on the diamond, its corners 1, 2, 3, 0 moved in by `a` along x and `b` along y, each in the direction its
// sides close in (which depends on the ridge's axis), at heights z.
void AddDiamondRing(cIIndexedMeshBuilder *mesh, const float (&c)[4][2], bool acrossAxis1, float a, float b,
                    const float (&z)[4])
{
    if (acrossAxis1) {
        AddPoint(mesh, SubS(c[1][0], a), AddS(b, c[1][1]), z[0]);
        AddPoint(mesh, SubS(c[2][0], a), AddS(b, c[2][1]), z[1]);
        AddPoint(mesh, AddS(a, c[3][0]), SubS(c[3][1], b), z[2]);
        AddPoint(mesh, AddS(a, c[0][0]), SubS(c[0][1], b), z[3]);
    } else {
        AddPoint(mesh, AddS(a, c[1][0]), AddS(b, c[1][1]), z[0]);
        AddPoint(mesh, SubS(c[2][0], a), SubS(c[2][1], b), z[1]);
        AddPoint(mesh, SubS(c[3][0], a), SubS(c[3][1], b), z[2]);
        AddPoint(mesh, AddS(a, c[0][0]), AddS(b, c[0][1]), z[3]);
    }
}

// The four slopes' normals: -x, +x, -y, +y.
void AddPagodaNormals(cIIndexedMeshBuilder *mesh)
{
    AddNormal(mesh, -kSlope, 0.0f, kSlope);
    AddNormal(mesh, kSlope, 0.0f, kSlope);
    AddNormal(mesh, 0.0f, -kSlope, kSlope);
    AddNormal(mesh, 0.0f, kSlope, kSlope);
}

// The bands between the rings, from the one on ring `firstBand` up: on each, the sides from row `firstSide` of
// kPagodaSides every `sideStep` rows, `sides` of them, each with normal `side` (ownNormals) or 0.
void AddPagodaBands(cIIndexedMeshBuilder *mesh, uint32_t firstBand, uint32_t firstSide, uint32_t sideStep, uint32_t sides,
                    bool ownNormals)
{
    for (uint32_t base = 4 * firstBand; base < 4 * (kPagodaRings - 1); base += 4) {
        for (uint32_t side = 0; side < sides; ++side) {
            const uint32_t(&row)[4] = kPagodaSides[firstSide + side * sideStep];
            AddFace(mesh, {row[0] + base, row[1] + base, row[2] + base, row[3] + base}, ownNormals ? side : 0u);
        }
    }
}

// The half gables' heights for ring i: each ring's high side at sample i, its low side at 10 - i, the high side the
// one the flags pick (the axis by +0x25, the end by +0x26 or +0x27), for the ring's points in order.
void HalfPagodaRingHeights(const float *heights, uint32_t i, bool alongY, bool highX, bool highY, float (&z)[4])
{
    const float a = heights[i], b = heights[10 - i];
    if (alongY) {
        z[0] = highY ? a : b, z[1] = z[0];
        z[2] = highY ? b : a, z[3] = z[2];
    } else {
        z[0] = highX ? a : b, z[3] = z[0];
        z[1] = highX ? b : a, z[2] = z[1];
    }
}

} // namespace

// The pagodas' heap buffers (the curve's heights and the curve) are freed at the writer's end only: a throw on the way
// leaks them, as the original's do (no unwind entry covers them).

void __cdecl DrawPagodaHipped(const tRoofObject *roof, cIIndexedMeshBuilder *mesh)
{
    const Footprint f(roof);
    const float halfRun = MulS(roof->mRidgeAlongX ? SubS(f.maxY, f.minY) : SubS(f.maxX, f.minX), kHalf);
    const float top = PagodaTop(PitchOf(roof), halfRun);
    const PagodaSlopes slopes;
    // ORIGINAL-BUG: heights and curve leak when a call below throws.
    float *const heights = new float[kPagodaRings];
    float *const curve = new float[kCurvePoints];
    curve[0] = 0.0f, curve[1] = kEavesZ;
    curve[2] = MulS(slopes.X(), halfRun);
    curve[3] = static_cast<float>(static_cast<double>(SubS(top, MulS(slopes.Y(), top))) - kHalfD);
    curve[4] = halfRun, curve[5] = top;
    SampleCurve(heights, curve, kPagodaRings, kFifth);

    // Each ring a fifth of the half run further in on all four sides.
    const float step = halfRun / kFive;
    for (uint32_t i = 0; i < kPagodaRings; ++i) {
        const float in = Steps(i, step);
        AddFootprintRing(mesh, f, in, in, {heights[i], heights[i], heights[i], heights[i]});
    }
    AddPagodaNormals(mesh);
    AddPagodaBands(mesh, 0, 0, 1, 4, true);
    delete[] heights;
    delete[] curve;
}

void __cdecl DrawPagodaGable(const tRoofObject *roof, cIIndexedMeshBuilder *mesh)
{
    const Footprint f(roof);
    const bool ridgeAlongX = roof->mRidgeAlongX != 0;
    const float extent = ridgeAlongX ? SubS(f.maxY, f.minY) : SubS(f.maxX, f.minX);
    const float halfRun = static_cast<float>(static_cast<double>(extent) * kHalfD);
    const float top = PagodaTop(PitchOf(roof), halfRun);
    const PagodaSlopes slopes;
    // ORIGINAL-BUG: heights and curve leak when a call below throws.
    float *const heights = new float[kPagodaRings];
    float *const curve = new float[kCurvePoints];
    const double rise = static_cast<double>(top) - kPagodaLiftD;
    curve[0] = 0.0f, curve[1] = kPagodaGableZ;
    curve[2] = MulS(slopes.X(), halfRun);
    curve[3] = static_cast<float>(rise - static_cast<double>(slopes.Y()) * rise);
    curve[4] = halfRun, curve[5] = static_cast<float>(rise);
    SampleCurve(heights, curve, kPagodaRings, kFifth);

    // Each ring a fifth of the half run further in across the ridge (the other axis's step a zero, still multiplied).
    const float step = halfRun / kFive;
    const float stepX = ridgeAlongX ? 0.0f : step;
    const float stepY = ridgeAlongX ? step : 0.0f;
    for (uint32_t i = 0; i < kPagodaRings; ++i)
        AddFootprintRing(mesh, f, Steps(i, stepX), Steps(i, stepY), {heights[i], heights[i], heights[i], heights[i]});
    AddPagodaNormals(mesh);
    AddPagodaBands(mesh, 0, ridgeAlongX ? 1 : 0, 2, 2, true); // the two long sides
    delete[] heights;
    delete[] curve;
}

void __cdecl DrawPagodaHalfGable(const tRoofObject *roof, cIIndexedMeshBuilder *mesh)
{
    const Footprint f(roof);
    const bool slopeAlongY = roof->mRidgeAlongX != 0;
    const bool highAtMaxX = roof->mNoEavesX != 0;
    const bool highAtMaxY = roof->mNoEavesY != 0;
    const float run = slopeAlongY ? SubS(f.maxY, f.minY) : SubS(f.maxX, f.minX);
    const float top = PagodaTop(PitchOf(roof), run);
    const PagodaSlopes slopes;
    // ORIGINAL-BUG: heights and curve leak when a call below throws.
    float *const heights = new float[kHalfPagodaSamples];
    float *const curve = new float[kCurvePoints];
    const double rise = static_cast<double>(top) - kPagodaLiftD;
    curve[0] = 0.0f, curve[1] = kPagodaGableZ;
    curve[2] = MulS(slopes.X(), run);
    curve[3] = static_cast<float>(rise - static_cast<double>(slopes.Y()) * rise);
    curve[4] = run, curve[5] = static_cast<float>(rise);
    SampleCurve(heights, curve, kHalfPagodaSamples, kTenth);

    // Each ring a tenth of the run further in along the slope at both ends, its two ends at samples i and 10 - i.
    const float step = run / kTen;
    const float stepX = slopeAlongY ? 0.0f : step;
    const float stepY = slopeAlongY ? step : 0.0f;
    for (uint32_t i = 0; i < kPagodaRings; ++i) {
        float z[4];
        HalfPagodaRingHeights(heights, i, slopeAlongY, highAtMaxX, highAtMaxY, z);
        AddFootprintRing(mesh, f, Steps(i, stepX), Steps(i, stepY), z);
    }
    if (slopeAlongY) AddNormal(mesh, 0.0f, highAtMaxY ? kSlope : -kSlope, kSlope);
    else AddNormal(mesh, highAtMaxX ? kSlope : -kSlope, 0.0f, kSlope);
    AddPagodaBands(mesh, 0, slopeAlongY ? 1 : 0, 2, 2, false);
    delete[] heights;
    delete[] curve;
}

void __cdecl DrawDiagPagodaHipped(const tRoofObject *roof, cIIndexedMeshBuilder *mesh)
{
    const DiagonalType<nTSWorld::cDiagonalHippedRoofType> type(roof, kDiagonalHipped);
    const bool acrossAxis1 = roof->mRidgeAlongX != 0;
    float pitch = PitchOf(roof);
    const float halfRun = MulS(FromUnsigned(static_cast<uint32_t>(acrossAxis1 ? type->mCountV : type->mCountU)), kHalf);
    if (!(kOne >= AddS(pitch, pitch))) pitch = kHalf; // the pitch capped at 0.5 (a NaN pitch too)
    const float top = PagodaTop(pitch, halfRun);
    const PagodaSlopes slopes;
    // ORIGINAL-BUG: heights and curve leak when a call below throws.
    float *const heights = new float[kPagodaRings];
    float *const curve = new float[kCurvePoints];
    curve[0] = 0.0f, curve[1] = kEavesZ;
    curve[2] = MulS(halfRun, slopes.X());
    curve[3] = static_cast<float>(static_cast<double>(SubS(top, MulS(slopes.Y(), top))) - kHalfD);
    curve[4] = halfRun, curve[5] = top;
    SampleCurve(heights, curve, kPagodaRings, kFifth);

    // Each ring's corners a fifth of the way along their edges towards the next corner.
    const float(&c)[4][2] = type->mCorner;
    const float step = (acrossAxis1 ? SubS(c[1][0], c[0][0]) : SubS(c[0][1], c[1][1])) / kFive;
    for (uint32_t i = 0; i < kPagodaRings; ++i) {
        const float in = Steps(i, step);
        AddPoint(mesh, c[1][0], AddS(in, c[1][1]), heights[i]);
        AddPoint(mesh, SubS(c[2][0], in), c[2][1], heights[i]);
        AddPoint(mesh, c[3][0], SubS(c[3][1], in), heights[i]);
        AddPoint(mesh, AddS(in, c[0][0]), c[0][1], heights[i]);
    }
    AddPagodaNormals(mesh);
    AddPagodaBands(mesh, 0, 0, 1, 4, true);
    delete[] heights;
    delete[] curve;
}

void __cdecl DrawDiagPagodaGable(const tRoofObject *roof, cIIndexedMeshBuilder *mesh)
{
    const DiagonalType<nTSWorld::cDiagonalGableRoofType> type(roof, kDiagonalGable);
    const bool acrossAxis1 = roof->mRidgeAlongX != 0;
    const float cells = FromUnsigned(static_cast<uint32_t>(acrossAxis1 ? type->mCountV : type->mCountU));
    const float halfRun = static_cast<float>(static_cast<double>(cells) * kHalfD);
    const float top = PagodaTop(PitchOf(roof), halfRun);
    const PagodaSlopes slopes;
    // ORIGINAL-BUG: heights and curve leak when a call below throws.
    float *const heights = new float[kPagodaRings];
    float *const curve = new float[kCurvePoints];
    curve[0] = 0.0f, curve[1] = 0.0f;
    curve[2] = MulS(slopes.X(), halfRun);
    curve[3] = SubS(top, MulS(slopes.Y(), top));
    curve[4] = halfRun, curve[5] = static_cast<float>(static_cast<double>(top) + kOneD);
    SampleCurve(heights, curve, kPagodaRings, kFifth);

    // Each ring a tenth of the diamond's side further in across the ridge.
    const float(&c)[4][2] = type->mCorner;
    const float stepX = (acrossAxis1 ? SubS(c[2][0], c[3][0]) : SubS(c[3][0], c[0][0])) / kTen;
    const float stepY = (acrossAxis1 ? SubS(c[3][1], c[2][1]) : SubS(c[3][1], c[0][1])) / kTen;
    for (uint32_t i = 0; i < kPagodaRings; ++i)
        AddDiamondRing(mesh, c, acrossAxis1, Steps(i, stepX), Steps(i, stepY), {heights[i], heights[i], heights[i], heights[i]});
    AddPagodaNormals(mesh);
    AddPagodaBands(mesh, 0, acrossAxis1 ? 1 : 0, 2, 2, true);
    delete[] heights;
    delete[] curve;
}

void __cdecl DrawDiagPagodaHalfGable(const tRoofObject *roof, cIIndexedMeshBuilder *mesh)
{
    const DiagonalType<nTSWorld::cDiagonalHalfGableRoofType> type(roof, kDiagonalHalfGable);
    const bool acrossAxis1 = roof->mRidgeAlongX != 0;
    const bool flagX = roof->mNoEavesX != 0;
    const bool flagY = roof->mNoEavesY != 0;
    const float pitch = PitchOf(roof);
    const float run = FromUnsigned(static_cast<uint32_t>(acrossAxis1 ? type->mCountU : type->mCountV));
    const float top = PagodaTop(pitch, run);
    const float rise = top / AddS(pitch, pitch);
    const PagodaSlopes slopes;
    // ORIGINAL-BUG: heights and curve leak when a call below throws.
    float *const heights = new float[kHalfPagodaSamples];
    float *const curve = new float[kCurvePoints];
    curve[0] = 0.0f, curve[1] = kPagodaLift;
    curve[2] = MulS(run, slopes.X());
    curve[3] = static_cast<float>((static_cast<double>(top) - kPagodaLiftD) -
                                  static_cast<double>(MulS(SubS(top, kPagodaLift), slopes.Y())));
    curve[4] = run, curve[5] = static_cast<float>(static_cast<double>(rise) + kPagodaLiftD);
    SampleCurve(heights, curve, kHalfPagodaSamples, kTenth);

    const float(&c)[4][2] = type->mCorner;
    const float stepX = (acrossAxis1 ? SubS(c[2][0], c[3][0]) : SubS(c[3][0], c[0][0])) / kTen;
    const float stepY = (acrossAxis1 ? SubS(c[3][1], c[2][1]) : SubS(c[3][1], c[0][1])) / kTen;
    for (uint32_t i = 0; i < kPagodaRings; ++i) {
        float z[4];
        HalfPagodaRingHeights(heights, i, acrossAxis1, flagX, flagY, z);
        AddDiamondRing(mesh, c, acrossAxis1, Steps(i, stepX), Steps(i, stepY), z);
    }
    float nx = kDiagonalSlope, ny = kDiagonalSlope;
    if (acrossAxis1) {
        if (flagY) ny = -kDiagonalSlope;
        else nx = -kDiagonalSlope;
    } else if (flagX) {
        nx = ny = -kDiagonalSlope;
    }
    AddNormal(mesh, nx, ny, kDiagonalSlope);
    // ORIGINAL-BUG: the bands start on the second ring, so the lowest band (eaves to ring 1) is never drawn.
    AddPagodaBands(mesh, 1, acrossAxis1 ? 1 : 0, 2, 2, false);
    delete[] heights;
    delete[] curve;
}

} // namespace ImposterRoof
} // namespace nTSSG
