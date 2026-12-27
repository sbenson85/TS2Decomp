// nGZSceneDBAnim::cAnimResourceConst::BuildFromSource (0xa12640), phases P6-P8 (0xa1369c-0xa158f2; lane 261120j,
// rows AN-5g to AN-5i): one component of a kept channel's cubic keys, from its key list to its key array.
//   P6 (0xa1369c-0xa13dd8): the component's keys gathered into a list (the library's std::list of {time, value, in
//   tangent, out tangent}: its unwind state 8 is std::list::_Tidy), copied from the keys or resampled at 30 frames a
//   second; the value range's class from the channel type; a rotation's Euler angles (degrees) unwrapped by whole turns
//   into the stored range; a list whose keys all store alike cut to its first.
//   P7 (0xa1423f-0xa1476e): mode 1's tangents, and the merge.
//   P8 (0xa147f4-0xa158f2): the component's word and its key array; then the list freed (its destructor).
// Mode 1 (the keys copied without a flag: its unwrap, P7, the merge, the cut's formats and P8's modes 1 and 2) is in
// src/sg/cAnimResourceConstBuildMode1.cpp (lane 261120k).
#include "sg/cAnimResourceConstBuildKeyList.h"

#include "sg/cSharedChannelCubicKeys.h"

#include <cmath>
#include <iterator>

