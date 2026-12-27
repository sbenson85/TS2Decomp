#pragma once
// cTSLot and cTSLotStats (RVAs 1.18.0.187; world-lot WL-P2a): the active lot object (CLSID 0x484f5553 'HOUS') and the
// stats snapshot returned by GetLotStats. Standalone-shape polymorphic C++ classes with compiler-emitted vtables.
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZSerializable.h"
#include "gz/cIGZUnknown.h"
#include "rz/MessageIdSet.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>

class cIGZString;

// cITSLotStats (interface id 0x1aa13888): snapshot of lot metrics returned by cITSLot::GetLotStats.
// Original vtable 0xdcb708 (20 slots).
class cITSLotStats : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x1aa13888;

    virtual uint32_t GetUnidentified08() = 0;               // slot 3
    virtual uint32_t GetUnidentified10() = 0;               // slot 4
    virtual uint32_t GetUnidentified14() = 0;               // slot 5
    virtual uint32_t GetLevelCount() = 0;                   // slot 6
    virtual uint32_t GetSizeClass() = 0;                    // slot 7
    virtual uint32_t GetObjectCount() = 0;                  // slot 8
    virtual uint32_t GetMemberCount() = 0;                  // slot 9
    virtual uint32_t GetObjectScore() = 0;                  // slot 10
    virtual void SetUnidentified08(uint32_t value) = 0;     // slot 11
    virtual void SetMemberCount(uint32_t value) = 0;        // slot 12
    virtual void SetUnidentified10(uint32_t value) = 0;     // slot 13
    virtual void SetUnidentified14(uint32_t value) = 0;     // slot 14
    virtual void SetLevelCount(uint32_t value) = 0;         // slot 15
    virtual void SetSizeClass(uint32_t value) = 0;          // slot 16
    virtual void SetObjectScore(uint32_t value) = 0;        // slot 17
    virtual void SetObjectCount(uint32_t value) = 0;        // slot 18
    virtual ~cITSLotStats() = default;                      // slot 19
};

// cTSLotStats (0x28 bytes, vtable 0xdcb708): created exclusively by cTSLot::GetLotStats (0x499f60).
class cTSLotStats : public cITSLotStats {
public:
    static constexpr uint32_t kVTable = 0xdcb708;
    static constexpr uint32_t kSize = 0x28;

    cTSLotStats() = default;
    ~cTSLotStats() override = default; // 0x499b20

    bool QueryInterface(uint32_t riid, void **out) override; // 0x49a110
    uint32_t AddRef() override { return ++mRefCount; }       // folded 0x148fb0
    uint32_t Release() override                              // folded 0x44cc60
    {
        if (mRefCount < 2) {
            delete this;
            return 0;
        }
        return --mRefCount;
    }

    uint32_t GetUnidentified08() override { return mUnidentified08; }         // folded 0x46390
    uint32_t GetUnidentified10() override { return mUnidentified10; }         // folded 0x149cf0
    uint32_t GetUnidentified14() override { return mUnidentified14; }         // folded 0x149d00
    uint32_t GetLevelCount() override { return mLevelCount; }                 // folded 0x148ba0
    uint32_t GetSizeClass() override { return mSizeClass; }                   // folded 0x147d00
    uint32_t GetObjectCount() override { return mObjectCount; }               // folded 0x15e970
    uint32_t GetMemberCount() override { return mMemberCount; }               // folded 0x145770
    uint32_t GetObjectScore() override { return mObjectScore; }               // folded 0x15e550
    void SetUnidentified08(uint32_t value) override { mUnidentified08 = value; } // folded 0x14a260
    void SetMemberCount(uint32_t value) override { mMemberCount = value; }    // folded 0x149c60
    void SetUnidentified10(uint32_t value) override { mUnidentified10 = value; } // folded 0x1eeb80
    void SetUnidentified14(uint32_t value) override { mUnidentified14 = value; } // folded 0x20daf0
    void SetLevelCount(uint32_t value) override { mLevelCount = value; }      // folded 0x47fc80
    void SetSizeClass(uint32_t value) override { mSizeClass = value; }        // folded 0x229f50
    void SetObjectScore(uint32_t value) override { mObjectScore = value; }    // folded 0x458280
    void SetObjectCount(uint32_t value) override { mObjectCount = value; }    // folded 0x2109b0

    uint32_t mRefCount = 0; // +0x04
    // Only GetLotStats (0x499f60) writes it, 0; cTSFamilyManager::ReportStatistics hands it on.
    uint32_t mUnidentified08 = 0; // +0x08
    uint32_t mMemberCount = 0;    // +0x0c
    // Only GetLotStats (0x499f60) writes the two, 0; nothing reads them.
    uint32_t mUnidentified10 = 0; // +0x10
    uint32_t mUnidentified14 = 0; // +0x14
    uint32_t mLevelCount = 0;     // +0x18
    uint32_t mSizeClass = 0;      // +0x1c (0: width < 40, 1: 40..49, 2: >= 50)
    uint32_t mObjectScore = 0;    // +0x20 (accumulated by cEdithObjectModule::vf66 0x427580)
    uint32_t mObjectCount = 0;    // +0x24 (incremented by cEdithObjectModule::vf66 0x427580)
};

