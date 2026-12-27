#pragma once
// animfx: fixtures for the animation campaign (docs/subsystems/animation.md). Part 1 (lane 261116l): packed ANIM key
// images for the key proxies, and a real-resource reader.
//
// The builder is deliberately independent of src/sg/AnimKeyImage.h: it writes bytes at the offsets the original reads
// (from the binary, written out again here), so a wrong struct in the header cannot hide behind a wrong builder.
// tests/anim_keys_fixture.cpp checks the two against each other.
//
//   animfx::Image img;                               // one fixed-capacity block; pointers inside it are absolute
//   animfx::Rng rng(seed);
//   animfx::V3Spec spec = animfx::RandomV3(rng);     // or fill a spec by hand
//   uint8_t *element = animfx::BuildV3(img, spec, rng);
//   element's +0 (vtable) and +4 (owner) are left for the test; animfx::Owner is a fake owner.
//
// Every version has a builder: BuildV3 (16-byte float keys), BuildV4 (v4 and v5: 4/6/8-byte keys by size index) and
// BuildV6 (the 0x18 element, key types 0-0x12). Keys: v3 key times ascend (optionally with repeats), and values and
// tangents may be NaN or infinities (KeyEdges). QueryTimes lists the times worth evaluating at: every key time, the
// midpoints, before the first and after the last key, and NaN and the infinities. Packed v4-v6 keys are random bytes
// until the lane that decodes them adds a fill (V4Spec::fill / V6Spec::fill).
//
// Extending: add fields to the specs with defaults that keep the old images byte-identical, and append new parts at
// the end of this file under their own heading.
#include "gmdc_package_fx.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <functional>
#include <limits>
#include <string>
#include <vector>

namespace animfx {

// ---- random numbers (xorshift32; the seed fixes the whole image) ----------------------------------------------------

struct Rng {
    uint32_t s;
    explicit Rng(uint32_t seed) : s(seed ? seed : 0x9e3779b9u) {}
    uint32_t Next()
    {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return s;
    }
    uint32_t Below(uint32_t n) { return n ? Next() % n : 0; }
    float Uniform(float lo, float hi) { return lo + (hi - lo) * float(Next() >> 8) / float(1u << 24); }
    bool Chance(uint32_t percent) { return Below(100) < percent; }
};

// ---- the image block ------------------------------------------------------------------------------------------------

// A fixed-capacity, zeroed block; Alloc never moves it, so pointers written into it stay valid.
struct Image {
    static constexpr size_t kCapacity = 1 << 20;
    std::vector<uint8_t> bytes = std::vector<uint8_t>(kCapacity, 0);
    size_t used = 0;

