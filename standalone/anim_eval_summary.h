// The canonical summary of a decoded animation resource and of its channels evaluated: what anim_eval prints and what
// the acceptance difftest (tests/anim_eval_acceptance.cpp) computes for the original's objects and ours, so the three
// can be compared as text.
//
// One line, `H<n>:<h> T<n>:<h> C<n>:<h> K<n>:<h> I<n>:<h> E<n>:<h> V<n>:<h> all:<h>`: per section a count and a 64-bit
// FNV-1a hash (16 hex digits) of the section's serialisation, then the hash of the seven section hashes.
//  - H the resource's own fields (count: its version-7 image size): key, names, kind, rates, length, flags, sizes.
//  - T targets: name, kind, channel and chain counts, the lookups that should find the target again.
//  - C channels: name, CRCs, type, duration, flags, IK chain reference, the lookups that should find it again.
//  - K keys: time, value and both tangents of every key of every component.
//  - I IK chains: names and CRCs, flags, the strategy object's identity, and each chain's targets.
//  - E event keys: time, value and name.
//  - V evaluated values, at kSampleFractions of the resource's length: per component slots 56 (Evaluate), 55 (Hermite)
//    and 54 (EvaluateRange), then the channel's composed value (slot 18, Apply: three angles become a quaternion).
//    Count: the floats hashed.
// Serialisation: integers as 4 little-endian bytes, a text as its length then its bytes (a null one as 0xffffffff),
// floats as their IEEE-754 bit patterns (no rounding, no tolerance). A pointer is never hashed: objects are named by
// their index.
//
// Everything is asked through the interfaces, so the same code walks the original's objects and ours.
#pragma once

#include "game/vtable.h"
#include "sg/cAnimResourceConst.h"
#include "sg/cChannelData.h"
#include "sg/cEventChannel.h"
#include "sg/cIAnimTarget.h"
#include "sg/cIKChain.h"
#include "sg/cIKTarget.h"
#include "sg/cSharedChannelCubicKeys.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace animsum {

using namespace nGZSceneDBAnim;

constexpr float kSampleFractions[] = {0.0f, 0.25f, 0.5f, 0.75f, 1.0f};
constexpr uint32_t kMaxKeyChannels = 4; // a component list: one to four curves

struct Hash {
    uint64_t h = 0xcbf29ce484222325ull;
    void Bytes(const void *p, size_t n)
    {
        const auto *b = static_cast<const uint8_t *>(p);
        for (size_t i = 0; i < n; ++i) h = (h ^ b[i]) * 0x100000001b3ull;
    }
    void U32(uint32_t v)
    {
        const uint8_t b[4] = {uint8_t(v), uint8_t(v >> 8), uint8_t(v >> 16), uint8_t(v >> 24)};
        Bytes(b, 4);
    }
    void F(float f)
    {
        uint32_t u;
        std::memcpy(&u, &f, 4);
        U32(u);
    }
    void Text(const char *s)
    {
        if (s == nullptr) {
            U32(0xffffffffu);
            return;
        }
        const size_t n = std::strlen(s);
        U32(uint32_t(n));
        Bytes(s, n);
    }
};

struct Summary {
    enum Section { kHeader, kTargets, kChannels, kKeys, kChains, kEvents, kValues, kSections };
    static constexpr char kNames[kSections + 1] = "HTCKIEV";
    uint32_t counts[kSections] = {};
    uint64_t hashes[kSections] = {};
    uint64_t all = 0;

    std::string Line() const
    {
        std::string out;
        char part[48];
        for (int i = 0; i < kSections; ++i) {
            std::snprintf(part, sizeof(part), "%c%u:%016llx ", kNames[i], unsigned(counts[i]),
                          static_cast<unsigned long long>(hashes[i]));
            out += part;
        }
        std::snprintf(part, sizeof(part), "all:%016llx", static_cast<unsigned long long>(all));
        return out + part;
    }
};

// A package's animations together, for its `total` line.
struct Totals {
    uint32_t resources = 0, failed = 0;
    uint64_t counts[Summary::kSections] = {};
    uint64_t all = 0; // the sum of every resource's `all`: the same in any order

