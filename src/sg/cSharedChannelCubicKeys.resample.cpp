// nGZSceneDBAnim::cSharedChannelCubicKeys: slot 41, which merges a source's step keys in, resamples a component's keys
// at 30 frames a second and drops flat keys (lane 261117k, row AN-1h part 2; declarations in cSharedChannelCubicKeys.h).
#include "sg/cSharedChannelCubicKeys.h"

#include "game/vtable.h"
#include "ifaces/cIChannelType.h"

#include <cstdint>
#include <vector>

namespace nGZSceneDBAnim {
namespace {

// Milliseconds to a frame number at 30 frames a second (truncated) and a frame number back to whole milliseconds.
int32_t Frame(float time) { return static_cast<int32_t>(time * 30.0f / 1000.0f); }
float FrameTime(int32_t frame) { return static_cast<float>(static_cast<int32_t>(static_cast<float>(frame) * 33.333332f + 0.16666667f)); }

// An unsigned count times or over a third (0.33), truncated through a 64-bit integer as the original's helper does.
uint32_t ThirdOf(uint32_t n) { return static_cast<uint32_t>(static_cast<int64_t>(static_cast<float>(static_cast<double>(n)) * 0.33f)); }
uint32_t ThreeTimes(uint32_t n) { return static_cast<uint32_t>(static_cast<int64_t>(static_cast<float>(static_cast<double>(n)) / 0.33f)); }

// Two floats differ when not equal or unordered.
bool Same(float a, float b) { return a == b; }

} // namespace

// 0x9e3690. Per component of the target: (1) with a source, each of the source's component 0 keys has its in- and
// out-tangents (read as times) replaced by this component's value there, then primary slot 3 (MergeSteps) merges the source in.
// (2) With `resample` and over two keys spanning more than three frames, and keys at least a third as many as frames:
// the component is evaluated at every frame from the one at or before the first key to the one at or after the last,
// rebuilt as one key per frame with linear tangents, tangents refitted over each run of four keys and the two inner keys
// of each run dropped; the source (if any) is then merged in again. (3) With `dropFlat`, keys that keep the value of a
// flat key before them and are flat themselves (and the next one the same) are dropped, as is a flat first key.
void cSharedChannelCubicKeys::Optimize(bool dropFlat, bool resample, cISharedChannelCubicKeys *source)
{
    const int32_t components = GetTarget()->KeyChannelCount();
    for (int32_t ci = 0; ci < components; ++ci) {
        const uint32_t component = static_cast<uint32_t>(ci);
        CubicKeyList &keys = Keys(component);
        if (source != nullptr) {
            const int32_t count = source->KeyCount(0);
            for (int32_t j = 0; j < count; ++j) {
                const uint32_t at = static_cast<uint32_t>(j);
                int32_t hint = 0;
                float inValue, outValue;
                Evaluate(source->KeyTime(at, 0), &hint, component, &inValue);
                source->SetKeyValue(inValue, at, 0);
                Evaluate(source->KeyInTangent(at, 0), &hint, component, &outValue);
                source->SetKeyOutTangent(outValue, at, 0);
            }
            MergeSteps(source, component);
        }
        const uint32_t size = static_cast<uint32_t>(keys.size());
        if (resample && size > 2) {
            // (NaN and infinite times give the integer indefinite; the sums wrap, and the frame check then fails.)
            int32_t first = Frame(keys.front().time);
            if (FrameTime(first) > keys.front().time) first = static_cast<int32_t>(static_cast<uint32_t>(first) - 1u);
            const float lastTime = keys.back().time;
            int32_t last = Frame(lastTime);
            if (lastTime > FrameTime(last)) last = static_cast<int32_t>(static_cast<uint32_t>(last) + 1u);
            const uint32_t span = static_cast<uint32_t>(last) - static_cast<uint32_t>(first);
            const uint32_t frames = span + 1;
            if (frames > 3 && size >= ThirdOf(frames)) {
                std::vector<float> samples;
                int32_t hint = 0;
                for (int32_t f = first; f <= last; ++f) {
                    float value;
                    Evaluate(FrameTime(f), &hint, component, &value);
                    samples.push_back(value);
                }
                const uint32_t capacity = ThreeTimes(static_cast<uint32_t>(keys.capacity()));
                keys.clear();
                keys.reserve(capacity);
                const float *next = samples.data();
                float value = *next, previous = value;
                for (int32_t f = first; f < last; ++f) {
                    const float following = *++next;
                    keys.push_back(CubicKey{FrameTime(f), value, value - previous, following - value});
                    previous = value;
                    value = following;
                }
                keys.push_back(CubicKey{FrameTime(last), value, value - previous, 0.0f});
                const uint32_t runs = span / 3 * 3;
                for (uint32_t x = 0; x < runs; x += 3) FitTangents(x, component);
                for (uint32_t q = 0; q < runs / 3; ++q) {
                    keys.erase(keys.begin() + (q + 1));
                    keys.erase(keys.begin() + (q + 1));
                }
                mHasSteps = 0;
                if (source != nullptr) MergeSteps(source, component);
            }
        }
        if (dropFlat && !keys.empty()) {
            float previousValue = keys[0].value, previousOut = keys[0].outTangent;
            size_t i = 1;
            while (i < keys.size()) {
                const CubicKey &cur = keys[i];
                bool flat = Same(cur.value, previousValue) && Same(previousOut, 0.0f) && Same(cur.outTangent, 0.0f) &&
                            Same(cur.inTangent, 0.0f);
                if (flat && i + 1 < keys.size())
                    flat = Same(keys[i + 1].value, cur.value) && Same(keys[i + 1].inTangent, 0.0f);
                if (flat) {
                    keys.erase(keys.begin() + i);
                    continue;
                }
                previousValue = cur.value;
                previousOut = cur.outTangent;
                ++i;
            }
            if (keys.size() > 1 && Same(keys[0].value, keys[1].value) && Same(keys[0].outTangent, 0.0f) &&
                Same(keys[1].inTangent, 0.0f))
                keys.erase(keys.begin());
        }
    }
}

} // namespace nGZSceneDBAnim
