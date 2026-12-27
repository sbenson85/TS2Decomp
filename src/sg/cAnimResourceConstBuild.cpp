// nGZSceneDBAnim::cAnimResourceConst::BuildFromSource (0xa12640, face slot 62; lane 261120f, rows AN-5g to AN-5i):
// the entry and phases P1-P3 (the header, its names, the event keys, the header floats and flags). The source's face
// (cIAnimResource) is called by slot: cAnimResource's own bodies behind most of these slots are field getters nobody
// has named yet (src/sg/cAnimResource.h); each call says what it is for. Not in effect yet: see the header.
#include "sg/cAnimResourceConstBuild.h"

#include "game/vtable.h"
#include "sg/AnimChannels.h"
#include "sg/AnimKeyImage.h"
#include "sg/cAnimResourceConst.h"
#include "sg/cEventChannel.h"
#include "sg/cEventChannelConstProxy.h"
#include "sg/cEventKey.h"

#include <cstring>
#include <emmintrin.h>
#include <new>

namespace nGZSceneDBAnim {

namespace {

// ---- the source (BuildFromSource's first argument: a cIAnimResource face) ----
// The event channel (a cIEventChannel, or null for none). Asked again before each use.
void *SourceEventChannel(cIAnimResource *source) { return source->EventChannelConst(); }
// The name and the second name (C strings, or null).
const char *SourceNameText(cIAnimResource *source) { return source->NameText(); }
const char *SecondText(cIAnimResource *source) { return source->PropertyText(); }

// The source's secondary (its cISGResource virtual base, through the face's vbptr at +4, word 1): GetName, asked once
// at the start and not used.
void TouchName(cIAnimResource *source) { source->GetName(); }

// An event channel's key count and key; a source event key's time, its signed word (only ax is kept) and its text.
int32_t EventCount(void *channel)
{
    return static_cast<int32_t>(static_cast<cIEventChannel *>(channel)->Count());
}
void *EventKey(void *channel, int32_t index)
{
    return static_cast<cIEventChannel *>(channel)->GetAt(static_cast<uint32_t>(index));
}
float EventTime(void *key) { return static_cast<cIEventKey *>(key)->GetTime(); }
uint16_t EventWord(void *key) { return static_cast<uint16_t>(static_cast<cIEventKey *>(key)->GetValue()); }
const char *EventText(void *key) { return static_cast<cIEventKey *>(key)->GetName(); }

using build::ArraySize;

// A float truncated to an int as cvttss2si does (0x80000000 for a NaN or an out-of-range value).
int32_t Truncate(float x) { return _mm_cvtt_ss2si(_mm_set_ss(x)); }

constexpr uint32_t kHeaderSize = 0x40;
constexpr uint8_t kImageVersion = 7;
constexpr uint32_t kEventKeySize = 0xe;
constexpr uint32_t kRecordSize = 0x1c;

} // namespace

// P1 (0xa12640-0xa127a0). Every header field is reached through the object's +0x44 again after each call (the
// original re-reads it), and the names' lengths go to the byte fields before their copies are allocated.
void cAnimResourceConst::BuildHeaderNames(cIAnimResource *source)
{
    TouchName(source);
    // operator new, not new[]: the old header is not freed, the new one not cleared
    mHeader = static_cast<image::Header *>(::operator new(kHeaderSize));
    mHeader->version = kImageVersion;

    // the name: its length in the flags' top byte (+0xb, truncated to a byte), its copy at +0x14
    if (const char *const name = SourceNameText(source)) {
        const size_t length = std::strlen(name);
        reinterpret_cast<uint8_t *>(&mHeader->flags)[3] = static_cast<uint8_t>(length);
        char *const copy = new char[length + 1];
        mHeader->name = copy;
        std::strncpy(copy, name, length);
        copy[length] = 0;
    } else {
        reinterpret_cast<uint8_t *>(&mHeader->flags)[3] = 0;
        mHeader->name = nullptr;
    }
    // the second name: its length at +6, its copy at +0x18
    if (const char *const name = SecondText(source)) {
        const size_t length = std::strlen(name);
        mHeader->nameLength = static_cast<uint8_t>(length);
        char *const copy = new char[length + 1];
        mHeader->name2 = copy;
        std::strncpy(copy, name, length);
        copy[length] = 0;
    } else {
        mHeader->nameLength = 0;
        mHeader->name2 = nullptr;
    }
}

// P2 (0xa127a2-0xa1291f): the event keys, a cEventKeyConst array behind a count cookie (new[] of n * 0xe + 4, both
// steps saturating; the eh vector constructor's work: each key's vtable). The channel is asked again for each key.
void cAnimResourceConst::BuildEvents(cIAnimResource *source)
{
    if (!SourceEventChannel(source)) {
        mHeader->eventKeyCount = 0;
        mEventKeys = nullptr;
        return;
    }
    const int32_t count = EventCount(SourceEventChannel(source));
    mHeader->eventKeyCount = static_cast<uint16_t>(count);
    // (an operator new[] that answers null leaves no keys; a throwing one throws through)
    uint8_t *const block = static_cast<uint8_t *>(::operator new[](ArraySize(static_cast<uint32_t>(count), kEventKeySize, 4)));
    uint8_t *keys = nullptr;
    if (block) {
        std::memcpy(block, &count, sizeof(count));
        keys = block + 4;
        for (uint32_t i = 0; i < static_cast<uint32_t>(count); ++i)
            ::new (keys + i * kEventKeySize) cEventKeyConst();
    }
    mEventKeys = keys;

    for (int32_t i = 0; i < count; ++i) {
        void *const key = EventKey(SourceEventChannel(source), i);
        cEventKeyConst *const out = reinterpret_cast<cEventKeyConst *>(mEventKeys + i * kEventKeySize);
        // the time truncated (fistp under a chop control word: the source's float, so cvttss2si's answer), low word
        out->time_ = static_cast<uint16_t>(Truncate(EventTime(key)));
        out->value_ = static_cast<int16_t>(EventWord(key));
        const char *const text = EventText(key);
        const size_t length = text ? std::strlen(text) : 0;
        // the text's length at +8, its copy at +0xa (unaligned; strncpy of a null text copies nothing)
        std::memcpy(out->nameLengthBytes_, &length, 2);
        char *const copy = new char[length + 1];
        std::memcpy(out->namePtrBytes_, &copy, 4);
        std::strncpy(copy, text, length);
        copy[length] = 0;
    }
}

// P3 (0xa1291f-0xa12ab9): the event channel proxy embedded at the header's +0xc, the header's word 0 and floats, and
// the flag bits.
float cAnimResourceConst::BuildHeaderFields(cIAnimResource *source, uint8_t flag)
{
    auto *const channel = ::new (&mHeader->eventChannel) cEventChannelConstProxy;
    channel->mOwner = this;

    // slot 36: a float stored truncated in the header's first word
    const float length = source->Word0AsFloat();
    mHeader->lengthTicks = static_cast<uint16_t>(Truncate(length));
    // slots 37, 39-42, 44-47: the header floats at +0x1c..+0x3c (slots 38 and 43 are not asked)
    mHeader->headingOffset = source->RecordFloat1C();
    mHeader->rate = source->Rate();
    mHeader->phaseFraction = source->PhaseFraction();
    mHeader->duration = source->Length();
    mHeader->mUnidentified2C = source->RecordFloat2C();
    mHeader->time = source->Time();
    mHeader->turnAngle = source->TurnAngle();
    mHeader->authoredScale = source->RecordFloat38();
    mHeader->growthSide = source->RecordFloat3C();

    // flags: bits 12-23 slot 38's id, bits 8-11 slot 48's, bits 3-7 cleared, bit 0 slot 53's al
    const uint32_t id = source->Kind();
    mHeader->flags = (mHeader->flags & ~0xfff000u) | ((id << 12) & 0xfff000u);
    const uint32_t kind = source->RecordField8Bits8To11();
    mHeader->flags = (mHeader->flags & ~0xf00u) | ((kind << 8) & 0xf00u);
    mHeader->flags &= 0xffffff07u;
    const uint8_t bit0 = source->HeaderFlagBit0();
    mHeader->flags = (mHeader->flags & ~1u) | (bit0 & 1u);
    // ORIGINAL-BUG: 0xa12a82: the flag byte is ORed in whole from bit 2 (bit 2 cleared first, bits 3-9 not), so a
    // flag above 1 also sets bits 3-9 (bits 8 and 9 overlap slot 48's field).
    mHeader->flags = (mHeader->flags & ~4u) | (uint32_t(flag) << 2);
    const uint8_t bit1 = source->HeaderFlagBit1();
    mHeader->flags = (mHeader->flags & ~2u) | ((uint32_t(bit1) << 1) & 2u);
    return length;
}

bool cAnimResourceConst::BuildFromSource(cIAnimResource *source, uint8_t flag, cIGZString *sink)
{
    BuildHeaderNames(source);
    BuildEvents(source);
    const float length = BuildHeaderFields(source, flag);

    // slot 51: the target count; the records' array (new[] of count * 0x1c, saturating; not cleared)
    const int32_t count = source->TargetCount();
    mRecords =
        reinterpret_cast<image::ChannelRecord *>(new uint8_t[ArraySize(static_cast<uint32_t>(count), kRecordSize, 0)]);
    mHeader->channelCount = static_cast<uint16_t>(count);
    // the result: cleared by a channel with too many frames (the sink is told), the build goes on
    bool result = true;
    for (int32_t i = 0; i < count; ++i) BuildTarget(source, flag, sink, length, i, result);
    return result;
}

} // namespace nGZSceneDBAnim