    void Add(const Summary &summary)
    {
        ++resources;
        for (int i = 0; i < Summary::kSections; ++i) counts[i] += summary.counts[i];
        all += summary.all;
    }

    std::string Line() const
    {
        char part[48];
        std::snprintf(part, sizeof(part), "total %u resources, %u failed:", unsigned(resources), unsigned(failed));
        std::string out = part;
        for (int i = 0; i < Summary::kSections; ++i) {
            std::snprintf(part, sizeof(part), " %c%llu", Summary::kNames[i], static_cast<unsigned long long>(counts[i]));
            out += part;
        }
        std::snprintf(part, sizeof(part), " all:%016llx", static_cast<unsigned long long>(all));
        return out + part;
    }
};

inline cIAnimTarget *TargetAt(cIAnimResourceConst &anim, uint32_t index)
{
    return As<cIAnimTarget>(anim.GetTargetConst(index));
}

// Every shipped channel is one of cubic keys (the only kind an animation image holds).
inline cISharedChannelCubicKeys *ChannelAt(cIAnimTarget &target, uint32_t index)
{
    return static_cast<cISharedChannelCubicKeys *>(target.ChannelsAtConst(index));
}

inline cIChannelType *TypeOf(cISharedChannel &channel)
{
    return As<cIChannelType>(channel.GetTarget());
}

// The channel's composed value at `time`, as a playing animation asks for it. `ids` holds the key each component was
// last found at, from one sample to the next.
inline std::vector<float> Compose(cISharedChannel &channel, cIChannelData &data, float time, int32_t *ids, bool *done)
{
    cIChannelType *const type = TypeOf(channel);
    if (data.GetType() != type) data.SetType(type);
    *done = (channel.Apply(time, ids, &data) & 0xff) != 0; // the strategy's bool
    std::vector<float> values(type->Count());
    for (uint32_t i = 0; i < values.size(); ++i) values[i] = data.GetValue(i);
    return values;
}

class Summarizer {
public:
    Summarizer(cIAnimResourceConst &anim, cIChannelData &data) : mAnim(anim), mData(data) {}

    Summary Run()
    {
        Header();
        Events();
        const uint32_t targets = mAnim.TargetCount();
        mSummary.counts[Summary::kTargets] = targets;
        for (uint32_t t = 0; t < targets; ++t) Target(t);

        Hash all;
        for (int i = 0; i < Summary::kSections; ++i) {
            mSummary.hashes[i] = mHashes[i].h;
            all.U32(uint32_t(mHashes[i].h));
            all.U32(uint32_t(mHashes[i].h >> 32));
        }
        mSummary.all = all.h;
        return mSummary;
    }

private:
    Hash &In(Summary::Section section) { return mHashes[section]; }

    void Header()
    {
        Hash &h = In(Summary::kHeader);
        mSummary.counts[Summary::kHeader] = mAnim.ImageSize();
        h.U32(mAnim.ImageSize());
        uint32_t key[2] = {};
        mAnim.InstanceAndResource(key);
        h.U32(key[0]);
        h.U32(key[1]);
        h.Text(mAnim.NameText());
        h.Text(mAnim.PropertyText());
        h.U32(mAnim.Kind());
        for (float f : {mAnim.Word0AsFloat(), mAnim.RecordFloat1C(), mAnim.Rate(), mAnim.PhaseFraction(),
                        mAnim.Length(), mAnim.RecordFloat2C(), mAnim.Phase(0), mAnim.Phase(1), mAnim.Time(),
                        mAnim.TurnAngle(), mAnim.RecordFloat38(), mAnim.RecordFloat3C()})
            h.F(f);
        h.U32(mAnim.RecordField8Bits8To11());
        h.U32(mAnim.HeaderFlagBit0());
        h.U32(mAnim.HeaderFlagBit1());
        h.U32(uint32_t(mAnim.CountValidTargets()));
        h.U32(mAnim.SizeKB());
        uint32_t s[19] = {};
        mAnim.SectionSizes(&s[0], &s[1], &s[2], &s[3], &s[4], &s[5], &s[6], &s[7], &s[8], &s[9], &s[10], &s[11],
                           &s[12], &s[13], &s[14], &s[15], &s[16], &s[17], &s[18]);
        for (uint32_t size : s) h.U32(size);
    }