    uint8_t *Alloc(size_t n, size_t align = 4)
    {
        used = (used + align - 1) & ~(align - 1);
        if (used + n > kCapacity) return nullptr;
        uint8_t *p = bytes.data() + used;
        used += n;
        return p;
    }
    const char *String(const std::string &text)
    {
        char *p = reinterpret_cast<char *>(Alloc(text.size() + 1, 1));
        std::memcpy(p, text.c_str(), text.size() + 1);
        return p;
    }
    void Reset()
    {
        std::fill(bytes.begin(), bytes.begin() + used, uint8_t(0));
        used = 0;
    }
};

template <typename T> inline void Put(uint8_t *at, size_t offset, T value) { std::memcpy(at + offset, &value, sizeof(T)); }
template <typename T> inline T Get(const uint8_t *at, size_t offset)
{
    T v;
    std::memcpy(&v, at + offset, sizeof(T));
    return v;
}

// ---- special float values ---------------------------------------------------------------------------------------------

enum class KeyEdges { None, NaN, Infinities, Both };

inline float Special(Rng &rng, KeyEdges edges)
{
    const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
    switch (edges) {
    case KeyEdges::NaN: return nan;
    case KeyEdges::Infinities: return rng.Chance(50) ? inf : -inf;
    case KeyEdges::Both: return rng.Below(3) == 0 ? nan : rng.Chance(50) ? inf : -inf;
    default: return 0.0f;
    }
}

// ---- v3: the 0x3c element with 16-byte keys {time, value, tangent in, tangent out} ---------------------------------

struct V3Spec {
    uint16_t word8 = 0;
    uint16_t recordIndex = 0;          // +0xa
    std::string name = "root_trans";   // +0x28, length at +0xc
    std::string name2 = "channel";     // +0x2c, length at +0xe
    std::string name3 = "";            // +0x30, length at +0x10 (0 skips the slot 24/25 searches)
    uint32_t id = 0;                   // +0x24 (ReadImage replaces it with a class object)
    uint16_t duration = 30;            // +0x34
    uint8_t flags = 0;                 // +0x36
    std::vector<uint32_t> keyCounts;   // one per component (0, 1 and many are all valid)
    bool repeatTimes = false;          // allow equal neighbouring key times
    KeyEdges edges = KeyEdges::None;   // put specials into values and tangents (about one key in four)
    bool edgeTimes = false;            // also into times (breaks the ascending order on purpose)
};

inline V3Spec RandomV3(Rng &rng)
{
    V3Spec s;
    s.recordIndex = uint16_t(rng.Below(4));
    s.duration = uint16_t(rng.Below(3) == 0 ? rng.Next() : rng.Below(200));
    s.flags = uint8_t(rng.Next());
    s.name3 = rng.Chance(50) ? "target" : "";
    const uint32_t components = 1 + rng.Below(4);
    for (uint32_t c = 0; c < components; ++c) {
        const uint32_t pick = rng.Below(5);
        s.keyCounts.push_back(pick == 0 ? 0 : pick == 1 ? 1 : 2 + rng.Below(12));
    }
    s.repeatTimes = rng.Chance(25);
    s.edges = KeyEdges(rng.Below(4));
    return s;
}

// Fills `count` 16-byte keys at `keys`.
inline void FillV3Keys(uint8_t *keys, uint32_t count, const V3Spec &spec, Rng &rng)
{
    float t = rng.Chance(20) ? 0.0f : rng.Uniform(-5.0f, 5.0f);
    for (uint32_t k = 0; k < count; ++k) {
        float f[4] = {t, rng.Uniform(-10.0f, 10.0f), rng.Uniform(-3.0f, 3.0f), rng.Uniform(-3.0f, 3.0f)};
        if (spec.edges != KeyEdges::None && rng.Chance(25)) f[1 + rng.Below(3)] = Special(rng, spec.edges);
        if (spec.edgeTimes && rng.Chance(15)) f[0] = Special(rng, KeyEdges::Both);
        std::memcpy(keys + 16 * k, f, sizeof(f));
        if (!(spec.repeatTimes && rng.Chance(30))) t += rng.Chance(20) ? 1.0f : rng.Uniform(0.01f, 4.0f);
    }
}

// Builds one v3 element with its strings, component array and keys. +0 and +4 stay zero.
inline uint8_t *BuildV3(Image &img, const V3Spec &spec, Rng &rng)
{
    uint8_t *e = img.Alloc(0x3c);
    Put<uint16_t>(e, 0x8, spec.word8);
    Put<uint16_t>(e, 0xa, spec.recordIndex);
    Put<uint16_t>(e, 0xc, uint16_t(spec.name.size()));
    Put<uint16_t>(e, 0xe, uint16_t(spec.name2.size()));
    Put<uint16_t>(e, 0x10, uint16_t(spec.name3.size()));
    Put<uint32_t>(e, 0x24, spec.id);
    Put<const char *>(e, 0x28, img.String(spec.name));
    Put<const char *>(e, 0x2c, img.String(spec.name2));
    Put<const char *>(e, 0x30, img.String(spec.name3));
    Put<uint16_t>(e, 0x34, spec.duration);
    Put<uint8_t>(e, 0x36, spec.flags);
    Put<uint8_t>(e, 0x37, uint8_t(spec.keyCounts.size()));
    uint8_t *comps = img.Alloc(8 * spec.keyCounts.size() + 8); // never zero-sized
    Put<uint8_t *>(e, 0x38, comps);
    for (size_t c = 0; c < spec.keyCounts.size(); ++c) {
        const uint32_t n = spec.keyCounts[c];
        uint8_t *keys = img.Alloc(16 * size_t(n) + 16, 4);
        FillV3Keys(keys, n, spec, rng);
        Put<uint32_t>(comps, 8 * c, n);
        Put<uint8_t *>(comps, 8 * c + 4, keys);
    }
    return e;
}

// The times worth evaluating a v3 component at: every key time, the midpoints, before and after, NaN and +-inf.
inline std::vector<float> QueryTimes(const uint8_t *element, uint32_t component)
{
    std::vector<float> times;
    const uint8_t *comps = Get<const uint8_t *>(element, 0x38);
    const uint32_t n = Get<uint32_t>(comps, 8 * component);
    const uint8_t *keys = Get<const uint8_t *>(comps, 8 * component + 4);
    for (uint32_t k = 0; k < n; ++k) {
        const float t = Get<float>(keys, 16 * k);
        times.push_back(t);
        if (k + 1 < n) times.push_back(0.5f * (t + Get<float>(keys, 16 * (k + 1))));
    }
    const float first = n ? Get<float>(keys, 0) : 0.0f, last = n ? Get<float>(keys, 16 * (n - 1)) : 0.0f;
    times.push_back(first - 1.0f);
    times.push_back(last + 1.0f);
    times.push_back(std::numeric_limits<float>::quiet_NaN());
    times.push_back(std::numeric_limits<float>::infinity());
    times.push_back(-std::numeric_limits<float>::infinity());
    return times;
}

// ---- v4/v5: the 0x3c element with packed keys ------------------------------------------------------------------------

struct V4Spec {
    V3Spec base;                                   // everything but the components
    struct Comp {
        uint16_t count;
        uint8_t sizeIndex;                         // 0, 1 or 2: 4, 6 or 8 bytes a key
    };
    std::vector<Comp> comps;
    std::function<void(uint8_t *keys, const Comp &, Rng &)> fill; // default: random bytes
};

inline uint8_t *BuildV4(Image &img, const V4Spec &spec, Rng &rng)
{
    V3Spec head = spec.base;
    head.keyCounts.clear();
    uint8_t *e = BuildV3(img, head, rng);
    Put<uint8_t>(e, 0x37, uint8_t(spec.comps.size()));
    uint8_t *comps = img.Alloc(8 * spec.comps.size() + 8);
    Put<uint8_t *>(e, 0x38, comps);
    static const uint32_t kBytes[3] = {4, 6, 8};
    for (size_t c = 0; c < spec.comps.size(); ++c) {
        const V4Spec::Comp &k = spec.comps[c];
        const size_t n = size_t(k.count) * kBytes[k.sizeIndex % 3];
        uint8_t *keys = img.Alloc(n + 8, 4);
        if (spec.fill) spec.fill(keys, k, rng);
        else
            for (size_t i = 0; i < n; ++i) keys[i] = uint8_t(rng.Next());
        Put<uint32_t>(comps, 8 * c, uint32_t(k.count) | uint32_t(k.sizeIndex % 3) << 16);
        Put<uint8_t *>(comps, 8 * c + 4, keys);
    }
    return e;
}

// ---- v6/v7: the 0x18 element -----------------------------------------------------------------------------------------

// Bytes a key for a v6 key type (desc bits 16-20), as ReadImage sizes them; 0 = the type has no data.
inline uint32_t V6KeyBytes(uint32_t type)
{
    switch (type) {
    case 0x0: case 0x4: case 0xc: return 2;
    case 0x1: case 0x5: case 0xd: return 6;
    case 0x2: case 0x6: case 0xe: case 0x11: return 8;
    case 0x10: return 4;
    case 0x12: return 10;
    default: return 0;
    }
}

struct V6Spec {
    uint32_t word8 = 0;
    std::string name = "spine0";   // +0xc
    uint16_t duration = 30;        // flags bits 0-14
    bool bit15 = false, bit16 = false;
    uint8_t vf16Index = 0;         // bits 17-21
    uint8_t vf15Index = 0;         // bits 22-24
    uint8_t vf24Value = 0xf;       // bits 25-28 (0xf reads as -1)
    struct Comp {
        uint16_t count;
        uint8_t type;              // 0-0x1f; 0-0x12 are the ones ReadImage sizes
        bool bit21;
    };
    std::vector<Comp> comps;       // at most 7 (bits 29-31)
    std::function<void(uint8_t *keys, const Comp &, Rng &)> fill;
};

inline uint32_t V6Flags(const V6Spec &s)
{
    return uint32_t(s.duration & 0x7fff) | uint32_t(s.bit15) << 15 | uint32_t(s.bit16) << 16 |
           uint32_t(s.vf16Index & 0x1f) << 17 | uint32_t(s.vf15Index & 7) << 22 | uint32_t(s.vf24Value & 0xf) << 25 |
           uint32_t(s.comps.size() & 7) << 29;
}

inline V6Spec RandomV6(Rng &rng)
{
    V6Spec s;
    s.duration = uint16_t(rng.Next() & 0x7fff);
    s.bit15 = rng.Chance(50);
    s.bit16 = rng.Chance(50);
    s.vf16Index = uint8_t(rng.Below(32));
    s.vf15Index = uint8_t(rng.Below(8));
    s.vf24Value = uint8_t(rng.Below(16));
    const uint32_t n = rng.Below(8);
    for (uint32_t c = 0; c < n; ++c) {
        const uint32_t pick = rng.Below(5);
        s.comps.push_back({uint16_t(pick == 0 ? 0 : pick == 1 ? 1 : 2 + rng.Below(12)), uint8_t(rng.Below(0x13)),
                           rng.Chance(30)});
    }
    return s;
}

inline uint8_t *BuildV6(Image &img, const V6Spec &spec, Rng &rng)
{
    uint8_t *e = img.Alloc(0x18);
    Put<uint32_t>(e, 0x8, spec.word8);
    Put<const char *>(e, 0xc, img.String(spec.name));
    Put<uint32_t>(e, 0x10, V6Flags(spec));
    uint8_t *comps = img.Alloc(8 * spec.comps.size() + 8);
    Put<uint8_t *>(e, 0x14, comps);
    for (size_t c = 0; c < spec.comps.size(); ++c) {
        const V6Spec::Comp &k = spec.comps[c];
        const size_t n = size_t(k.count) * V6KeyBytes(k.type);
        uint8_t *keys = img.Alloc(n + 8, 2);
        if (spec.fill) spec.fill(keys, k, rng);
        else
            for (size_t i = 0; i < n; ++i) keys[i] = uint8_t(rng.Next());
        Put<uint32_t>(comps, 8 * c, uint32_t(k.count) | uint32_t(k.type & 0x1f) << 16 | uint32_t(k.bit21) << 21);
        Put<uint8_t *>(comps, 8 * c + 4, keys);
    }
    return e;
}

// ---- a fake owner ------------------------------------------------------------------------------------------------------

// The element's +4. What the proxies read from it: [+0x1c] a vbtable whose word 1 is the offset of the virtual base
// from +0x1c (slot 6), [+0x48] the channel records (slot 57: + 0x1c * the element's +0xa word), +0x2c the children the
// slot 24/25 searches walk.
struct Owner {
    alignas(8) uint8_t bytes[0x100] = {};
    int32_t vbtable[2] = {0, 0x40};
    Owner() { Put<int32_t *>(bytes, 0x1c, vbtable); }
};

// ---- real resources ---------------------------------------------------------------------------------------------------

constexpr uint32_t kAnimType = 0xfb00791e;

// Reads a 7-bit-length-prefixed string; false past the end.
inline bool SkipString7(const std::vector<uint8_t> &b, size_t &at)
{
    uint32_t n = 0, shift = 0;
    for (;;) {
        if (at >= b.size() || shift > 28) return false;
        const uint8_t c = b[at++];
        n |= uint32_t(c & 0x7f) << shift;
        shift += 7;
        if (c < 0x80) break;
    }
    at += n;
    return at <= b.size();
}

// One ANIM resource's key image: the block's version and the image blob ReadImage would read.
struct AnimBlob {
    uint32_t version = 0;
    std::vector<uint8_t> image;
};

// Parses an ANIM resource file (RCOL with one ANIM block): the block's type info (name, id, version), cSGResource's
// type info and name, the image size and the image. False if it is not one ANIM block or does not parse.
inline bool ParseAnim(const std::vector<uint8_t> &b, AnimBlob &out)
{
    if (b.size() < 12) return false;
    size_t at = 0;
    uint32_t version = 0, links = gmdcfx::Word(b, at);
    at += 4;
    if ((links & 0xffff0000u) == 0xffff0000u) {
        version = links & 0xffff;
        links = gmdcfx::Word(b, at);
        at += 4;
    }
    at += size_t(links) * (version >= 1 ? 16 : 12);
    if (at + 8 > b.size() || gmdcfx::Word(b, at) != 1 || gmdcfx::Word(b, at + 4) != kAnimType) return false;
    at += 8;
    if (!SkipString7(b, at) || at + 8 > b.size()) return false; // "cAnimResourceConst"
    out.version = gmdcfx::Word(b, at + 4);
    at += 8;
    if (!SkipString7(b, at) || at + 8 > b.size()) return false; // "cSGResource"
    at += 8;
    if (!SkipString7(b, at) || at + 4 > b.size()) return false; // the resource name
    const uint32_t size = gmdcfx::Word(b, at);
    at += 4;
    if (size > b.size() - at) return false;
    out.image.assign(b.begin() + at, b.begin() + at + size);
    return true;
}

// Up to `max` ANIM resources from the game copy, in directory order. Empty without local/game (the caller SKIPs).
inline std::vector<AnimBlob> GameAnims(size_t max)
{
    std::vector<AnimBlob> found;
    const std::wstring game = gmdcfx::GameDir();
    if (game.empty()) return found;
    std::error_code ec;
    for (auto it = std::filesystem::recursive_directory_iterator(game, ec);
         !ec && it != std::filesystem::recursive_directory_iterator() && found.size() < max; it.increment(ec)) {
        if (!it->is_regular_file(ec) || it->path().extension() != L".package") continue;
        gmdcfx::Package p;
        if (!p.Load(it->path().wstring())) continue;
        const size_t words = p.entrySize / 4;
        for (size_t e = 0; e * words < p.index.size() && found.size() < max; ++e) {
            const uint32_t *w = &p.index[e * words];
            if (w[0] != kAnimType) continue;
            std::vector<uint8_t> bytes;
            AnimBlob blob;
            if (p.Find(w[0], w[1], w[2], p.entrySize == 24 ? w[3] : 0, bytes) && ParseAnim(bytes, blob))
                found.push_back(std::move(blob));
        }
    }
    return found;
}

} // namespace animfx

