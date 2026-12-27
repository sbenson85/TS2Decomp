// The hipped diagonal roofs' heights (lane 261116m, row LT3h2 of docs/subsystems/scenegraph.md): the hip and hipped
// pagoda builders and the hipped and half hipped types' slot 6. Declared in src/world/cBaseDiagonalRoof.h. Semantics
// from the disassembly (build/lt3h2b-table.md in the lane's worktree); every float operation in the original's operand
// order (roof::AddS and friends, MinSS keeping minss's).
#include "world/cBaseDiagonalRoof.h"

#include "game/game.h"
#include "gz/cGZAny.h"
#include "gz/cIGZPropertySet.h" // GZServiceString
#include "rz/Singleton_20ddfb.h"
#include "world/RoofMath.h"

#include <cstring>
#include <new>

namespace nTSWorld {

namespace {

using roof::CeilCount;
using roof::CurveY;
using roof::NewFloats;
using roof::AddS;
using roof::FromUnsigned;
using roof::MulS;
using roof::SubS;


constexpr int32_t kHippedPagodaType = 0x13;
constexpr uint32_t kSettingsClass = 0x0ac1887e;
constexpr uint32_t kSettingsIid = 0x4bb0d269;
constexpr const char *kSlopeControlXName = "pagodaSlopeControlX";   // the image's 0xdc2000
constexpr const char *kSlopeControlYName = "pagodaSlopeControlY";   // 0xdc2014
constexpr const char *kRatioName = "pagodaCornerHeightRatio";       // 0xe04368 (read, never used)
constexpr const char *kEaveXName = "pagodaEaveX";                   // 0xe04380

constexpr float kHalf = 0.5f;          // 0xd9c694
constexpr float kOnef = 1.0f;          // 0xd9c698
constexpr float kEaveCap = 4.0f;       // 0xda03e4: the eave curve's radius at most
constexpr float kEaveLengthCap = 7.0f; // 0xde4864
constexpr float kEaveFull = 19.5f;     // 0xe043c4: from this half length on, the shortest eave
constexpr float kEaveStart = 6.5f;     // 0xdc2578
constexpr float kEaveSpan = 13.0f;     // 0xe043c0
constexpr double kOne = 1.0;           // 0xda1878
constexpr double kHalfD = 0.5;         // 0xda1870
constexpr double kBlendWindow = 0.1;   // 0xda2978: also the eave's fraction step
constexpr double kEaveFraction = 0.25; // 0xdb5d10
constexpr double kRaisedDrop = 0.35;   // 0xdb2970

uint32_t XCount(const tRoofObject &roof) { return static_cast<uint32_t>(roof.XVertexCount()); }
uint32_t YCount(const tRoofObject &roof) { return static_cast<uint32_t>(roof.YVertexCount()); }

// minss: the first operand when it is below the second, else the second (so a NaN gives the second).
float MinSS(float a, float b) { return a < b ? a : b; }

// Vertex (i, j) of the lower-left quarter and its three mirrors, written in the original's order: (i, j), both
// mirrored, j mirrored, i mirrored. Unsigned index arithmetic, as the original's.
void Mirror4(float *d, uint32_t xs, uint32_t ys, uint32_t i, uint32_t j, float v)
{
    d[j * xs + i] = v;
    d[(ys - 1 - j) * xs + (xs - 1 - i)] = v;
    d[(ys - 1 - j) * xs + i] = v;
    d[j * xs + (xs - 1 - i)] = v;
}

// The pagoda settings (the defaults when the service has none) and the service, released at the end.
struct HippedSettings {
    struct Ref : ScopedRef {
        ~Ref() { ReleaseObject(); }
    } service;
    float slopeX = 1.0f;
    float slopeY = 1.0f;
    float eaveX = 3.0f;

