// Piecewise-linear curve methods (startupobj::ZeroedVector20: Construct 0xc0a664, Evaluate 0xc0a6a1, SetPoints
// 0xc0a77a, ParseFromString 0xc0a86a; lane 261213q). Kept in their own TU (separate from StartupObjects.size.cpp's
// NamedWordHashSet::Construct) so image-free standalone programs do not pull in StaticInitContainers.obj.
#include "misc/StartupObjects.h"

#include "rz/RZTextParse.h"
#include "rz/cRZString.h"

#include <cmath>
#include <limits>
#include <memory>

namespace startupobj {

ZeroedVector20 *ZeroedVector20::Construct()
{
    std::construct_at(&items);
    count = 0;
    return this;
}

float ZeroedVector20::Evaluate(float x) const
{
    const Element20 *const points = items.data();
    const int32_t last = count - 1;
    int32_t low = 0;
    int32_t high = last;
    if (high > 0) {
        do {
            const int32_t middle = (low + high) >> 1;
            if (points[middle].key > x)
                high = middle;
            else
                low = middle + 1;
        } while (high > low);
        if (low > 0) {
            if (low >= last && x >= points[last].key) return points[last].value;
            return (x - points[low].origin) * points[low].slope + points[low].offset;
        }
    }
    // ORIGINAL-BUG: 0xc0a6a1 reads points[0].value unchecked: with no points the vector's data pointer is null.
    return points[0].value;
}

bool ZeroedVector20::SetPoints(const std::vector<CurvePoint> &points)
{
    if (!items.empty()) items.clear();
    const int32_t n = static_cast<int32_t>(points.size());
    for (int32_t i = 0; i < n; ++i) {
        Element20 entry;
        entry.key = points[i].x;
        entry.value = points[i].y;
        if (i == 0) {
            entry.origin = -(std::numeric_limits<float>::max)();
            entry.offset = entry.value;
        } else {
            entry.origin = points[i - 1].x;
            entry.offset = points[i - 1].y;
        }
        const float dy = entry.value - entry.offset;
        const float dx = entry.key - entry.origin;
        if (std::fabs(static_cast<double>(dy)) < 1e-10) {
            entry.slope = 0.0f;
            items.push_back(entry);
        } else if (static_cast<double>(dx) > static_cast<double>(dy) * 1e-10) {
            entry.slope = dy / dx;
            items.push_back(entry);
        }
    }
    count = static_cast<int32_t>(items.size());
    return !points.empty();
}

bool ZeroedVector20::ParseFromString(const cRZString &text)
{
    constexpr uint32_t kMaxTokens = 40;
    cRZString tokens[kMaxTokens];
    uint32_t tokenCount = kMaxTokens;
    rztext::SplitText(text.mString.c_str(), static_cast<uint32_t>(text.mString.size()), ',', tokens, &tokenCount);
    if ((tokenCount & 1u) != 0) return false;
    const uint32_t pairCount = tokenCount >> 1;
    std::vector<CurvePoint> points(pairCount);
    for (uint32_t i = 0; i < pairCount; ++i) {
        points[i].x = static_cast<float>(rztext::ParseDouble(tokens[i * 2].mString.c_str()));
        points[i].y = static_cast<float>(rztext::ParseDouble(tokens[i * 2 + 1].mString.c_str()));
    }
    return SetPoints(points);
}

} // namespace startupobj