namespace nGZSceneDBAnim {

namespace {

using build::ArraySize;
using build::Store;
using namespace build::keylist;

constexpr uint32_t kQuaternionType = 0x9b5b3506; // a rotation: its values Euler angles in degrees
constexpr uint32_t kRangeType6 = 0x69c7eb40;     // class 3 or 4 only
constexpr uint32_t kRangeType30 = 0xfb5b3383;    // class 1 or 4 only (and P7's threshold scale 0.01)
constexpr float kFrameMs = 33.333332f;           // [-0x158]: a frame's time
constexpr float kTop8_7 = 255.0f, kBottom8_7 = -254.0f; // the 8.7 format's range (the unwrap's bounds)
constexpr float kSpread8_7 = 509.0f;             // 0xe667d4: top - bottom

// The class of a list's values against the channel type (P6's end): 0 a rotation, else by the largest magnitude M.
uint32_t RangeClassOf(KeyList &list, uint32_t type)
{
    if (type == kQuaternionType) return 0;
    const auto head = Sentinel(list);
    float low = 3.402823466e+38f, high = -3.402823466e+38f; // [-0xbc], [-0xac]
    for (auto n = head->_Next; n != head; n = n->_Next) {
        const float v = n->_Myval.value;
        low = v < low ? v : low;
        high = v > high ? v : high;
    }
    const float a = std::fabs(high), b = std::fabs(low);
    const float m = a > b ? a : b;
    if (type == kRangeType6) return m > 6.0f ? 4 : 3;
    if (m > 30.0f) return 4;
    if (type == kRangeType30) return 1;
    return m > 6.0f ? 1 : 3; // (M <= 6: 3)
}

// The rotation's unwrap in mode 0 (0xa13a84-0xa13dd2): values outside the 8.7 range brought into it by whole turns,
// all by one turn count when it fits them all, else key by key.
void UnwrapMode0(KeyList &list)
{
    const auto head = Sentinel(list);
    float low = 3.402823466e+38f, high = -3.402823466e+38f;
    for (auto n = head->_Next; n != head; n = n->_Next) {
        const float v = n->_Myval.value;
        low = v < low ? v : low;
        high = v > high ? v : high;
    }
    // (an empty list keeps the seeds: out of range)
    if (!(low > kTop8_7 || kBottom8_7 > low || high > kTop8_7 || kBottom8_7 > high)) return; // all in range
    if (kSpread8_7 > std::fabs(high - low)) {
        double whole;
        const float fracLow = ToFloat(std::modf(static_cast<double>(MulS(low, kInv360)), &whole));
        const float turnsLow = ToFloat(whole);
        const float fracHigh = ToFloat(std::modf(static_cast<double>(MulS(high, kInv360)), &whole));
        const float turnsHigh = ToFloat(whole);
        float turns = 0.0f;
        if (std::fabs(turnsHigh) > 0.0f || std::fabs(turnsLow) > 0.0f)
            turns = std::fabs(turnsHigh) > std::fabs(turnsLow) ? turnsHigh : turnsLow;
        else if (fracLow > 0.5f)
            turns = 1.0f;
        else if (0.5f > fracLow)
            turns = -1.0f;
        else if (0.5f > fracHigh)
            turns = 1.0f;
        // (a fourth test, fracLow > 0.5 again for -1, can never pass)
        const float shift = kBottom8_7 > low || high > kTop8_7 ? turns * -360.0f : 0.0f;
        // (the original takes 1 as the whole part of modf(1.4138889312744140625))
        if (1.0f > turns) {
            const float a = shift + low, b = shift + high;
            if (a > kBottom8_7 && kTop8_7 > a && b > kBottom8_7 && kTop8_7 > b) {
                for (auto n = head->_Next; n != head; n = n->_Next) n->_Myval.value = shift + n->_Myval.value;
                return;
            }
        }
    }
    // key by key: once a key has moved by a turn, every later one is reconsidered
    // ORIGINAL-BUG: a do-while with no empty check: an empty list's (spread infinite) runs once on the sentinel, reading
    // its unconstructed value and possibly writing it.
    bool moved = false;
    auto n = head->_Next;
    do {
        const float x = n->_Myval.value;
        const int cls = RangeClassS8_7(x);
        if (moved || cls == 0 || cls == 4) {
            double whole;
            const float frac = MulS(ToFloat(std::modf(static_cast<double>(MulS(x, kInv360)), &whole)), 360.0f);
            float turns = ToFloat(whole);
            if (frac > kTop8_7) turns += 1.0f;
            if (kBottom8_7 > frac) turns -= 1.0f;
            moved = moved || !(turns == 0.0f);
            const float v = n->_Myval.value;
            if (kBottom8_7 > v || v > kTop8_7) {
                const float shift = turns * -360.0f;
                if (!(shift == 0.0f)) n->_Myval.value = v + shift;
            }
        }
        n = n->_Next;
    } while (n != head);
}

// Whether two values store alike in format `index` (class << 2 | mode): the 16-bit formats compared by their codes,
// class 4's floats as floats. Indices 3, 7-11 and 15 (class 2, which no list gets) compare nothing.
bool StoreAlike(uint32_t index, float a, float b)
{
    KeyWord16 x{}, y{};
    switch (index) {
    case 0: x.SetS8_7(a), y.SetS8_7(b); break;
    case 4: x.SetS5_10(a), y.SetS5_10(b); break;
    case 12: x.SetS3_12(a), y.SetS3_12(b); break;
    case 16: return a == b;
    case 1: case 2: case 5: case 6: case 13: case 14: case 17: case 18: return StoreAlikeMode12(index, a, b);
    default: return true;
    }
    return x.bits == y.bits;
}

} // namespace

void build::ResampleCounts(float length, uint32_t &frames, uint32_t &minKeys)
{
    // [-0x148] 0.001, [-0x100] 30, [-0x14c] 1.5, [-0x150] 0.33: the frames at 30 a second (ms), a third of them
    const int32_t n = Ftol(length * 0.001f * 30.0f + 1.5f);
    frames = static_cast<uint32_t>(n);
    minKeys = static_cast<uint32_t>(Ftol(static_cast<float>(static_cast<double>(frames)) * 0.33f));
}

void build::BuildComponentKeys(void *channel, void *keys, int32_t component, uint8_t *out, float length, uint32_t type,
                               uint8_t keysFlag, uint32_t frames, uint32_t minKeys)
{
    // ---- P6: the list ----
    auto *const channelKeys = static_cast<cISharedChannelCubicKeys *>(keys);
    const int32_t count = static_cast<int32_t>(channelKeys->KeyCount(component));
    KeyList list;
    const auto head = Sentinel(list);
    uint32_t mode = 1;
    const uint8_t flag = static_cast<cISharedChannel *>(channel)->GetFlag();
    bool resample = false;
    if (flag != 0 || count == 1) {
        mode = 0;
    } else if (length > 0.0f && static_cast<uint32_t>(count) >= minKeys && keysFlag == 0) {
        mode = 0;
        resample = true;
    }
    if (resample) {
        int32_t hint = 0;
        for (uint32_t i = 0; i < frames; ++i) {
            const float time = static_cast<float>(static_cast<int32_t>(i)) * kFrameMs;
            float value;
            channelKeys->Evaluate(time, &hint, component, &value);
            list.push_back({time, value, 0.0f, 0.0f});
        }
    } else {
        for (int32_t i = 0; i < count; ++i) {
            float value, in, out;
            const float time = channelKeys->GetKey(i, component, &value, &in, &out);
            list.push_back({time, value, in, out});
        }
    }
    const uint32_t cls = RangeClassOf(list, type);
    if (type == kQuaternionType) {
        if (mode == 0) UnwrapMode0(list);
        else UnwrapMode1(list);
    }
    // a rotation's gate is the list's count after the unwrap, any other's the keys' count
    const int32_t gate = type == kQuaternionType ? static_cast<int32_t>(list.size()) : count;
    // P7 (mode 1): the tangents per time step; mode 2 when an inner key's tangents store apart ([-0x78]: the threshold's
    // scale, 0.01 for kRangeType30 (0xda74e8), else 1 (0xd9c698))
    if (mode == 1) mode = Tangents(list, gate, type == kRangeType30 ? 0.01f : 1.0f);

    // ---- the cut: every key storing as the first, with zero tangents ----
    const uint32_t index = static_cast<uint8_t>(cls << 2 | mode);
    if (flag == 0 && gate > 0) {
        const auto first = head->_Next;
        bool alike = first->_Myval.in == 0.0f && first->_Myval.out == 0.0f;
        for (auto n = first->_Next; alike && n != head; n = n->_Next)
            alike = StoreAlike(index, n->_Myval.value, first->_Myval.value) && n->_Myval.in == 0.0f &&
                    n->_Myval.out == 0.0f;
        if (alike && first != head && first->_Next != head) list.erase(std::next(list.begin()), list.end());
    }
    if (mode == 1) Merge(list);

    // ---- P8: the component's word and keys ----
    const uint32_t size = static_cast<uint32_t>(list.size());
    Store<uint32_t>(out, (size & 0xffffu) | mode << 16 | cls << 18 | (keysFlag != 0 ? 1u : 0u) << 21);
    if (mode == 1) return StoreMode1(list, index, out);
    if (mode == 2) return StoreMode2(list, index, out);
    uint8_t *const array = new uint8_t[ArraySize(size, cls == 4 ? 4 : 2, 0)];
    Store(out + 4, array);
    uint32_t j = 0;
    for (auto n = head->_Next; n != head; n = n->_Next, ++j) {
        const float v = n->_Myval.value;
        KeyWord16 word{};
        switch (index) {
        case 0: word.SetS8_7(v), Store(array + 2 * j, word.bits); break;
        case 4: word.SetS5_10(v), Store(array + 2 * j, word.bits); break;
        case 12: word.SetS3_12(v), Store(array + 2 * j, word.bits); break;
        case 16: Store(array + 4 * j, v); break;
        default: break;
        }
    }
}

} // namespace nGZSceneDBAnim