// ---- part 2 (lane 261116n): v6 keys with ascending times ------------------------------------------------------------
//
//   spec.fill = animfx::FillV6Keys;   // for BuildV6
//
// Stored times (types 1, 2, 5, 6, 0xd, 0xe: the dword's bits 0-14; 0x11, 0x12: the first word) ascend from a random
// start with steps of 0-60, so repeated times occur; one component in ten gets random times instead. Packed values
// (the dword's bits 15-31), int16 values and scale words are random. Float values (types 0x10-0x12) are ordinary
// numbers or, one in four, a special: quiet or signalling NaN, an infinity, a denormal, -0, or random bits.
namespace animfx {

inline uint32_t V6SpecialFloatBits(Rng &rng)
{
    switch (rng.Below(7)) {
    case 0: return 0x7fc00000u | (rng.Next() & 0x3fffff);        // quiet NaN
    case 1: return 0x7f800001u | (rng.Next() & 0x1fffff);        // signalling NaN
    case 2: return rng.Chance(50) ? 0x7f800000u : 0xff800000u;   // infinities
    case 3: return (rng.Next() & 0x807fffffu) | 1u;              // denormal
    case 4: return 0x80000000u;                                  // -0
    default: return rng.Next();
    }
}

inline uint32_t V6FloatBits(Rng &rng)
{
    if (rng.Chance(25)) return V6SpecialFloatBits(rng);
    const float f = rng.Uniform(-200.0f, 200.0f);
    uint32_t u;
    std::memcpy(&u, &f, sizeof(u));
    return u;
}

inline void FillV6Keys(uint8_t *keys, const V6Spec::Comp &c, Rng &rng)
{
    const uint32_t bytes = V6KeyBytes(c.type);
    const bool randomTimes = rng.Chance(10);
    const bool words = c.type == 0x11 || c.type == 0x12;
    uint32_t time = rng.Below(words ? 300 : 100);
    for (uint32_t i = 0; i < c.count; ++i) {
        uint8_t *const key = keys + size_t(i) * bytes;
        for (uint32_t b = 0; b < bytes; ++b) key[b] = uint8_t(rng.Next());
        const uint32_t t = randomTimes ? rng.Next() : time;
        switch (c.type) {
        case 0x1: case 0x5: case 0xd: case 0x2: case 0x6: case 0xe:
            Put<uint32_t>(key, 0, (Get<uint32_t>(key, 0) & 0xffff8000u) | (t & 0x7fff));
            break;
        case 0x10:
            Put<uint32_t>(key, 0, V6FloatBits(rng));
            break;
        case 0x11: case 0x12:
            Put<uint16_t>(key, 0, uint16_t(t));
            Put<uint32_t>(key, 2, V6FloatBits(rng));
            break;
        default: break;   // int16 values: the random bytes
        }
        time += rng.Chance(20) ? 0 : 1 + rng.Below(60);
    }
}

} // namespace animfx

