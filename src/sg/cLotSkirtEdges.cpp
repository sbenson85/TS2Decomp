// nTSSG::cLotSkirt's edges and mesh (lane 261112q, row LT1a3; see sg/cLotSkirt.h): the lot grid helpers 0x2fb9b0 /
// 0x2fc280 and the depth weights 0x2fb4c0.
#include "sg/cLotSkirt.h"

#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSLotInfo.h"

#include <cmath>

namespace nTSSG {

namespace {

constexpr float kDepthRange = 15.0f;        // 0xdb35a8
constexpr float kDepthScale = 0.040000003f; // 0xdb7524: 0x3d23d70b, one ulp above 0.04f

// Wrapping int32 sums and differences (the original's add / sub).
int32_t Plus(int32_t a, int32_t b) { return static_cast<int32_t>(static_cast<uint32_t>(a) + static_cast<uint32_t>(b)); }
int32_t Minus(int32_t a, int32_t b) { return static_cast<int32_t>(static_cast<uint32_t>(a) - static_cast<uint32_t>(b)); }

} // namespace

// 0x2fb9b0.
void __cdecl LotGridOrigin(int32_t out[2], void *lot)
{
    auto *const info = static_cast<cITSLotInfo *>(lot);
    const uint8_t orientation = info->GetRelativeRotation();
    cITSBaseLotInfo *const base = static_cast<cITSBaseLotInfo *>(info->GetBaseLotInfo());
    int32_t a, b;
    base->GetSize(&a, &b);
    int32_t x, z;
    info->GetOrigin(&x, &z);
    switch (orientation) {
    case 0:
        out[0] = x;
        out[1] = z;
        break;
    case 1:
        out[0] = x;
        out[1] = Plus(z, a);
        break;
    case 2:
        out[0] = Plus(a, x);
        out[1] = Plus(z, b);
        break;
    case 3:
        out[0] = Plus(b, x);
        out[1] = z;
        break;
    default: // both moved by a (the original's fall-through shape)
        out[0] = Plus(a, x);
        out[1] = Plus(z, a);
        break;
    }
}

// 0x2fc280.
void __cdecl RotateLotPoint(uint8_t orientation, int32_t x, int32_t z, int32_t originX, int32_t originZ,
                            int32_t out[2])
{
    switch (orientation) {
    case 0:
        out[0] = Plus(originX, x);
        out[1] = Plus(originZ, z);
        break;
    case 1:
        out[0] = Plus(originX, z);
        out[1] = Minus(originZ, x);
        break;
    case 2:
        out[0] = Minus(originX, x);
        out[1] = Minus(originZ, z);
        break;
    case 3:
        out[0] = Minus(originX, z);
        out[1] = Plus(originZ, x);
        break;
    default:
        break;
    }
}

// 0x2fb4c0.
void cLotSkirt::DepthWeights(Position position, float out[2], int32_t, int32_t)
{
    // The original's minss / maxss: a NaN depth gives the range (the compiler's own min would keep the NaN), and a depth
    // of -0 stays -0 (0 > -0 is false).
    const float difference = mLevel - position.z;
    const float depth = std::isnan(difference) || !(difference < kDepthRange) ? kDepthRange : difference;
    const float weight = 0.0f > depth ? 0.0f : depth;
    out[0] = weight * kDepthScale;
    out[1] = weight * kDepthScale;
}

} // namespace nTSSG
