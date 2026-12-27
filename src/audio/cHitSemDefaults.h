#pragma once
// The two sound environment models cHitMan makes itself (RTTI names): how a HIT track's registers (gz/HitRegisters.h) become the
// registers of the channel that plays its sound. 0x2c bytes each, /O1. RVAs 1.18.0.187. Lane 261223zf.
//
// One face, cHitSem's (vtables 0xe81888 and 0xe818b8, 8 slots). Both are members of cHitMan (audio/cHitMan.h) and nothing else
// makes one: so they are not counted, and every one of them carries our vtable.
#include "misc/ClassesRound3.h"

class cHitSem2dDefault : public cHitSem {
public:
    static constexpr uint32_t kVTable = 0xe81888;

    cHitSem2dDefault(); // 0xb2cf0c
    uint32_t AddRef() override { return 1; }  // folded 0x886f4
    uint32_t Release() override { return 1; } // folded 0x886f4
    bool Update(cIGZSndRegisterSet *track, cIGZSndRegisterSet *channel) override;     // 5, 0xb37e0f
    bool Initialize(cIGZSndRegisterSet *track, cIGZSndRegisterSet *channel) override; // 6, 0xb37c29
    // slot 7 is the deleting destructor 0xb2d270
};
static_assert(sizeof(cHitSem2dDefault) == 0x2c, "cHitMan +0xc4");

class cHitSem3dDefault : public cHitSem {
public:
    static constexpr uint32_t kVTable = 0xe818b8;

    cHitSem3dDefault(); // 0xb2cf34
    uint32_t AddRef() override { return 1; }  // folded 0x886f4
    uint32_t Release() override { return 1; } // folded 0x886f4
    bool Update(cIGZSndRegisterSet *track, cIGZSndRegisterSet *channel) override;     // 5, 0xb37e9e: false for one set as both
    bool Initialize(cIGZSndRegisterSet *track, cIGZSndRegisterSet *channel) override; // 6, 0xb37cfe
    // slot 7 is the deleting destructor 0xb2d295
};
static_assert(sizeof(cHitSem3dDefault) == 0x2c, "cHitMan +0xf0");
