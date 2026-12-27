#pragma once
// cTSSoundInfo (COM class 0x1c03c383): the name of one of an object's sounds, by its number in the object's package. The Play
// Sound primitive (src/simantics/PrimT17.cpp) looks its sounds up through one. 0x2c bytes, /O1. RVAs are 1.18.0.187;
// docs/subsystems/audio.md.
//
// One face, cITSSoundInfo (vtable 0xe9193c, 10 slots).
#include "gz/cIGZUnknown.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>

class cITSObjectFileRef;

class cITSSoundInfo : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x1c03c382;
    virtual bool Load(cITSObjectFileRef *file, int32_t id) = 0; // 3: the sound with the number; false when the file has none
    // Nothing in the game calls slot 4 (src/, tests/ and standalone/ searched by the interface's and the slot's name).
    virtual bool UnidentifiedSlot4(uint32_t) = 0; // 4: the only class answers a folded false (0x18a7a0)
    virtual bool GetName(cIGZString *out) = 0;    // 5
    virtual void SetName(const cIGZString &name) = 0; // 6
    virtual int32_t GetId() = 0;                  // 7
    virtual void SetId(int32_t id) = 0;           // 8
    virtual ~cITSSoundInfo() = default;           // 9
};

class cTSSoundInfo : public cITSSoundInfo {
public:
    cTSSoundInfo();           // 0xc0a199
    ~cTSSoundInfo() override; // 0xc0a1b8; deleting 0xc0a1cd
    static cTSSoundInfo *__cdecl Create(); // 0xc0a1ec

    bool QueryInterface(uint32_t riid, void **out) override; // 0xc0a383
    uint32_t AddRef() override { return ++mRefCount; }       // folded 0x148fb0
    uint32_t Release() override;                             // folded 0x1ee2f0

    bool Load(cITSObjectFileRef *file, int32_t id) override;                 // 0xc0a211
    bool UnidentifiedSlot4(uint32_t) override { return false; }              // folded 0x18a7a0
    bool GetName(cIGZString *out) override;                                  // 0xc0a36d
    void SetName(const cIGZString &name) override { mName.Copy(name); }      // folded 0x7b1c75
    int32_t GetId() override { return mId; }                                 // folded 0x46390
    void SetId(int32_t id) override { mId = id; }                            // folded 0x14a260

    uint32_t mRefCount = 0; // +4
    int32_t mId = 0;        // +8 DEVIATION(init): 0xc0a199 leaves it unwritten until the first Load
    cRZString mName;        // +0xc
};
static_assert(sizeof(cTSSoundInfo) == 0x2c, "new 0x2c in Create");
static_assert(offsetof(cTSSoundInfo, mId) == 8 && offsetof(cTSSoundInfo, mName) == 0xc);
