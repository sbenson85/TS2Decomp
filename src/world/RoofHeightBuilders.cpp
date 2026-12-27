// The pagoda roofs' height builders and their Bezier curve (lane 261116b; declared in src/world/cBaseRoofType.h). Built
// for speed (/O2), as the original.
#include "world/cBaseRoofType.h"

#include "game/game.h"
#include "gz/cGZAny.h"
#include "gz/cIGZPropertySet.h" // GZServiceString
#include "rz/Singleton_20ddfb.h"
#include "world/RoofMath.h"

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

constexpr uint32_t kSettingsClass = 0x0ac1887e;
constexpr uint32_t kSettingsIid = 0x4bb0d269;
constexpr const char *kSlopeControlXName = "pagodaSlopeControlX"; // the image's 0xdc2000
constexpr const char *kSlopeControlYName = "pagodaSlopeControlY"; // 0xdc2014
constexpr const char *kEaveName = "pagodaEaveY";                  // 0xe0438c
constexpr double kRaise = 0.07999999821186066;    // 0xe04440: 0.08f widened
constexpr double kOne = 1.0;                      // 0xda1878
constexpr double kEavesBase = 1.4;                // 0xdc24c8
constexpr double kHalfEavesBase = 1.5;            // 0xda2f80
constexpr float kHalf = 0.5f;                     // 0xd9c694
constexpr float kOnef = 1.0f;                     // 0xd9c698
constexpr float kTwo = 2.0f;                      // 0xd9c69c

// The pagoda settings, their defaults when the settings service has none: the curve's control point at x * half and
// half - y * half (as fractions of the curve's length), and the eave's row count.
struct PagodaSettings {
    float slopeX = 1.0f;
    float slopeY = 1.0f;
    float eave = 3.0f;
};

// The settings service (asked of the framework) and the three values read from it; released by the
// caller once the heights are built (the original keeps it to the end).
struct SettingsRead {
    ScopedRef service{nullptr};
    PagodaSettings values;

    SettingsRead()
    {
        if (cIGZFrameWork *framework = RZFramework())
            framework->GetSystemService(kSettingsClass, kSettingsIid, &service.mObject);
        gz::AnyFloat32 x(values.slopeX);
        gz::AnyFloat32 y(values.slopeY);
        gz::AnyFloat32 eave(values.eave);
        if (service.mObject) {
            Read(kSlopeControlXName, &x);
            Read(kSlopeControlYName, &y);
            Read(kEaveName, &eave);
        }
        values.slopeX = x.mValue;
        values.slopeY = y.mValue;
        values.eave = eave.mValue;
    }

    void Read(const char *name, gz::AnyFloat32 *value)
    {
        GZServiceString key(name);
        static_cast<cIGZPropertySetString *>(service.mObject)->GetPropertyValue(&key, value);
    }
};

// The base each sample is lifted by: the floats' difference taken in double.
float FromDouble(double v) { return static_cast<float>(v); }

} // namespace

float *__cdecl RoofBezierPoint(float *out, const float *curve, float t)
{
    const float t2 = MulS(t, t);
    const float x0 = curve[0];
    const float ys = SubS(curve[5], curve[1]);
    const float bx = FromDouble(static_cast<double>(SubS(curve[2], x0)) * 2.0);
    const float by = FromDouble(static_cast<double>(SubS(curve[3], curve[1])) * 2.0);
    const float xs = SubS(curve[4], x0);
    out[0] = AddS(AddS(MulS(SubS(xs, bx), t2), MulS(bx, t)), x0);
    out[1] = AddS(AddS(MulS(SubS(ys, by), t2), MulS(by, t)), curve[1]);
    return out;
}

void __cdecl BuildPagodaHeights(uint32_t xs, uint32_t ys, uint32_t alongY, std::vector<float> *heights, uint32_t raised,
                                uint32_t eaves)
{
    const float lift = static_cast<uint8_t>(raised) != 0 ? FromDouble(kRaise) : 0.0f;
    SettingsRead settings;
    const PagodaSettings &s = settings.values;

    const uint32_t n = static_cast<uint8_t>(alongY) != 0 ? ys : xs;
    const float half = MulS(FromUnsigned(n), kHalf);
    const int32_t count = CeilCount(half);

    float *curve = static_cast<float *>(::operator new[](6 * sizeof(float)));
    curve[0] = 0.0f;
    curve[1] = 0.0f;
    curve[2] = MulS(half, s.slopeX);
    curve[3] = SubS(half, MulS(half, s.slopeY));
    curve[4] = half;
    curve[5] = half;
    float *samples = NewFloats(count);
    const float step = FromDouble(kOne / static_cast<double>(half));

    float base;
    if (static_cast<uint8_t>(raised) != 0) {
        base = lift;
    } else {
        // The first point is taken even when the eaves' one replaces it (the original's order; the curve is pure).
        base = FromDouble(kOne - static_cast<double>(CurveY(curve, MulS(MulS(s.eave, kTwo), step))));
        if (static_cast<uint8_t>(eaves) != 0)
            base = FromDouble(kEavesBase - static_cast<double>(CurveY(curve, MulS(s.eave, step))));
    }
    for (int32_t k = 0; k < count; ++k) samples[k] = AddS(base, CurveY(curve, MulS(static_cast<float>(k), step)));

    // ORIGINAL-BUG: an even count reads samples[n / 2], one past the samples (n / 2 of them); the roofs' vertex counts
    // (twice the cells, plus one) are odd, so no built roof reaches it.
    float *h = heights->data();
    if (static_cast<uint8_t>(alongY) != 0) {
        for (uint32_t i = 0; i <= ys >> 1; ++i) {
            const uint32_t mirror = ys - 1 - i;
            for (uint32_t k = 0; k < xs; ++k) {
                h[i * xs + k] = samples[i];
                h[mirror * xs + k] = samples[i];
            }
        }
    } else {
        for (uint32_t j = 0; j <= xs >> 1; ++j) {
            const uint32_t mirror = xs - 1 - j;
            for (uint32_t r = 0; r < ys; ++r) {
                h[r * xs + j] = samples[j];
                h[r * xs + mirror] = samples[j];
            }
        }
    }
    ::operator delete[](curve);
    ::operator delete[](samples);
    settings.service.ReleaseObject();
}