    void Events()
    {
        Hash &h = In(Summary::kEvents);
        auto &events = *static_cast<cIEventChannel *>(mAnim.EventChannelConst());
        const uint32_t count = events.Count();
        mSummary.counts[Summary::kEvents] = count;
        for (uint32_t i = 0; i < count; ++i) {
            auto &key = *static_cast<cIEventKey *>(events.GetAt(i));
            h.F(key.GetTime());
            h.U32(uint32_t(key.GetValue()));
            h.Text(key.GetName());
        }
        for (float fraction : kSampleFractions) {
            h.U32(events.FirstAfter(fraction * mAnim.Length(), 0));
            h.U32(events.FirstAtOrAfter(fraction * mAnim.Length(), 0));
        }
    }

    void Target(uint32_t index)
    {
        cIAnimTarget &target = *TargetAt(mAnim, index);
        Hash &h = In(Summary::kTargets);
        const uint32_t channels = target.ChannelsCount(), chains = target.ChainsCount();
        h.Text(target.NameText());
        h.U32(target.Kind());
        h.U32(target.IsValidKind());
        h.U32(channels);
        h.U32(chains);
        h.U32(uint32_t(mAnim.TargetIndex(&target)));
        h.U32(uint32_t(mAnim.TargetIndex(mAnim.FindTargetByKindConst(target.Kind(), 0))));
        h.U32(uint32_t(mAnim.CountTargetsOfKind(target.Kind())));

        mSummary.counts[Summary::kChannels] += channels;
        for (uint32_t c = 0; c < channels; ++c) {
            cISharedChannelCubicKeys &channel = *ChannelAt(target, c);
            Channel(target, c, channel);
            Values(channel);
        }
        mSummary.counts[Summary::kChains] += chains;
        for (uint32_t c = 0; c < chains; ++c) Chain(target, *target.ChainsAtConst(c));
    }

    void Channel(cIAnimTarget &target, uint32_t index, cISharedChannelCubicKeys &channel)
    {
        Hash &h = In(Summary::kChannels);
        h.Text(channel.GetName());
        h.U32(channel.GetNameCrc());
        h.U32(channel.GetSwappedNameCrc());
        h.Text(channel.GetText());
        h.U32(uint32_t(channel.FindTextIndex()));
        h.U32(channel.ChannelTypeId());
        h.F(channel.Duration());
        h.U32(uint8_t(channel.ReplacesBase())); // a byte answer: the original leaves the rest of the register unset
        h.U32(channel.GetFlag());
        h.U32(channel.IsConstant());
        h.U32(uint32_t(target.ChannelIndex(&channel)));
        h.U32(uint32_t(target.ChannelIndex(target.FindChannelConst(channel.GetNameCrc(), channel.ChannelTypeId()))));
        h.U32(target.ChannelFreeOfChains(index));
        h.U32(target.ChannelInAnyChain(index));
        cIChannelType &type = *TypeOf(channel);
        h.U32(type.ComponentCount());
        h.U32(type.Count());
        h.U32(uint32_t(type.KeyChannelCount()));

        Hash &keys = In(Summary::kKeys);
        for (uint32_t i = 0; i < uint32_t(type.KeyChannelCount()); ++i) {
            const uint32_t count = uint32_t(channel.KeyCount(i));
            mSummary.counts[Summary::kKeys] += count;
            keys.U32(count);
            for (uint32_t k = 0; k < count; ++k) {
                float value = 0.0f, in = 0.0f, out = 0.0f;
                const float time = channel.GetKey(k, i, &value, &in, &out);
                for (float f : {time, value, in, out, channel.KeyTime(k, i), channel.KeyValue(k, i)}) keys.F(f);
            }
        }
    }