// ---- part 3 (lane 261116r): v4/v5 keys with ascending times ---------------------------------------------------------
//
//   spec.fill = animfx::FillV4Keys;   // for BuildV4
//   animfx::SetV4Desc(element, c, scaleIndex, sizeIndex, high);   // the bits BuildV4 leaves out
//
// Each key's first dword holds the time in bits 0-14, ascending from a random start with steps of 0-60 (repeats
// occur; one component in ten gets random times instead), and random value bits 15-31 (now and then the extremes
// 0x7fff8000 / 0x80000000 / 0xffff8000). The tangent shorts of 6- and 8-byte keys are random, sometimes 0, 0x7fff or
// 0x8000. The 8 bytes past the last key are random too, so reads one key past the end see nonzero data.
// BuildV4 writes only the count and the size index (0-2) into the descriptor: SetV4Desc sets the scale index (bits
// 18-20), a size index 3 (no stride) and bits 21-31.
namespace animfx {

inline void FillV4Keys(uint8_t *keys, const V4Spec::Comp &c, Rng &rng)
{
    static const uint32_t kBytes[3] = {4, 6, 8};
    const uint32_t bytes = kBytes[c.sizeIndex % 3];
    const bool randomTimes = rng.Chance(10);
    uint32_t time = rng.Below(100);
    for (uint32_t i = 0; i < c.count; ++i) {
        uint8_t *const key = keys + size_t(i) * bytes;
        uint32_t value = rng.Next() & 0xffff8000u;
        if (rng.Chance(5)) value = rng.Chance(50) ? 0x7fff8000u : rng.Chance(50) ? 0x80000000u : 0xffff8000u;
        Put<uint32_t>(key, 0, value | ((randomTimes ? rng.Next() : time) & 0x7fff));
        for (uint32_t b = 4; b < bytes; b += 2) {
            uint16_t tangent = uint16_t(rng.Next());
            if (rng.Chance(5)) tangent = rng.Chance(34) ? 0 : rng.Chance(50) ? 0x7fff : 0x8000;
            Put<uint16_t>(key, b, tangent);
        }
        time += rng.Chance(20) ? 0 : 1 + rng.Below(60);
    }
    for (uint32_t b = 0; b < 8; ++b) keys[size_t(c.count) * bytes + b] = uint8_t(rng.Next());
}

inline void SetV4Desc(uint8_t *element, uint32_t component, uint32_t scaleIndex, uint32_t sizeIndex, uint32_t high)
{
    uint8_t *const comps = Get<uint8_t *>(element, 0x38);
    const uint32_t desc = Get<uint32_t>(comps, 8 * component);
    Put<uint32_t>(comps, 8 * component,
                  (desc & 0xffff) | (sizeIndex & 3) << 16 | (scaleIndex & 7) << 18 | (high & 0xffe00000u));
}

} // namespace animfx

