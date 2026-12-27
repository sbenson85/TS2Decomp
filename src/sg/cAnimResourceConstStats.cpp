// nGZSceneDBAnim::cAnimResourceConst: the detail-channel test (primary slot 13) and the image's size counts (face slots
// 64 and 65). Lane 261120b (row AN-5b). RVAs 1.18.0.187.
#include "sg/cAnimResourceConst.h"

#include "game/vtable.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/cISharedChannel.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cSGResource.h"

#include <cstring>

namespace nGZSceneDBAnim {

namespace {

// The channel type ids slot 13 knows (cISharedChannel slot 16): two body channel types and the face's.
constexpr uint32_t kBodyChannelType = 0xfb5b3383;
constexpr uint32_t kBodyChannelType2 = 0x9b5b3506;
constexpr uint32_t kFaceChannelType = 0x69c7eb40;

// The names a body / face channel must carry to count as a detail channel (compared without case).
constexpr const char *kBodyDetailNames[] = {
    "r_longsleeve", "r_shortsleeve", "l_longsleeve", "l_shortsleeve", "r_pantsleg", "r_shorts", "l_pantsleg",
    "l_shorts",     "dress",         "ponytail",     "breathe_trans", "r_thumb0",   "r_thumb1", "r_thumb2",
    "r_index0",     "r_index1",      "r_pinky0",     "r_pinky1",      "l_thumb0",   "l_thumb1", "l_thumb2",
    "l_index0",     "l_index1",      "l_pinky0",     "l_pinky1",      "r_toe",      "l_toe",
};
constexpr const char *kFaceDetailNames[] = {
    "r_eye",     "l_eye",     "r_brow",    "l_brow",    "r_scrunch", "l_scrunch", "pinch",   "r_zcorner", "l_zcorner",
    "r_ycorner", "l_ycorner", "r_xcorner", "l_xcorner", "zt_mouth",  "zb_mouth",  "y_mouth", "x_mouth",   "r_growl",
    "l_growl",   "x_nose",    "z_nose",    "y_nose",    "r_cheekpuff", "l_cheekpuff", "t_topgrow",
};
static_assert(sizeof(kBodyDetailNames) / sizeof(kBodyDetailNames[0]) == 27, "body detail names");
static_assert(sizeof(kFaceDetailNames) / sizeof(kFaceDetailNames[0]) == 25, "face detail names");

template <size_t N> bool NamedIn(const char *name, const char *const (&list)[N])
{
    for (const char *entry : list)
        if (_stricmp(name, entry) == 0) return true;
    return false;
}

constexpr uint32_t kFirstSizedVersion = 7; // the type version from which the counts are made (older: 0 / nothing)
constexpr uint32_t kHeaderBytes = 0x40;     // the header before its two names
constexpr uint32_t kRecordBytes = 0x1c;     // image::ChannelRecord
constexpr uint32_t kElementBytes = 0x18;    // image::ElementV6
constexpr uint32_t kElementObjectBytes = 0x3c; // what face slot 65 counts per element (the live channel object)
constexpr uint32_t kChainBytes = 0x46;
constexpr uint32_t kChainLinkBytes = 0x2b;  // per entry of a chain's count word (+0xa)
constexpr uint32_t kEventKeyBytes = 0xe;

const uint8_t *Bytes(const void *p) { return static_cast<const uint8_t *>(p); }
uint16_t Word(const void *p, uint32_t at) { uint16_t v; std::memcpy(&v, Bytes(p) + at, 2); return v; }

uint32_t ComponentCount(uint32_t flags) { return flags >> 29; }

uint32_t KeyBytes(uint32_t desc) { return (desc & 0xffff) * image::KeyBytesV6((desc >> 16) & 0x1f); }

uint32_t ChainLinks(const uint8_t *chains, uint32_t index)
{
    return Word(chains, kChainBytes * index + 0xa) * kChainLinkBytes;
}

} // namespace

// 0xa15ec0 (primary slot 13, ret 4, al): asks the channel its type once and, for a body or face type, its name once.
bool cAnimResourceConst::IsDetailChannel(ifaces::cISharedChannel *channel)
{
    const uint32_t type = channel->ChannelTypeId();
    if (type == kBodyChannelType || type == kBodyChannelType2) return NamedIn(channel->GetName(), kBodyDetailNames);
    if (type == kFaceChannelType) return NamedIn(channel->GetName(), kFaceDetailNames);
    return false;
}

// The resource's type version (the virtual base's slot 4), its name released.
uint32_t cAnimResourceConst::TypeVersion()
{
    const cPersistTypeInfo type = GetTypeInfo();
    const uint32_t version = type.mVersion;
    if (type.mName) type.mName->Release();
    return version;
}

// 0xa10e70 (face slot 64): the bytes the image takes in version 7 and later, 0 without an image or before 7. Header and
// records are read once each; nothing is called past the type version, so only the values matter (wrapping sums).
uint32_t cAnimResourceConst::ImageSize()
{
    if (!mHeader) return 0;
    if (TypeVersion() < kFirstSizedVersion) return 0;

    const image::Header *header = mHeader;
    const uint32_t name1 = Bytes(header)[0xb];
    const uint32_t name2 = header->nameLength;
    const uint32_t records = header->channelCount;
    uint32_t total = name1 + kHeaderBytes + 2 + name2 + ((name1 + name2 - 2) & 3) + records * kRecordBytes;

    uint32_t recordNames = 0, elementNames = 0;
    if (records) {
        const image::ChannelRecord *record = mRecords;
        for (uint32_t i = 0; i < records; ++i, ++record) {
            recordNames += record->nameLength + 1u;
            const uint32_t elements = record->keyChannelCount;
            total += elements * kElementBytes;
            const image::ElementV6 *element = static_cast<const image::ElementV6 *>(record->keyChannels);
            for (uint32_t j = 0; j < elements; ++j, ++element) {
                const uint32_t components = ComponentCount(element->flags);
                total += components * 8;
                elementNames += static_cast<uint32_t>(std::strlen(element->name)) + 1;
                for (uint32_t k = 0; k < components; ++k) total += KeyBytes(element->components[k].desc);
            }
            const uint32_t chains = record->chainCount;
            total += chains * kChainBytes;
            for (uint32_t m = 0; m < chains; ++m) total += ChainLinks(record->chains, m);
        }
    }

    const uint32_t keys = header->eventKeyCount;
    // Each names area padded by its signed remainder (a negative total, past 2^31, pads negatively).
    total += recordNames + static_cast<uint32_t>(static_cast<int32_t>(recordNames) % 4) + elementNames +
             static_cast<uint32_t>(static_cast<int32_t>(elementNames) % 4) + keys * kEventKeyBytes;
    if (keys) {
        const uint8_t *key = mEventKeys;
        for (uint32_t m = 0; m < keys; ++m, key += kEventKeyBytes) total += Word(key, 8) + 1u;
    }
    return total;
}

// 0xa11240 (face slot 65, ret 0x4c): the image's sizes by section, the detail channels' (primary slot 13) apart.
//   a1 header with its names, a2 records, a3 record names, a4 element objects (0x3c each), a5 element names,
//   a6 components, a7 keys, a10 chains, a11 chain links, a12 event keys, a13 event texts; a14-a17 the detail
//   channels' share of a4-a7. a8, a9, a18 and a19 are only zeroed.
// Every out word is written in the original's order and the image re-read where the original re-reads it (the outs may
// point into the image, and the calls may change it): the header at each use, the records pointer per record, a
// record's elements / chains pointers per element / chain, an element's flags at each use.
void cAnimResourceConst::SectionSizes(uint32_t *header, uint32_t *records, uint32_t *recordNames,
                                               uint32_t *elements, uint32_t *elementNames, uint32_t *components,
                                               uint32_t *keys, uint32_t *reserved8, uint32_t *reserved9,
                                               uint32_t *chains, uint32_t *chainLinks, uint32_t *eventKeys,
                                               uint32_t *eventTexts, uint32_t *detailElements,
                                               uint32_t *detailNames, uint32_t *detailComponents,
                                               uint32_t *detailKeys, uint32_t *reserved18, uint32_t *reserved19)
{
    *header = 0;
    *records = 0;
    *recordNames = 0;
    *elements = 0;
    *elementNames = 0;
    *components = 0;
    *keys = 0;
    *reserved8 = 0;
    *reserved9 = 0;
    *chains = 0;
    *chainLinks = 0;
    *detailElements = 0;
    *detailNames = 0;
    *detailComponents = 0;
    *detailKeys = 0;
    *reserved18 = 0;
    *reserved19 = 0;

    if (!mHeader) return;
    if (TypeVersion() < kFirstSizedVersion) return;
    GetName(); // asked and not used

    *header = kHeaderBytes;
    const uint32_t withName1 = Bytes(mHeader)[0xb] + kHeaderBytes + 1;
    *header = withName1;
    *header = mHeader->nameLength + 1u + withName1;
    *records = mHeader->channelCount * kRecordBytes;

    for (int32_t i = 0; i < static_cast<int32_t>(mHeader->channelCount); ++i) {
        image::ChannelRecord *const record = &mRecords[i];
        *recordNames += record->nameLength + 1u;
        for (int32_t j = 0; j < static_cast<int32_t>(record->keyChannelCount); ++j) {
            image::ElementV6 *const element = static_cast<image::ElementV6 *>(record->keyChannels) + j;
            ifaces::cISharedChannel *const shared = As<ifaces::cISharedChannel>(element);
            shared->ChannelTypeId(); // asked and not used
            const bool detail = IsDetailChannel(shared);
            *elements += kElementObjectBytes;
            if (detail) {
                *detailElements += kElementObjectBytes;
                const uint32_t bytes = ComponentCount(element->flags) * 8;
                *components += bytes;
                *detailComponents += bytes;
                const uint32_t name = static_cast<uint32_t>(std::strlen(element->name)) + 1;
                *elementNames += name;
                *detailNames += name;
            } else {
                *components += ComponentCount(element->flags) * 8;
                *elementNames += static_cast<uint32_t>(std::strlen(element->name)) + 1;
            }
            for (uint32_t k = 0; k < ComponentCount(element->flags); ++k) {
                const uint32_t bytes = KeyBytes(element->components[k].desc);
                *keys += bytes;
                if (detail) *detailKeys += bytes;
            }
        }
        *chains += record->chainCount * kChainBytes;
        for (int32_t m = 0; m < static_cast<int32_t>(record->chainCount); ++m)
            *chainLinks += ChainLinks(record->chains, static_cast<uint32_t>(m));
    }

    *eventKeys = 0;
    *eventTexts = 0;
    *eventKeys += mHeader->eventKeyCount * kEventKeyBytes;
    for (int32_t m = 0; m < static_cast<int32_t>(mHeader->eventKeyCount); ++m)
        *eventTexts += Word(mEventKeys, kEventKeyBytes * static_cast<uint32_t>(m) + 8) + 1u;
}

} // namespace nGZSceneDBAnim
