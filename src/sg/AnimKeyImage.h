#pragma once
// The packed ANIM key image (resource type 0xfb00791e), as cAnimResourceConst::ReadImage (0xa16630) lays it out
// after reading the blob into one operator new[] block. The image is used in place: ReadImage constructs the
// const proxies in it and fixes up the internal pointers, so every proxy below *is* image memory, not a copy.
// Facts from the binary (lane 261116l); the order of the blocks is in docs/subsystems/animation.md section 3.
//
// Versions: ReadImage accepts 3..7. Only v6 (13,207 resources) and v7 (19,187) ship with the game (39 packages
// counted under local/game); v3/v4/v5 come only from custom or old content, so the 0x3c element and proxies 1..3
// never ran in our in-game runs.
#include "sg/cEventChannelConstProxy.h"

#include <cstddef>
#include <cstdint>

namespace nGZSceneDBAnim::image {

// Image header, at the start of the block (0x40 bytes; the first channel name follows at +0x40).
struct Header {
    // +0: the length in ticks (cIAnimResource slot 36), truncated to 16 bits; 0xa11190 reads it back as a float.
    uint16_t lengthTicks;
    uint16_t channelCount;     // +2: cAnimTargetConstProxy records that follow
    uint16_t eventKeyCount;    // +4: cEventKeyConst entries (0xe bytes each) at the end
    uint8_t nameLength;        // +6: length of the second header string (at +0x18), NUL not counted
    uint8_t version;           // +7: written by ReadImage from the TypeInfo version when zero
    uint32_t flags;            // +8: bits 12-23 a 12-bit id that ReadImage remaps when the version is below 7;
                               //     the top byte (+0xb) is the length of the first header string (at +0x14)
    uint32_t FirstNameLength() const { return flags >> 24; }
    // +0xc: the embedded event channel (constructor 0xa29320); its owner is the resource object.
    cEventChannelConstProxy eventChannel; // +0xc
    const char* name;          // +0x14: = header + 0x40
    const char* name2;         // +0x18: = name + byte[+0xb] + 1
    // +0x1c..+0x3f: not touched by ReadImage; BuildHeaderFields fills them from the source resource's getters
    // +0x1c: an angle added to the rig's or request's own (cActiveAnimSkeletalStep, cActiveAnimIKUpdate).
    float headingOffset;
    float rate;                // +0x20
    float phaseFraction;       // +0x24
    float duration;            // +0x28
    // UNKNOWN: +0x2c, copied from the source resource (slot 42); only its getter reads it in the checked code
    float mUnidentified2C;
    float time;                // +0x30
    // +0x34: how far the animation turns the Sim (Phase 0xa163b0 takes its octant; cActiveAnimLoco measures straightness from it)
    float turnAngle;
    // +0x38: the body scale the animation was made at: cChannelUber divides the actor's scale by it (default 1).
    float authoredScale;
    // +0x3c: for the IK base bone, the side of 0 the scaled component is grown on (cChannelUberSamplers; default -1).
    float growthSide;
};
static_assert(sizeof(Header) == 0x40);
static_assert(offsetof(Header, eventChannel) == 0xc && offsetof(Header, name) == 0x14);
static_assert(offsetof(Header, headingOffset) == 0x1c && offsetof(Header, turnAngle) == 0x34 &&
              offsetof(Header, growthSide) == 0x3c);

// One channel record (cAnimTargetConstProxy, constructor 0xa326e0), 0x1c bytes, stride 0x1c, 4-aligned after the
// header strings.
struct ChannelRecord {
    void* vtable;              // +0
    void* owner;               // +4
    uint8_t unknown8[2];       // +8
    uint16_t keyChannelCount;  // +0xa: key-channel elements that belong to this record
    uint8_t chainCount;        // +0xc: IK chains (0x46 bytes each) that belong to this record
    uint8_t mSmallChannels;    // +0xd: nonzero: the channels are version 6's small elements (cAnimTargetConstProxy::ChannelsAt)
    uint16_t nameLength;       // +0xe
    void* keyChannels;         // +0x10: this record's first key-channel element
    uint8_t* chains;           // +0x14: this record's first IK chain (cIKChainConstProxy, stride 0x46)
    const char* name;          // +0x18: NUL-terminated, after all the records
};
static_assert(sizeof(ChannelRecord) == 0x1c);

// One component of a key channel (both element kinds): a descriptor and a pointer to its keys.
struct Component {
    uint32_t desc;             // v3: the key count. v4/v5: bits 0-15 count, bits 16-17 key size index {4,6,8}.
                               // v6+: bits 0-15 count, bits 16-20 key type (KeyBytesV6), bit 21 a flag (Proxy4 vf53)
    void* keys;                // +4
};
static_assert(sizeof(Component) == 8);

// v3/v4/v5 key-channel element: 0x3c bytes (cSharedChannelCubicKeysConstProxy, Proxy2, Proxy3).
struct ElementV3 {
    void* vtable;              // +0
    void* owner;               // +4: the cAnimResourceConst (ReadImage's this - 0x58)
    uint16_t unknown8;         // +8
    uint16_t recordIndex;      // +0xa: slot 57 returns owner+0x48's records + 0x1c * this
    uint16_t nameLength;       // +0xc: lengths of the three strings at +0x28/+0x2c/+0x30
    uint16_t name2Length;      // +0xe
    uint16_t name3Length;      // +0x10: also guards the slot 24/25 searches (0 = no search)
    uint8_t proxyState[0x12];  // +0x12: the const proxies' fields up to +0x23 (constant bits, name CRCs, target word)
    union {
        uint32_t id;               // +0x24: class id before ReadImage
        void* channel;             // +0x24: translated by ReadImage through GetClassObject(id, 0x5b016a10)
    };
    const char* name;          // +0x28
    const char* name2;         // +0x2c: slot 20 hands it out with name2Length
    const char* name3;         // +0x30: slot 24/25 search key
    uint16_t duration;         // +0x34: slot 26 returns it as a float
    uint8_t flags;             // +0x36: bit 0 = slot 27
    uint8_t componentCount;    // +0x37
    Component* components;     // +0x38
};
static_assert(sizeof(ElementV3) == 0x3c);

// v3 key (cSharedChannelCubicKeysConstProxy): 16 bytes, the data size is count << 4.
struct KeyV3 {
    float time;
    float value;
    float tangentIn;
    float tangentOut;
};
static_assert(sizeof(KeyV3) == 0x10);

// v6/v7 key-channel element: 0x18 bytes (cSharedChannelCubicKeysConstProxy4).
struct ElementV6 {
    void* vtable;              // +0
    void* owner;               // +4
    uint32_t unknown8;         // +8
    const char* name;          // +0xc: NUL-terminated, after the elements
    uint32_t flags;            // +0x10: bits 0-14 duration (slot 26, as a float); bit 15 slot 27; bit 16 (byte +0x12
                               //   bit 0) slot 28; bits 17-21 vf16 table index; bits 22-24 vf15 table index;
                               //   bits 25-28 vf24 (0xf = -1); bits 29-31 component count
    Component* components;     // +0x14
};
static_assert(sizeof(ElementV6) == 0x18);

// Bytes per key for a v6+ component, by the 5-bit type in desc bits 16-20 (ReadImage's size switch); 0 = no data.
constexpr uint32_t KeyBytesV6(uint32_t type) {
    switch (type) {
    case 0x0: case 0x4: case 0xc: return 2;
    case 0x1: case 0x5: case 0xd: return 6;
    case 0x2: case 0x6: case 0xe: case 0x11: return 8;
    case 0x10: return 4;
    case 0x12: return 10;
    default: return 0;
    }
}

// Bytes per key for a v4/v5 component, by desc bits 16-17 (ReadImage indexes a 3-entry table {4,6,8}; index 3 reads
// past it, so images never use it). The proxies' readers use this; ReadImage's own index 3 reads the zero after the
// table (src/sg/cAnimResourceConstLoad.cpp keeps that).
constexpr uint32_t KeyBytesV4(uint32_t sizeIndex) {
    return sizeIndex == 0 ? 4 : sizeIndex == 1 ? 6 : 8;
}

}  // namespace nGZSceneDBAnim::image
