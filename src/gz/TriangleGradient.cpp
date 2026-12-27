#include "gz/TriangleGradient.h"

#include "gz/cGZDrawContext.h"

#include <cmath>

namespace {

constexpr float kSmallestArea = 0.1f; // of the parallelogram
constexpr float kPerLevel = 0.003921569f; // 1 / 255
constexpr uint32_t kChannels = 4;

// What SetGradient takes: each channel, blue first, from 0 to 1, and its change for each pixel to the right and down.
struct Gradient {
    float color[kChannels];
    float right[kChannels];
    float down[kChannels];
};
static_assert(sizeof(Gradient) == 12 * sizeof(float), "SetGradient's coefficients");

int32_t ChannelOf(uint32_t argb, uint32_t channel) { return static_cast<int32_t>(argb >> (8 * channel) & 0xff); }

} // namespace

// 0x92f060
void __cdecl SetTriangleGradient(cIGZDrawContext *context, const float *points, const uint32_t *argbColors)
{
    const float x1 = points[2] - points[0], y1 = points[3] - points[1];
    const float x2 = points[4] - points[0], y2 = points[5] - points[1];
    const float area = y2 * x1 - x2 * y1;
    const float scale = std::fabs(area) > kSmallestArea ? kPerLevel / area : 0.0f;
    const float right1 = scale * y2, right2 = scale * y1;
    const float down1 = scale * x2, down2 = scale * x1;

    Gradient gradient;
    for (uint32_t channel = 0; channel < kChannels; ++channel) {
        const int32_t level = ChannelOf(argbColors[0], channel);
        const float change1 = static_cast<float>(ChannelOf(argbColors[1], channel) - level);
        const float change2 = static_cast<float>(ChannelOf(argbColors[2], channel) - level);
        gradient.color[channel] = static_cast<float>(level) / 255.0f;
        gradient.right[channel] = right1 * change1 - right2 * change2;
        gradient.down[channel] = down2 * change2 - down1 * change1;
    }
    context->SetGradient(gradient.color, points[0], points[1]);
}
