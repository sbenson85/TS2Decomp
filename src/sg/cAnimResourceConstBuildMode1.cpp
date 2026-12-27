// nGZSceneDBAnim::cAnimResourceConst::BuildFromSource (0xa12640), mode 1 of a component's key list (lane 261120k,
// rows AN-5g to AN-5i): the keys copied with their tangents and times (src/sg/cAnimResourceConstBuildKeyLists.cpp
// gathers them and calls these).
//   Q1 (0xa13e5c-0xa141ec): a rotation's values (degrees) brought into the 9.7 range by whole turns: all by one turn
//   count when it fits them, else key by key, a key inserted wherever the turn count changes.
//   P7 (0xa1423f-0xa144e7): the tangents divided by the neighbouring time steps; mode 2 when an inner key's in and out
//   tangents store apart in the 16-bit tangent format (H below).
//   The cut's formats of modes 1 and 2 (0xa14603-0xa146f8).
//   The merge (0xa1476e-0xa147f4, mode 1 only): neighbours of the same whole millisecond and values within 1e-4 merge.
//   P8 modes 1 (0xa14b99-0xa150a1) and 2 (0xa150a1-0xa1584c): the component's key array.
#include "sg/cAnimResourceConstBuildKeyList.h"

#include <cmath>

namespace nGZSceneDBAnim::build::keylist {

namespace {

constexpr float kTop9_7 = 511.0f, kBottom9_7 = -510.0f; // 0xe1b30c, 0xe667fc: the 9.7 format's range
constexpr float kSpread9_7 = 1021.0f;                     // 0xe667d8
constexpr float kHLimit = 1023.0f;                        // 0x1067eac: the tangent format's largest magnitude
constexpr float kHScale = 4194304.0f;                     // 0xe667e8: 2^22

// The tangent format H (16 bits): sign, a 5-bit exponent e and a 10-bit mantissa m whose top bit is set; the value is
// 2^e * m * 2^-31. |x| >= 1023 stores 0x7fff; a magnitude under 2^-31 (or a NaN: _ftol3's 0) stores 0.
uint16_t EncodeH(float x)
{
    const float a = std::fabs(x);
    uint32_t code = 0;
    if (a >= kHLimit) { // (comiss; jb: a NaN takes the encoding, its _ftol3 0)
        code = 0x7fff;
    } else {
        uint32_t u = static_cast<uint32_t>(Ftol(MulS(a, kHScale)));
        if (u != 0) {
            int32_t e = 31;
            if (static_cast<int32_t>(u) >= 0) {
                do {
                    --e;
                    u += u;
                } while (static_cast<int32_t>(u) >= 0);
            }
            if (e > 0) code = ((u >> 22) + (static_cast<uint32_t>(e) << 10)) & 0xffffu;
        }
    }
    // (cmovbe: 0 <= x or unordered keeps the plain code)
    return static_cast<uint16_t>(0.0f > x ? code | 0x8000u : code);
}

float DecodeH(uint16_t code)
{
    const int32_t s = static_cast<int16_t>(code);
    const uint32_t p = 1u << (s >> 10 & 0x1f);
    // (int -> double, plus 2^32 when the int is negative: the unsigned conversion; exact, as are the products)
    const float power = ToFloat(static_cast<double>(static_cast<int32_t>(p)) +
                                (static_cast<int32_t>(p) < 0 ? 4294967296.0 : 0.0));
    float v = MulS(MulS(MulS(power, 4.76837158203125e-07f), static_cast<float>(s & 0x3ff)), 0.0009765625f);
    if (s < 0) v = -v;
    return v;
}

} // namespace

void UnwrapMode1(KeyList &list)
{
    const auto head = Sentinel(list);
    float low = 3.402823466e+38f, high = -3.402823466e+38f; // [-0xbc], [-0xac]
    for (auto n = head->_Next; n != head; n = n->_Next) {
        const float v = n->_Myval.value;
        low = v < low ? v : low;   // minss v, low
        high = v > high ? v : high; // maxss v, high
    }
    if (!(low > kTop9_7 || kBottom9_7 > low || high > kTop9_7 || kBottom9_7 > high)) return; // all in range
    if (kSpread9_7 > std::fabs(SubS(high, low))) {
        double whole;
        std::modf(static_cast<double>(MulS(low, kInv360)), &whole);
        const float turnsLow = ToFloat(whole);
        std::modf(static_cast<double>(MulS(high, kInv360)), &whole);
        const float turnsHigh = ToFloat(whole);
        const float turns = std::fabs(turnsHigh) > std::fabs(turnsLow) ? turnsHigh : turnsLow;
        const float shift = kBottom9_7 > low || high > kTop9_7 ? MulS(turns, -360.0f) : 0.0f;
        // (2: the whole part of modf(0.0027777778 * 1021 as a double), 0xe667c8)
        if (2.0f > turns) {
            const float a = AddS(shift, low), b = AddS(shift, high);
            if (a > kBottom9_7 && kTop9_7 > a && b > kBottom9_7 && kTop9_7 > b) {
                for (auto n = head->_Next; n != head; n = n->_Next) n->_Myval.value = AddS(shift, n->_Myval.value);
                return;
            }
        }
    }
    // key by key: once a key has moved by a turn, every later one is reconsidered; where a key's turn count differs
    // from the previous key's, a key is inserted before it: the previous key's time and tangents, its value carried
    // into the new turn.
    // ORIGINAL-BUG: a do-while with no empty check: an empty list's (spread infinite) runs once on the sentinel, reading
    // its unconstructed value and possibly writing it.
    bool moved = false;
    float previous = 0.0f; // [-0x34]: the previous considered key's turns
    auto n = head->_Next;
    do {
        const float x = n->_Myval.value;
        const int cls = RangeClassS9_7(x);
        if (moved || cls == 0 || cls == 4) {
            double whole;
            std::modf(static_cast<double>(MulS(x, kInv360)), &whole);
            const float turns = ToFloat(whole);
            moved = moved || !(turns == 0.0f);
            const float v = n->_Myval.value;
            const float shift = kBottom9_7 > v || v > kTop9_7 ? MulS(turns, -360.0f) : 0.0f;
            if (n == head->_Next || previous == turns) {
                if (!(shift == 0.0f)) n->_Myval.value = AddS(v, shift);
            } else {
                const Key &p = n->_Prev->_Myval;
                const Key carried{p.time, AddS(AddS(MulS(previous, 360.0f), p.value), shift), p.in, p.out};
                n->_Myval.value = AddS(v, shift);
                list.insert(list._Make_iter(n), carried);
            }
            previous = turns;
        }
        n = n->_Next;
    } while (n != head);
}

uint32_t Tangents(KeyList &list, int32_t count, float scale)
{
    const auto head = Sentinel(list);
    if (head->_Next == head) return 1;
    const float threshold = MulS(scale, 0.0001f); // [0xda74e0]
    bool apart = false;
    int32_t i = 0;
    auto n = head->_Next;
    do {
        float in = n->_Myval.in, out = n->_Myval.out;
        const float before = n == head->_Next ? 0.0f : n->_Prev->_Myval.time;
        const auto next = n == head || n->_Next == head ? head->_Prev : n->_Next; // the last key: itself
        const float time = n->_Myval.time;
        const float stepIn = SubS(time, before), stepOut = SubS(next->_Myval.time, time);
        if (!(stepIn == 0.0f)) in = DivS(in, stepIn);
        if (!(stepOut == 0.0f)) out = DivS(out, stepOut);
        n->_Myval.in = in;
        n->_Myval.out = out;
        const float d = SubS(DecodeH(EncodeH(in)), DecodeH(EncodeH(out)));
        if (i > 0 && i < count - 1 && (-threshold > d || d > threshold)) apart = true;
        n = n->_Next;
        ++i;
    } while (n != head);
    return apart ? 2 : 1;
}

bool StoreAlikeMode12(uint32_t index, float a, float b)
{
    KeyWord16 x{}, y{};
    switch (index) {
    case 1: case 2: x.SetS9_7(a), y.SetS9_7(b); break;
    case 5: case 6: x.SetS5_11(a), y.SetS5_11(b); break;
    case 13: case 14: x.SetS3_13(a), y.SetS3_13(b); break;
    default: return a == b; // 17, 18: the floats
    }
    // (the original compares the codes decoded, int16 times the step: equal exactly when the codes are)
    return x.bits == y.bits;
}

void Merge(KeyList &list)
{
    const auto head = Sentinel(list);
    auto a = head->_Next;
    if (a == head) return;
    auto b = a->_Next;
    while (b != head) {
        const int32_t tb = Ftol(b->_Myval.time);
        if (Ftol(a->_Myval.time) == tb && 0.0001f > std::fabs(SubS(a->_Myval.value, b->_Myval.value))) {
            a->_Myval.out = b->_Myval.out;
            const auto after = b->_Next;
            list.erase(list._Make_iter(b));
            b = after;
        } else {
            a = a->_Next;
            b = b->_Next;
        }
    }
}

void StoreMode1(KeyList &list, uint32_t index, uint8_t *out)
{
    const auto head = Sentinel(list);
    const uint32_t size = static_cast<uint32_t>(list.size());
    const uint32_t stride = index >> 2 == 4 ? 8 : 6;
    uint8_t *const array = new uint8_t[ArraySize(size, stride, 0)];
    Store(out + 4, array);
    const auto last = size != 0 ? head->_Prev : head;
    uint32_t at = 0;
    for (auto n = head->_Next; n != head; n = n->_Next, at += stride) {
        const Key &k = n->_Myval;
        uint8_t *const key = array + at;
        KeyDword17 word{};
        switch (index) {
        case 1: case 5: case 13:
            word.bits = (Load<uint32_t>(key) & ~0x7fffu) | (static_cast<uint32_t>(Ftol(k.time)) & 0x7fffu);
            if (index == 1) word.SetS9_7(k.value);
            else if (index == 5) word.SetS5_11(k.value);
            else word.SetS3_13(k.value);
            Store(key, word.bits);
            break;
        case 17:
            Store(key, static_cast<uint16_t>(Ftol(k.time)));
            Store(key + 2, k.value);
            break;
        default: break;
        }
        // the first key's out tangent, the last's in, else their mean
        const float tangent = n == head->_Next              ? k.out
                              : n == last && last != head ? k.in
                                                          : MulS(AddS(k.out, k.in), 0.5f);
        if (index == 17) Store(key + 6, EncodeH(tangent));
        else if (index == 1 || index == 5 || index == 13) Store(key + 4, EncodeH(tangent));
    }
}

void StoreMode2(KeyList &list, uint32_t index, uint8_t *out)
{
    const auto head = Sentinel(list);
    const uint32_t size = static_cast<uint32_t>(list.size());
    const uint32_t stride = index >> 2 == 4 ? 10 : 8;
    uint8_t *const array = new uint8_t[ArraySize(size, stride, 0)];
    Store(out + 4, array);
    uint32_t at = 0;
    for (auto n = head->_Next; n != head; n = n->_Next, at += stride) {
        const Key &k = n->_Myval;
        uint8_t *const key = array + at;
        KeyDword17 word{};
        switch (index) {
        case 2: case 6: case 14:
            word.bits = (Load<uint32_t>(key) & ~0x7fffu) | (static_cast<uint32_t>(Ftol(k.time)) & 0x7fffu);
            if (index == 2) word.SetS9_7(k.value);
            else if (index == 6) word.SetS5_11(k.value);
            else word.SetS3_13(k.value);
            Store(key, word.bits);
            Store(key + 4, EncodeH(k.in));
            Store(key + 6, EncodeH(k.out));
            break;
        case 18:
            Store(key, static_cast<uint16_t>(Ftol(k.time)));
            Store(key + 2, k.value);
            Store(key + 6, EncodeH(k.in));
            Store(key + 8, EncodeH(k.out));
            break;
        default: break;
        }
    }
}

} // namespace nGZSceneDBAnim::build::keylist
