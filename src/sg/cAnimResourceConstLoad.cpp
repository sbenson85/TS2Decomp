// nGZSceneDBAnim::cAnimResourceConst::ReadImage (0xa16630, lane 261120a, row AN-5a): reads the ANIM key image into
// one block and lays it out in place (src/sg/AnimKeyImage.h, docs/subsystems/animation.md section 3). RVAs are
// 1.18.0.187.
#include "sg/cAnimResourceConst.h"

#include "game/vtable.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/cIGZCOM.h"
#include "ifaces/cIGZPersistReader.h"
#include "rz/StaticGetters.h"
#include "sg/AnimChannels.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cAnimTargetConstProxy.h"
#include "sg/cEventChannelConstProxy.h"
#include "sg/cIKChainConstProxy.h"
#include "sg/cIKTargetConstProxy.h"
#include "sg/cSGResource.h"
#include "sg/cSharedChannelCubicKeysConstProxy.h"
#include "sg/cSharedChannelCubicKeysConstProxy2.h"
#include "sg/cSharedChannelCubicKeysConstProxy3.h"
#include "sg/cSharedChannelCubicKeysConstProxy4.h"

#include <cstring>
#include <emmintrin.h>
#include <new>

namespace nGZSceneDBAnim {

namespace {

constexpr uint32_t kChannelIid = 0x5b016a10;      // what a v3-v5 element's id (+0x24) is translated to
constexpr uint32_t kChainIid = 0xc8ee76bf;        // what an IK chain's class id is translated to
constexpr float kBytesToKB = 0.0009765625f;       // 1 / 1024 (0xd9f444)
constexpr float kHalf = 0.5f;                     // 0xd9c694
constexpr uint32_t kRemapVersion = 7;             // images below it get their 12-bit id remapped
constexpr uint32_t kRecordStride = sizeof(image::ChannelRecord);
constexpr uint32_t kElementV3Stride = sizeof(image::ElementV3);
constexpr uint32_t kElementV6Stride = sizeof(image::ElementV6);
constexpr uint32_t kEventKeyStride = 0xe;         // cEventKeyConst in the image
constexpr uint32_t kEventKeyTextOffset = 0xa;     // its text pointer
constexpr uint32_t kEventKeyLengthOffset = 8;     // its text length (word)

// v4 / v5 bytes per key by desc bits 16-17: the 3-entry table, and the switch default (0) for index 3.
constexpr uint32_t KeyBytesV4V5(uint32_t index)
{
    return index == 0 ? 4 : index == 1 ? 6 : index == 2 ? 8 : 0;
}

template <typename T> T Load(const uint8_t *p)
{
    T value;
    std::memcpy(&value, p, sizeof(T));
    return value;
}

template <typename T> void Store(uint8_t *p, T value)
{
    std::memcpy(p, &value, sizeof(T));
}

// The image size in KB, rounded: the size as a double (unsigned), to single (MXCSR rounding), times 1/1024 plus a
// half in single precision, truncated to 64 bits (_ftol3) and kept to 32.
uint32_t SizeInKB(uint32_t size)
{
    const float bytes = static_cast<float>(static_cast<double>(size));
    const float kb = _mm_cvtss_f32(_mm_add_ss(_mm_mul_ss(_mm_set_ss(bytes), _mm_set_ss(kBytesToKB)), _mm_set_ss(kHalf)));
    return static_cast<uint32_t>(static_cast<int64_t>(kb));
}

// The remainder the original adds after each string block (signed % 4 of the running byte count).
int32_t Remainder4(uint32_t sum)
{
    return static_cast<int32_t>(sum) % 4;
}

image::ElementV3 *ElementV3At(image::ChannelRecord *record, int32_t index)
{
    return reinterpret_cast<image::ElementV3 *>(static_cast<uint8_t *>(record->keyChannels) +
                                                kElementV3Stride * index);
}

image::ElementV6 *ElementV6At(image::ChannelRecord *record, int32_t index)
{
    return reinterpret_cast<image::ElementV6 *>(static_cast<uint8_t *>(record->keyChannels) +
                                                kElementV6Stride * index);
}

// Releases the type record's name when ReadImage ends, normally or by unwinding.
struct TypeNameGuard {
    cPersistTypeInfo *type;
    ~TypeNameGuard()
    {
        if (type->mName) type->mName->Release();
    }
};

} // namespace

// 0xa16630 (this = object + 0x58, ret 4). The version is the type record's (a dword: 0-2 lay out nothing past the
// names, 3-5 the 0x3c elements, 6 and up the 0x18 ones).
void cAnimResourceConst::Read(ifaces::cIGZPersistReader *reader)
{
    cAnimResourceConst *const object = this;
    cPersistTypeInfo type;
    reader->ReadTypeInfo(&type);
    TypeNameGuard guard{&type};
    cSGResource::Read(reader);

    const uint32_t size = reader->GetUint32();
    const uint32_t kb = SizeInKB(size);
    object->mSizeKB = kb ? kb : 1;
    uint8_t *const block = new uint8_t[size];
    reader->GetVoid(block, size);
    object->mBlock = block;
    object->mHeader = reinterpret_cast<image::Header *>(block);
    if (object->mHeader->version == 0) object->mHeader->version = static_cast<uint8_t>(type.mVersion);
    const uint32_t version = type.mVersion;

    if (version < kRemapVersion) {
        // The 12-bit id in flags bits 12-23 moves down from bits 16-23 (the old layout), then ids from 0xb are
        // shifted by 0x59 and ids from 0x1e by 0xaa.
        const uint32_t old = object->mHeader->flags;
        object->mHeader->flags = ((old >> 4) & 0xff000) | (old & 0xff000fff);
        const uint32_t flags = object->mHeader->flags;
        const uint32_t id = flags & 0xfff000;
        uint32_t moved = 0;
        bool remap = true;
        if (id >= 0x1e000) {
            moved = (flags & 0xfffff000) + 0xaa000;
        } else if (id >= 0xb000) {
            moved = (flags & 0xfffff000) + 0x59000;
        } else {
            remap = false;
        }
        if (remap) object->mHeader->flags = ((moved ^ flags) & 0xfff000) ^ flags;
    }

    // The header: its event channel, owner and two strings.
    ::new (&object->mHeader->eventChannel) cEventChannelConstProxy;
    object->mHeader->eventChannel.mOwner = object;
    object->mHeader->name = reinterpret_cast<const char *>(object->mHeader) + sizeof(image::Header);
    {
        image::Header *const header = object->mHeader;
        const uint32_t firstLength = header->FirstNameLength();
        header->name2 = header->name + firstLength + 1;
    }

    // The target records, 4-aligned after the strings (by the original's own formula).
    uint8_t *cursor;
    {
        image::Header *const header = object->mHeader;
        const uint32_t firstLength = header->FirstNameLength();
        const uint32_t secondLength = header->nameLength;
        cursor = reinterpret_cast<uint8_t *>(const_cast<char *>(header->name2)) + secondLength + 1 +
                 ((firstLength - 2 + secondLength) & 3);
    }
    object->mRecords = reinterpret_cast<image::ChannelRecord *>(cursor);
    for (int32_t i = 0; i < object->mHeader->channelCount; ++i) {
        ::new (cursor) cAnimTargetConstProxy;
        reinterpret_cast<image::ChannelRecord *>(cursor)->owner = object;
        cursor += kRecordStride;
    }

    // The records' names.
    uint32_t sum = 0;
    for (int32_t i = 0; i < object->mHeader->channelCount; ++i) {
        image::ChannelRecord *const record = object->mRecords + i;
        record->name = reinterpret_cast<const char *>(cursor);
        const uint32_t length = record->nameLength;
        cursor += length + 1;
        sum += length + 1;
    }
    cursor += Remainder4(sum);

    // The key-channel elements (none below version 3: the cursor is null from here on).
    if (version < 3) cursor = nullptr;
    for (int32_t i = 0; i < object->mHeader->channelCount; ++i) {
        image::ChannelRecord *const record = object->mRecords + i;
        if (version >= 3) record->keyChannels = cursor;
        for (int32_t j = 0; j < record->keyChannelCount; ++j) {
            if (version >= 3 && version <= 5) {
                if (version == 3) {
                    reinterpret_cast<cSharedChannelCubicKeysConstProxy *>(cursor)->PlaceVTable();
                } else if (version == 4) {
                    reinterpret_cast<cSharedChannelCubicKeysConstProxy2 *>(cursor)->PlaceVTable();
                } else {
                    reinterpret_cast<cSharedChannelCubicKeysConstProxy3 *>(cursor)->PlaceVTable();
                }
                image::ElementV3 *const element = reinterpret_cast<image::ElementV3 *>(cursor);
                element->owner = object;
                void *translated = nullptr;
                GZCOM()->GetClassObject(element->id, kChannelIid, &translated);
                element->channel = translated;
                cursor += kElementV3Stride;
            } else if (version >= 6) {
                reinterpret_cast<cSharedChannelCubicKeysConstProxy4 *>(cursor)->PlaceVTable();
                reinterpret_cast<image::ElementV6 *>(cursor)->owner = object;
                cursor += kElementV6Stride;
            }
        }
    }

    // The elements' names (3 per v3-v5 element at +0x28 / +0x2c / +0x30, 1 per v6+ element at +0xc).
    sum = 0;
    for (int32_t i = 0; i < object->mHeader->channelCount; ++i) {
        image::ChannelRecord *const record = object->mRecords + i;
        for (int32_t j = 0; j < record->keyChannelCount; ++j) {
            if (version >= 3 && version <= 5) {
                image::ElementV3 *const element = ElementV3At(record, j);
                const uint32_t length0 = element->nameLength;
                const char *const first = reinterpret_cast<const char *>(cursor);
                const uint32_t length1 = element->name2Length;
                element->name2 = first + length0 + 1;
                element->name = first;
                const uint32_t length2 = element->name3Length;
                element->name3 = element->name2 + length1 + 1;
                cursor = reinterpret_cast<uint8_t *>(const_cast<char *>(element->name3)) + length2 + 1;
                sum += length2 + length1 + length0 + 3;
            } else if (version >= 6) {
                ElementV6At(record, j)->name = reinterpret_cast<const char *>(cursor);
                const uint32_t length = static_cast<uint32_t>(std::strlen(reinterpret_cast<const char *>(cursor)));
                cursor += length + 1;
                sum += length + 1;
            }
        }
    }
    cursor += Remainder4(sum);

    // The component arrays (8 bytes per component). Below version 3 the key cursor is null.
    if (version < 3) cursor = nullptr;
    // The local the IK chains' GetClassObject writes through: before the key pass it holds the record count
    // (the component pass's counter); the key pass sets it to 0, or to the element for v5, per element.
    union {
        uint32_t word;
        void *ptr;
    } strategy{0};
    for (int32_t i = 0; i < object->mHeader->channelCount; ++i) {
        image::ChannelRecord *const record = object->mRecords + i;
        for (int32_t j = 0; j < record->keyChannelCount; ++j) {
            if (version >= 3 && version <= 5) {
                image::ElementV3 *const element = ElementV3At(record, j);
                element->components = reinterpret_cast<image::Component *>(cursor);
                cursor += element->componentCount * sizeof(image::Component);
            } else if (version >= 6) {
                image::ElementV6 *const element = ElementV6At(record, j);
                element->components = reinterpret_cast<image::Component *>(cursor);
                cursor += (element->flags >> 29) * sizeof(image::Component);
            }
        }
        strategy.word = static_cast<uint32_t>(i + 1);
    }

    // The keys.
    for (int32_t i = 0; i < object->mHeader->channelCount; ++i) {
        image::ChannelRecord *const record = object->mRecords + i;
        for (int32_t j = 0; j < record->keyChannelCount; ++j) {
            strategy.ptr = nullptr;
            int32_t count = 0;
            image::ElementV3 *elementV3 = nullptr;
            image::ElementV6 *elementV6 = nullptr;
            if (version >= 3 && version <= 5) {
                elementV3 = ElementV3At(record, j);
                if (version == 5) strategy.ptr = elementV3;
                count = elementV3->componentCount;
            } else if (version >= 6) {
                elementV6 = ElementV6At(record, j);
                count = static_cast<int32_t>(elementV6->flags >> 29);
            }
            for (int32_t k = 0; k < count; ++k) {
                uint32_t bytes = 0;
                if (elementV3) {
                    elementV3->components[k].keys = cursor;
                    const uint32_t desc = elementV3->components[k].desc;
                    bytes = version == 3 ? desc << 4 : (desc & 0xffff) * KeyBytesV4V5((desc >> 16) & 3);
                } else {
                    elementV6->components[k].keys = cursor;
                    const uint32_t desc = elementV6->components[k].desc;
                    bytes = (desc & 0xffff) * image::KeyBytesV6((desc >> 16) & 0x1f);
                }
                cursor += bytes;
            }
        }
    }

    // The IK chains. ORIGINAL-BUG: the word GetClassObject writes through is never reset, so a chain whose id the
    // director declines (it leaves the word alone) gets the previous chain's object, or for the first such chain the
    // key pass's leftover (0, the last v5 element's address, or the record count when no record has elements).
    for (int32_t i = 0; i < object->mHeader->channelCount; ++i) {
        image::ChannelRecord *const record = object->mRecords + i;
        record->chains = cursor;
        for (int32_t j = 0; j < record->chainCount; ++j) {
            auto *const chain = ::new (cursor) cIKChainConstProxy;
            chain->mOwner = object;
            GZCOM()->GetClassObject(chain->mRefClassId, kChainIid, &strategy.ptr);
            chain->mRef = strategy.ptr;
            cursor += sizeof(cIKChainConstProxy);
        }
    }

    // The IK targets, after each chain in turn.
    for (int32_t i = 0; i < object->mHeader->channelCount; ++i) {
        image::ChannelRecord *const record = object->mRecords + i;
        for (int32_t j = 0; j < record->chainCount; ++j) {
            cIKChainConstProxy *const chain = reinterpret_cast<cIKChainConstProxy *>(record->chains) + j;
            chain->mTargets = reinterpret_cast<cIKTargetConstProxy *>(cursor);
            for (int32_t t = 0; t < chain->mTargetCount; ++t) {
                auto *const target = ::new (cursor) cIKTargetConstProxy;
                target->mOwner = object;
                cursor += sizeof(cIKTargetConstProxy);
            }
        }
    }

    // The event keys, then their texts.
    object->mEventKeys = cursor;
    for (int32_t i = 0; i < object->mHeader->eventKeyCount; ++i) {
        ::new (cursor) cEventKeyConst();
        cursor += kEventKeyStride;
    }
    for (int32_t i = 0; i < object->mHeader->eventKeyCount; ++i) {
        uint8_t *const key = object->mEventKeys + kEventKeyStride * i;
        Store<uint8_t *>(key + kEventKeyTextOffset, cursor);
        cursor += Load<uint16_t>(object->mEventKeys + kEventKeyStride * i + kEventKeyLengthOffset) + 1;
    }
}

} // namespace nGZSceneDBAnim
