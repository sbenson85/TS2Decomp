// nGZSceneDBAnim::cAnimResourceConst::BuildFromSource (0xa12640), phase P4 (0xa12c20-0xa1311b; lane 261120g, rows
// AN-5g to AN-5i): one target's record (cAnimTargetConstProxy), the channels it keeps and each kept channel's head
// (cSharedChannelCubicKeysConstProxy4). The source's targets (a cIAnimTarget: cAnimTarget's 37 slots) and their
// channels (a cISharedChannel: cSharedChannel's slots) are called through their interfaces.
#include "sg/cAnimResourceConstBuild.h"

#include "game/vtable.h"
#include "sg/ChannelTypeTable.h"
#include "sg/SGLocalString.h"
#include "sg/cAnimResourceConst.h"
#include "sg/cAnimTargetConstProxy.h"
#include "sg/cChannelUberSampling.h" // uber::X87Rounding, X87Result, X87Div (and fenv_access on)
#include "ifaces/cIAnimTarget.h"
#include "sg/cSharedChannel.h"
#include "sg/cSharedChannelCubicKeysConstProxy4.h"

#include <cstring>
#include <emmintrin.h>
#include <new>
#include <vector>

namespace nGZSceneDBAnim {

namespace {

using build::ArraySize;

constexpr uint32_t kRecordSize = 0x1c;
constexpr uint32_t kHeadSize = 0x18;
constexpr float kMaxFrames = 32767.0f;      // 0xe1b310: the 15 bits of the head's frame count
constexpr float kFramesPerSecond = 30.0f;   // 0xdb50c8 (the error's frame count: the source's length in ms)
constexpr float kMsPerSecond = 1000.0f;     // 0xda4568
constexpr char kTooLongFormat[] = "animation %s is too long (%d frames) (max = %d)"; // 0xe6677c
constexpr int32_t kTooLongMax = 0x3d7;      // the format's max (as the original passes it)

int32_t Truncate(float x) { return _mm_cvtt_ss2si(_mm_set_ss(x)); }

// ---- a target (cIAnimTarget, the source's slot 21 answer) ----
ifaces::cIAnimTarget *Target(cIAnimResource *source, int32_t index)
{
    // the source face's GetTargetConst
    return source->GetTargetConst(static_cast<uint32_t>(index));
}
uint32_t TargetKind(ifaces::cIAnimTarget *target) { return target->Kind(); } // ax kept
// never null here: the original takes its length unchecked
const char *TargetName(ifaces::cIAnimTarget *target) { return target->NameText(); }
int32_t TargetChannelCount(ifaces::cIAnimTarget *target) { return static_cast<int32_t>(target->ChannelsCount()); }
int32_t TargetChainCount(ifaces::cIAnimTarget *target) { return static_cast<int32_t>(target->ChainsCount()); }
// the channel `index` (uncounted; the generated view of the target answers it untyped)
cISharedChannel *TargetChannel(ifaces::cIAnimTarget *target, int32_t index)
{
    return static_cast<cISharedChannel *>(target->ChannelsAtConst(static_cast<uint32_t>(index)));
}

// ---- a channel (cISharedChannel, the target's slot 13 answer) ----
// A channel reference held for one step (released when it ends, also by an exception).
struct HeldChannel {
    // void *: BuildChannelKeys may put the director's cubic keys in the channel's place.
    void *channel = nullptr;
    HeldChannel() = default;
    HeldChannel(const HeldChannel &) = delete;
    HeldChannel &operator=(const HeldChannel &) = delete;
    ~HeldChannel()
    {
        if (channel) static_cast<cISharedChannel *>(channel)->Release();
    }
};

// 0xa2db40: the index of a word in the 31-entry channel word table (0x1f when absent).
uint32_t TableIndex31(uint32_t word) { return ChannelWordIndex(word); }

} // namespace

// One channel's head (0xa12e88-0xa1311b): the proxy's vtable, the owner, slot 21's word, the name's copy and the flags.
uint32_t cAnimResourceConst::BuildChannelHead(cIAnimResource *source, cIGZString *sink, cISharedChannel *channel,
                                              uint8_t *out, bool &result)
{
    auto *const head = reinterpret_cast<cSharedChannelCubicKeysConstProxy4 *>(out)->PlaceVTable();
    head->owner = this;
    head->nameCrc = channel->GetNameCrc();
    // the name's copy: its length from a second ask, the copy from a third (strncpy of a null name copies nothing)
    size_t length = 0;
    if (channel->GetName()) length = std::strlen(channel->GetName());
    char *const copy = new char[length + 1];
    head->name = copy;
    std::strncpy(copy, channel->GetName(), length);
    copy[length] = 0;

    // the frame count (truncated, its low word kept), then asked again for the limit check
    const uint32_t frames = static_cast<uint16_t>(Truncate(channel->Duration()));
    if (channel->Duration() > kMaxFrames) {
        nTSSG::SGLocalString text;
        // the source's length in ms as frames: x87 steps (st0 * 30 / 1000, then a float), truncated
        const float sourceLength = source->Word0AsFloat();
        int32_t sourceFrames;
        {
            uber::X87Rounding rounding;
            const double scaled =
                uber::X87Div(uber::X87Result(double(sourceLength) * kFramesPerSecond), kMsPerSecond);
            sourceFrames = Truncate(static_cast<float>(scaled));
        }
        text.value.Sprintf(kTooLongFormat, source->GetName(), sourceFrames, kTooLongMax);
        // the error sink (BuildFromSource's third argument) is a cIGZString: it is given the message (unguarded).
        // Inferred from the call (one const char * at slot 4) and its use; no caller of BuildFromSource is known.
        sink->FromChar(text.value.Data());
        result = false;
    }

    // the flags, each field merged into the stored word in turn: bits 0-14 the frames, 15 and 16 slots
    // 27 and 28 (the low byte of each answer)
    head->flags = (head->flags & ~0x7fffu) | (frames & 0x7fffu);
    head->flags = (head->flags & ~0x8000u) |
        (uint32_t(static_cast<uint8_t>(channel->ReplacesBase())) << 15 & 0x8000u);
    head->flags = (head->flags & ~0x10000u) |
        (uint32_t(static_cast<uint8_t>(channel->GetFlag())) << 16 & 0x10000u);
    const uint32_t a = channel->ChannelTypeId();
    const ifaces::cIChannelType *const b = channel->GetTarget();
    const int32_t c = channel->FindTextIndex();
    // bits 17-21: slot 16's word's index (stored at once); bits 22-24 slot 15's type index and 25-28 slot 24's value
    // (0xf for a negative one), stored together
    head->flags = (head->flags & ~0x3e0000u) | (TableIndex31(a) << 17 & 0x3e0000u);
    uint32_t flags =
        (head->flags & ~0x1c00000u) | (ChannelTypeIndex(reinterpret_cast<const cIChannelType *>(b)) << 22 & 0x1c00000u);
    flags = c < 0 ? flags | 0x1e000000u : (flags & ~0x1e000000u) | (uint32_t(c) << 25 & 0x1e000000u);
    head->flags = flags;
    return a;
}

// One target (0xa12c20-0xa15c36).
void cAnimResourceConst::BuildTarget(cIAnimResource *source, uint8_t flag, cIGZString *sink, float sourceLength, int32_t index,
                                          bool &result)
{
    ifaces::cIAnimTarget *const target = Target(source, index);
    auto *const record =
        ::new (reinterpret_cast<uint8_t *>(mRecords) + uint32_t(index) * kRecordSize) cAnimTargetConstProxy;
    record->mOwner = this;
    record->mKind = static_cast<uint16_t>(TargetKind(target));
    // the name's copy: its length from the first ask (no null check), the copy from a second
    const size_t length = std::strlen(TargetName(target));
    record->mNameLength = static_cast<uint16_t>(length);
    char *const name = new char[length + 1];
    record->mName = name;
    std::strncpy(name, TargetName(target), length);
    name[length] = 0;
    record->mSmallChannels = 1;
    const int32_t channels = TargetChannelCount(target);
    const int32_t chains = TargetChainCount(target);

    // the channels kept: flag 0 keeps those the object's slot 13 does not answer true for (each held while asked;
    // its slot 19 is asked first, unguarded), any other flag every one
    std::vector<int32_t> kept;
    int32_t keptCount = channels;
    if (flag == 0) {
        for (int32_t j = 0; j < channels; ++j) {
            HeldChannel held;
            cISharedChannel *const channel = TargetChannel(target, j);
            if (channel) channel->AddRef();
            held.channel = channel;
            channel->GetName();
            // receiver: the object's primary vtable, slot 13 (IsDetailChannel, al)
            if (!IsDetailChannel(As<ifaces::cISharedChannel>(channel))) kept.push_back(j);
        }
        keptCount = static_cast<int32_t>(kept.size());
    }

    record->mChannels = new uint8_t[ArraySize(uint32_t(keptCount), kHeadSize, 0)];
    record->mChannelCount = static_cast<uint16_t>(keptCount);
    for (int32_t k = 0; k < keptCount; ++k) {
        HeldChannel held;
        cISharedChannel *const channel = TargetChannel(target, flag ? k : kept[size_t(k)]);
        if (channel) {
            channel->AddRef();
            held.channel = channel;
        }
        channel->GetName(); // asked once, the answer unused (unguarded)
        uint8_t *const out = record->mChannels + uint32_t(k) * kHeadSize;
        const uint32_t type = BuildChannelHead(source, sink, channel, out, result);
        BuildChannelKeys(held.channel, out, sourceLength, type);
    }

    BuildChains(target, index, chains, reinterpret_cast<uint8_t *>(record));
}

} // namespace nGZSceneDBAnim