void __cdecl BuildHalfPagodaHeights(uint32_t xs, uint32_t ys, uint32_t alongY, std::vector<float> *heights,
                                    uint32_t risesX, uint32_t risesY, uint32_t raised, uint32_t eaves)
{
    const float lift = static_cast<uint8_t>(raised) != 0 ? FromDouble(kRaise) : 0.0f;
    SettingsRead settings;
    const PagodaSettings &s = settings.values;

    const uint32_t n = static_cast<uint8_t>(alongY) != 0 ? ys : xs;
    const float length = FromUnsigned(n);
    const int32_t count = CeilCount(length);

    float *curve = static_cast<float *>(::operator new[](6 * sizeof(float)));
    curve[0] = 0.0f;
    curve[1] = 0.0f;
    curve[2] = MulS(s.slopeX, length);
    curve[3] = SubS(length, MulS(s.slopeY, length));
    curve[4] = length;
    curve[5] = length;
    float *samples = NewFloats(count);
    const float step = FromDouble(kOne / static_cast<double>(length));

    float base;
    if (static_cast<uint8_t>(raised) != 0) {
        base = lift;
    } else {
        const double eave = static_cast<double>(s.eave);
        const float at = FromDouble((eave + eave) * static_cast<double>(step));
        base = FromDouble(kOne - static_cast<double>(CurveY(curve, at)));
        if (static_cast<uint8_t>(eaves) != 0) base = FromDouble(kHalfEavesBase);
    }
    for (int32_t k = 0; k < count; ++k) samples[k] = AddS(base, CurveY(curve, MulS(static_cast<float>(k), step)));

    // ORIGINAL-BUG: a rises byte other than 0 or 1 steps through the samples by 2 * byte - 1 and reads past them (unless
    // the count is 1); the roof's bytes are 0 or 1.
    float *h = heights->data();
    if (static_cast<uint8_t>(alongY) != 0) {
        const uint8_t rises = static_cast<uint8_t>(risesY);
        const uint32_t stride = static_cast<uint32_t>(rises) * 2u - 1u;
        uint32_t offset = 0;
        for (uint32_t r = 0; r < ys; ++r, offset += stride) {
            const uint32_t index = rises != 0 ? offset : ys - 1 + offset;
            for (uint32_t k = 0; k < xs; ++k) h[r * xs + k] = samples[index];
        }
    } else {
        const uint8_t rises = static_cast<uint8_t>(risesX);
        const uint32_t stride = static_cast<uint32_t>(rises) * 2u - 1u;
        uint32_t offset = 0;
        for (uint32_t j = 0; j < xs; ++j, offset += stride) {
            const uint32_t index = rises != 0 ? offset : xs - 1 + offset;
            for (uint32_t r = 0; r < ys; ++r) h[r * xs + j] = samples[index];
        }
    }
    ::operator delete[](curve);
    ::operator delete[](samples);
    settings.service.ReleaseObject();
}

float *__cdecl PagodaCurve(uint32_t count, float run, float rise, uint32_t raised)
{
    const float lift = static_cast<uint8_t>(raised) != 0 ? FromDouble(kRaise) : 0.0f;
    SettingsRead settings;
    const PagodaSettings &s = settings.values;

    float *curve = static_cast<float *>(::operator new[](6 * sizeof(float)));
    curve[0] = 0.0f;
    curve[1] = 0.0f;
    curve[2] = MulS(s.slopeX, run);
    curve[3] = SubS(rise, MulS(s.slopeY, rise));
    curve[4] = run;
    curve[5] = rise;
    float *samples = NewFloats(static_cast<int32_t>(count));
    const float step = FromDouble(kOne / static_cast<double>(count));

    float base;
    if (static_cast<uint8_t>(raised) != 0) {
        base = lift;
    } else {
        const double eave = static_cast<double>(s.eave);
        base = FromDouble(kOne - static_cast<double>(CurveY(curve, FromDouble((eave + eave) * static_cast<double>(step)))));
    }
    for (uint32_t k = 0; k < count; ++k)
        samples[k] = AddS(base, CurveY(curve, MulS(static_cast<float>(static_cast<int32_t>(k)), step)));
    ::operator delete[](curve);
    settings.service.ReleaseObject();
    return samples;
}

} // namespace nTSWorld