static_assert(sizeof(cTSLotStats) == cTSLotStats::kSize, "cTSLotStats size");
static_assert(offsetof(cTSLotStats, mRefCount) == 0x04, "cTSLotStats layout");
static_assert(offsetof(cTSLotStats, mUnidentified08) == 0x08, "cTSLotStats layout");
static_assert(offsetof(cTSLotStats, mMemberCount) == 0x0c, "cTSLotStats layout");
static_assert(offsetof(cTSLotStats, mUnidentified10) == 0x10, "cTSLotStats layout");
static_assert(offsetof(cTSLotStats, mUnidentified14) == 0x14, "cTSLotStats layout");
static_assert(offsetof(cTSLotStats, mLevelCount) == 0x18, "cTSLotStats layout");
static_assert(offsetof(cTSLotStats, mSizeClass) == 0x1c, "cTSLotStats layout");
static_assert(offsetof(cTSLotStats, mObjectScore) == 0x20, "cTSLotStats layout");
static_assert(offsetof(cTSLotStats, mObjectCount) == 0x24, "cTSLotStats layout");

// cITSLot (interface id 0x1aa137f4): the active lot interface. Original vtable 0xdcb6bc (13 slots).
class cITSLot : public cIGZSerializable {
public:
    static constexpr uint32_t kIid = 0x1aa137f4;

    virtual bool Init() = 0;                             // slot 6
    virtual bool Shutdown() = 0;                         // slot 7
    virtual cIGZString *GetName() = 0;                   // slot 8
    virtual void SetName(const cIGZString &name) = 0;    // slot 9
    virtual bool GetLotStats(cITSLotStats **out) = 0;    // slot 10
    virtual void UpdateLotMetrics() = 0;                 // slot 11
    virtual ~cITSLot() = default;                        // slot 12
};

// cTSLot (0x3c bytes): RTTI bases cITSLot > cIGZSerializable > cIGZUnknown (+0, vtable 0xdcb6bc) and
// cIGZMessageTarget2 > cIGZUnknown (+4, vtable 0xdcb6f4). Registered under CLSID 0x484f5553 ('HOUS') by
// cTSSimCOMDirector (0x415d85 -> 0x499e60).
class cTSLot : public cITSLot, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kVTable = 0xdcb6bc;
    static constexpr uint32_t kMessageTargetVTable = 0xdcb6f4;
    static constexpr uint32_t kSize = 0x3c;
    static constexpr uint32_t kCLSID = 0x484f5553; // 'HOUS'
    static constexpr uint32_t kVersion = 0x55;

    static constexpr uint32_t kMsgObjectAdded = 0x89;
    static constexpr uint32_t kMsgObjectRemoved = 0x8b;
    static constexpr uint32_t kMsgObjectCreated = 0x8f;
    static constexpr uint32_t kMsgWorldChanged = 0xcd94c8ee;

    // 0x499e60: COM factory registered in cTSSimCOMDirector.
    static cTSLot *__cdecl Create();

    cTSLot();
    ~cTSLot() override = default; // 0x499aa0
    cTSLot(const cTSLot &) = delete;
    cTSLot &operator=(const cTSLot &) = delete;

    // cIGZUnknown (both faces; +4 thunks 0x49a102 / 0x1448e9 / 0x49a2a7 emitted by compiler)
    bool QueryInterface(uint32_t riid, void **out) override; // 0x49a0b0
    uint32_t AddRef() override { return ++mRefCount; }       // folded 0x145260
    uint32_t Release() override;                             // 0x49a290

    // cIGZSerializable
    bool Write(ifaces::cIGZOStream *stream) override;        // 0x49a2e0
    bool Read(ifaces::cIGZIStream *stream) override;         // 0x49a140
    uint32_t GetGZCLSID() override { return kCLSID; }        // 0x499f50

    // cITSLot
    bool Init() override;                                    // 0x49a090
    bool Shutdown() override;                                // 0x49a2c0
    cIGZString *GetName() override { return &mName; }        // folded 0x158f90
    void SetName(const cIGZString &name) override;           // 0x49a2b0
    bool GetLotStats(cITSLotStats **out) override;           // 0x499f60
    void UpdateLotMetrics() override;                        // 0x499b50

    // cIGZMessageTarget2 (+4 face slot 3; compiler emits +4 adjustor thunks for cIGZUnknown slots 0..2)
    bool DoMessage(void *message) override;                  // 0x499d00

    uint32_t mRefCount = 0; // +0x08
    // UNKNOWN: written as 0 in Create (0x499eb7); never read or written by any cTSLot slot
    uint8_t mUnidentified0C = 0; // +0x0c
    MessageIdSet mMessageIds;    // +0x10
    cRZString mName;             // +0x18
    // UNKNOWN: tail dword of the 0x3c-byte object, left uninitialised by original Create (0x499e60); no reader/writer
    uint32_t mUnidentified38 = 0; // +0x38
};

static_assert(sizeof(cTSLot) == cTSLot::kSize, "cTSLot size");
static_assert(offsetof(cTSLot, mRefCount) == 0x08, "cTSLot layout");
static_assert(offsetof(cTSLot, mUnidentified0C) == 0x0c, "cTSLot layout");
static_assert(offsetof(cTSLot, mMessageIds) == 0x10, "cTSLot layout");
static_assert(offsetof(cTSLot, mName) == 0x18, "cTSLot layout");
static_assert(offsetof(cTSLot, mUnidentified38) == 0x38, "cTSLot layout");
