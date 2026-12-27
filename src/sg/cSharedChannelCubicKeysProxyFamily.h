#pragma once
#include "sg/AnimKeyImage.h"

#include <cstdint>

// The cSharedChannelCubicKeysConstProxy family's shared bodies (lane 261117e, row AN-1g2 part 2): slots whose one body
// the v3, v4 and v5 key proxies (vtables 0xe67fd0, 0xe680e4, 0xe68200) and, for slots 0, 17 and 55, the v6 proxy
// (0xe68324) all point at, and that no other vtable, stub or code references (docs/verification.md row 29: hooked,
// tested through every referencing class's table). The v3 to v5 elements share the head of image::ElementV3 that the
// layout slots read (+4 owner, +0xa record index, +0xe / +0x10 string lengths, +0x2c / +0x30 strings, +0x34 duration,
// +0x36 flags). Slot 6 (shared_vf_a29850) is folded with cEventChannelConstProxy, cIKTargetConstProxy and cIKChain:
// not here.
namespace nGZSceneDBAnim {

class cIIKChain; // sg/cIKChain.h

class cINameSinkView {
public:
    virtual void UnidentifiedSlot0() = 0; virtual void UnidentifiedSlot1() = 0; virtual void UnidentifiedSlot2() = 0;
    virtual uint32_t CopyName(const char *text, uint32_t length) = 0; // slot 3
};

class cSharedChannelCubicKeysProxyFamily : public image::ElementV3 {
public:
    bool QueryInterface(uint32_t riid, void **ppv);                              // slot 0, 0xa2a080 (all four)
    // ApplyCached (cISharedChannel slot 17). All four ConstProxy classes share the body 0xa299c0; each forwards (time, a, b, c)
    // to the channel type's handler for this element and passes its answer on.
    uint32_t ApplyCached(float time, uint32_t a, uint32_t b, uint32_t c);   // slot 17, 0xa299c0 (all four)
    uint32_t CopySwappedNameTo(cINameSinkView *sink);                            // slot 20, 0xa2a040 (v3-v5)
    int32_t FindRecordIndex();                                                   // slot 24, 0xa29e30 (v3-v5)
    cIIKChain *FindRecord();                                                     // slot 25, 0xa29d80 (v3-v5)
    float Duration();                                                            // slot 26, 0xa29a00 (v3-v5)
    bool Flag();                                                                 // slot 27, 0xa29f70 (v3-v5)
    bool Hermite(float time, int32_t *index, uint32_t component, float *value,
                 float *slope);                                                  // slot 55, 0xa29a30 (all four)
    image::ChannelRecord *Record();                                              // slot 57, 0xa29960 (v3-v5)
};

} // namespace nGZSceneDBAnim