// ---- part 4 (lane 261117c): v5 keys with wide time spans ------------------------------------------------------------
//
//   spec.fill = animfx::FillV5Keys;   // for BuildV4 (v5 elements are built alike; SetV4Desc as for v4)
//
// As FillV4Keys, but the time steps are drawn wide on most components (up to 0x7fff / count, and on one component in
// four steps of 0x2000-0x7fff, wrapping), so a tangent scale word times a span can need more than 24 bits; one
// component in five gets random times. The words at +4 / +6 are tangent scale words: random, half of them with an odd
// 10-bit mantissa of 0x200 or more (whose products with long odd spans round), now and then 0, 0x8000, 0x7fff, 0xffff,
// 0x7c00 or 0xfc00 (a zero mantissa with the largest exponent).
namespace animfx {

inline void FillV5Keys(uint8_t *keys, const V4Spec::Comp &c, Rng &rng)
{
    static const uint32_t kBytes[3] = {4, 6, 8};
    const uint32_t bytes = kBytes[c.sizeIndex % 3];
    const uint32_t pick = rng.Below(20);
    const bool randomTimes = pick < 4;
    const bool longSteps = pick >= 4 && pick < 9;
    const uint32_t maxStep = c.count ? 1 + 0x7fff / c.count : 1;
    uint32_t time = rng.Below(longSteps ? 0x8000 : 100);
    for (uint32_t i = 0; i < c.count; ++i) {
        uint8_t *const key = keys + size_t(i) * bytes;
        uint32_t value = rng.Next() & 0xffff8000u;
        if (rng.Chance(5)) value = rng.Chance(50) ? 0x7fff8000u : rng.Chance(50) ? 0x80000000u : 0xffff8000u;
        Put<uint32_t>(key, 0, value | ((randomTimes ? rng.Next() : time) & 0x7fff));
        for (uint32_t b = 4; b < bytes; b += 2) {
            uint16_t word = uint16_t(rng.Next());
            if (rng.Chance(50)) word = uint16_t((word & 0xfc00u) | 0x201u | (rng.Below(0x100) << 1));
            if (rng.Chance(6)) {
                static const uint16_t kOdd[] = {0, 0x8000, 0x7fff, 0xffff, 0x7c00, 0xfc00};
                word = kOdd[rng.Below(6)];
            }
            Put<uint16_t>(key, b, word);
        }
        if (longSteps) time += 0x2000 + rng.Below(0x6000);
        else time += rng.Chance(20) ? 0 : 1 + rng.Below(maxStep);
    }
    for (uint32_t b = 0; b < 8; ++b) keys[size_t(c.count) * bytes + b] = uint8_t(rng.Next());
}

} // namespace animfx