    void Values(cISharedChannelCubicKeys &channel)
    {
        Hash &h = In(Summary::kValues);
        const auto add = [&](float f) {
            h.F(f);
            ++mSummary.counts[Summary::kValues];
        };
        const uint32_t curves = uint32_t(TypeOf(channel)->KeyChannelCount());
        int32_t ids[kMaxKeyChannels] = {};
        uint32_t starts[kMaxKeyChannels] = {};
        float previous = 0.0f;
        for (float fraction : kSampleFractions) {
            const float time = fraction * mAnim.Length();
            for (uint32_t i = 0; i < curves && i < kMaxKeyChannels; ++i) {
                int32_t key = 0;
                float value = 0.0f, slope = 0.0f, before = 0.0f;
                h.U32(channel.Evaluate(time, &key, i, &value));
                h.U32(uint32_t(key));
                add(value);
                key = 0;
                h.U32(channel.Hermite(time, &key, i, &value, &slope));
                h.U32(uint32_t(key));
                add(value);
                add(slope);
                channel.EvaluateRange(previous, time, time, &starts[i], i, &before, &value);
                h.U32(starts[i]);
                add(before);
                add(value);
            }
            bool done = false;
            for (float f : Compose(channel, mData, time, ids, &done)) add(f);
            h.U32(done);
            h.U32(mData.GetFlag());
            previous = time;
        }
    }

    void Chain(cIAnimTarget &target, cIIKChain &chain)
    {
        Hash &h = In(Summary::kChains);
        for (const char *text : {chain.GetName(), chain.GetSwappedName(), chain.GetName3(), chain.GetSwappedName3(),
                                 chain.GetName5(), chain.GetSwappedName5(), chain.GetName7(), chain.GetName8(),
                                 chain.GetName9()})
            h.Text(text);
        for (uint32_t crc : {chain.GetNameCrc(), chain.GetSwappedNameCrc(), chain.GetName3Crc(), chain.GetName5Crc(),
                             chain.GetSwappedName3Crc(), chain.GetSwappedName5Crc(), chain.GetName7Crc(),
                             chain.GetName8Crc(), chain.GetSwappedName8Crc(), chain.GetName9Crc()})
            h.U32(crc);
        h.U32(uint32_t(target.ChainIndex(&chain)));
        h.U32(uint32_t(target.ChainIndex(target.FindChainByNameCrcConst(chain.GetNameCrc()))));
        h.U32(Strategy(chain.GetRef()));
        const uint32_t targets = chain.GetTargetCount();
        h.U32(targets);
        for (uint32_t i = 0; i < targets; ++i) {
            cIIKTarget &end = *chain.GetTargetAtConst(i);
            h.U32(end.GetFlag());
            for (const char *text : {end.GetName(), end.GetSwappedName(), end.GetName3(), end.GetName4(),
                                     end.GetName5(), end.GetName6()})
                h.Text(text);
            for (uint32_t crc : {end.GetCrc1(), end.GetCrc2(), end.GetCrc3(), end.GetCrc4(), end.GetCrc5(),
                                 end.GetCrc6()})
                h.U32(crc);
            h.U32(uint32_t(chain.IndexOfTarget(&end)));
        }
    }

    // A chain's strategy object, by the order the chains first name each: 0 is none. (Chains can share one: a chain
    // whose class the director does not know keeps the previous chain's.)
    uint32_t Strategy(const void *strategy)
    {
        if (strategy == nullptr) return 0;
        for (size_t i = 0; i < mStrategies.size(); ++i)
            if (mStrategies[i] == strategy) return uint32_t(i + 1);
        mStrategies.push_back(strategy);
        return uint32_t(mStrategies.size());
    }

    cIAnimResourceConst &mAnim;
    cIChannelData &mData;
    Summary mSummary;
    Hash mHashes[Summary::kSections];
    std::vector<const void *> mStrategies;
};

// `data` is a channel data object of the same side as `anim`, for the composed values.
inline Summary Summarize(cIAnimResourceConst &anim, cIChannelData &data) { return Summarizer(anim, data).Run(); }

} // namespace animsum