    HippedSettings()
    {
        service.mObject = nullptr;
        if (cIGZFrameWork *framework = RZFramework())
            framework->GetSystemService(kSettingsClass, kSettingsIid, &service.mObject);
        gz::AnyFloat32 x(1.0f);
        gz::AnyFloat32 y(1.0f);
        gz::AnyFloat32 ratio(1.0f);
        gz::AnyFloat32 eave(3.0f);
        if (service.mObject) {
            Read(kSlopeControlXName, &x);
            Read(kSlopeControlYName, &y);
            Read(kRatioName, &ratio);
            Read(kEaveXName, &eave);
        }
        slopeX = x.mValue;
        slopeY = y.mValue;
        eaveX = eave.mValue;
    }

    void Read(const char *name, gz::AnyFloat32 *value)
    {
        GZServiceString key(name);
        // The settings property set (class 0x0ac1887e) reads a float by name.
        static_cast<cIGZPropertySetString *>(service.mObject)->GetPropertyValue(&key, value);
    }
};

} // namespace

void __cdecl BuildHipHeights(uint32_t xs, uint32_t ys, std::vector<float> *heights)
{
    float *const d = heights->data();
    for (uint32_t j = 0; j <= ys >> 1; ++j)
        for (uint32_t i = 0; i <= xs >> 1; ++i) Mirror4(d, xs, ys, i, j, FromUnsigned(j < i ? j : i));
}

void __cdecl BuildHippedPagodaHeights(uint32_t xs, uint32_t ys, std::vector<float> *heights, uint32_t eaves,
                                      uint32_t raised)
{
    // The settings first (the original reads them before anything else; the service is released at the end).
    HippedSettings settings;
    const bool withEaves = static_cast<uint8_t>(eaves) != 0;
    const bool isRaised = static_cast<uint8_t>(raised) != 0;

    // The pagoda curve over half the shorter side: (0, 1) to (half, half), its control point from the slopes.
    const float half = MinSS(MulS(FromUnsigned(xs), kHalf), MulS(FromUnsigned(ys), kHalf));
    const int32_t count = CeilCount(half);
    const float control = static_cast<float>(static_cast<double>(SubS(half, MulS(settings.slopeY, half))) + kOne);
    float *curve = static_cast<float *>(::operator new[](6 * sizeof(float)));
    curve[0] = 0.0f;
    curve[1] = kOnef;
    curve[2] = MulS(settings.slopeX, half);
    curve[3] = control;
    curve[4] = half;
    curve[5] = half;
    float *samples = NewFloats(count);
    const float step = static_cast<float>(kOne / static_cast<double>(half));
    for (int32_t k = 0; k < count; ++k) samples[k] = CurveY(curve, MulS(static_cast<float>(k), step));

    // Each ring (the vertices min(i, j) in from the edge) its sample.
    // ORIGINAL-BUG: an even xs or ys reads samples[count], one past the samples, at the middle ring; the roofs' vertex
    // counts (4 * cells + 1) are odd.
    for (uint32_t j = 0; j <= ys >> 1; ++j)
        for (uint32_t i = 0; i <= xs >> 1; ++i) Mirror4(heights->data(), xs, ys, i, j, samples[j < i ? j : i]);

    if (withEaves && (ys >= 3 || xs >= 3)) {
        // The eave: a short curve whose length shrinks as the roof grows, blended into the outer rings.
        const float scaled = half > kEaveFull ? kEaveFull : SubS(half, kEaveStart);
        const float shrink = scaled / kEaveSpan;
        const float fraction = static_cast<float>(kEaveFraction - static_cast<double>(shrink) * kBlendWindow);
        const float radius = MinSS(kEaveCap, MulS(fraction, half));
        const float length = MinSS(kEaveLengthCap, AddS(radius, radius));
        curve[5] = radius;
        curve[0] = 0.0f;
        curve[1] = kOnef;
        curve[2] = MulS(settings.slopeX, length);
        curve[3] = control;
        curve[4] = length;
        const int32_t n = static_cast<int32_t>(length);
        const float step2 = static_cast<float>(kOne / static_cast<double>(length));
        for (int32_t k = 0; k < n; ++k) samples[k] = CurveY(curve, MulS(static_cast<float>(k), step2));

        if (length > 0.0f) {
            float *const d = heights->data();
            uint32_t jj = 0;
            float fj = 0.0f;
            do {
                uint32_t ii = 0;
                float fi = 0.0f;
                do {
                    const float t = SubS(SubS(length, ii < jj ? fj : fi), kOnef);
                    const float s = samples[static_cast<int32_t>(t)];
                    const float h = d[jj * xs + ii];
                    bool store = true;
                    float v = s;
                    if (h > s) {
                        if (kBlendWindow > static_cast<double>(SubS(h, s)))
                            v = static_cast<float>(static_cast<double>(AddS(s, h)) * kHalfD);
                        else
                            store = false;
                    }
                    if (store) Mirror4(d, xs, ys, ii, jj, v);
                    ++ii;
                    fi = FromUnsigned(ii);
                } while (length > fi);
                ++jj;
                fj = FromUnsigned(jj);
            } while (length > fj);
        }
    }

    // The lift: every height raised by one less the height eaveX * 2 vertices past the middle row's start.
    float *const d = heights->data();
    const uint32_t middle = (ys >> 1) * xs;
    // ORIGINAL-BUG: the index is not bounded (the default eaveX of 3 on a 3 by 3 grid reads past the heights). A built
    // roof has at least a cell each way, so at least 5 by 5 vertices, where the default stays inside; only a larger
    // pagodaEaveX setting on a small roof reads past.
    const int32_t at = static_cast<int32_t>(static_cast<int64_t>(
        (static_cast<double>(settings.eaveX) + static_cast<double>(settings.eaveX)) + static_cast<double>(middle)));
    const float atHeight = d[at];
    float base = static_cast<float>(kOne - static_cast<double>(atHeight));
    const float middleHeight = d[middle];
    if (0.0f > middleHeight && !isRaised)
        base = -middleHeight;
    else if (isRaised && withEaves)
        base = static_cast<float>(kOne - static_cast<double>(atHeight) * kRaisedDrop);
    // Each quarter vertex read as it stands (an even side's middle column / row is lifted twice through its mirror).
    for (uint32_t r = 0; r <= ys >> 1; ++r)
        for (uint32_t c = 0; c <= xs >> 1; ++c) Mirror4(d, xs, ys, c, r, AddS(base, d[r * xs + c]));

    ::operator delete[](curve);
    ::operator delete[](samples);
}

void cDiagonalHippedRoofType::BuildHeights()
{
    const uint32_t ys = YCount(*this);
    const uint32_t xs = XCount(*this);
    if (mType == kHippedPagodaType) {
        BuildHippedPagodaHeights(xs, ys, &mHeights, mHasEaves, 1);
        return;
    }
    BuildHipHeights(xs, ys, &mHeights);
}

void cDiagonalHalfHippedRoofType::BuildHeights()
{
    // The hip on the grid doubled along the shorter axis (+0x2d: x), less one so the ridge is a row of vertices.
    uint32_t width = XCount(*this);
    uint32_t height = YCount(*this);
    if (mRidgeAlongX != 0)
        width = width * 2 - 1;
    else
        height = height * 2 - 1;
    std::vector<float> doubled;
    doubled.resize(width * height);
    BuildHipHeights(width, height, &doubled);

    // The half kept: the near one when the rises byte is set, else the far one (from the middle).
    uint32_t column = 0;
    uint32_t row = 0;
    if (mRidgeAlongX != 0) {
        if (mNoEavesX == 0) column = width >> 1;
    } else if (mNoEavesY == 0) {
        row = height >> 1;
    }
    const uint32_t xs = XCount(*this);
    const uint32_t ys = YCount(*this);
    for (uint32_t r = 0; r < ys; ++r) {
        float *const to = mHeights.data() + r * xs;
        const float *const from = doubled.data() + (row + r) * width + column;
        for (uint32_t i = 0; i < xs; ++i) std::memcpy(&to[i], &from[i], sizeof(float));
    }
}

} // namespace nTSWorld
