#pragma once
#include "gz/cIGZUnknown.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>

// An object of a saved lot whose definition the game no longer has, or has changed (iid 0x5b7ebdb0, 11 slots with the
// destructor). The save's table of object types makes them (ts/ObjectSaveTypeTable.cpp) and the object folder looks them up
// (ts/cTSObjectFolder.cpp); both through the generated ifaces::cITSMissingObject.
class cITSMissingObject : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x5b7ebdb0;

    // slot 3, 0x4cbb70: true.
    virtual bool Init(const cIGZString *name, uint32_t guid, int32_t objectType, int16_t saveIndex, uint32_t tileFlag,
                      uint32_t unidentified38) = 0;
    virtual const cIGZString *GetName() = 0;   // slot 4, folded 0x142840
    virtual uint32_t GetGuid() = 0;            // slot 5, folded 0x15f390
    virtual int32_t GetObjectType() = 0;       // slot 6, folded 0x147770
    virtual int16_t GetSaveIndex() = 0;        // slot 7, folded 0x450ff0
    virtual uint32_t GetUnidentified38() = 0;  // slot 8, folded 0x1694c0
    virtual uint32_t GetTileFlag() = 0;        // slot 9, folded 0x147800
    virtual ~cITSMissingObject() = default;    // slot 10
};

// cTSMissingObject (0x3c bytes, the game's vtable 0xdccd8c). COM class 0x5b7ebdb1, made only by the factory Create. Lane
// 261226g. RVAs are 1.18.0.187.
class cTSMissingObject : public cITSMissingObject {
public:
    static constexpr uint32_t kVTable = 0xdccd8c; // the game's
    static constexpr uint32_t kClassId = 0x5b7ebdb1;

    static cTSMissingObject *__cdecl Create(); // 0x4cbaf0: the COM factory, a new one, not counted

    cTSMissingObject() = default;
    ~cTSMissingObject() override = default; // slot 10, 0x4cba80 (the scalar deleting destructor)
    cTSMissingObject(const cTSMissingObject &) = delete;
    cTSMissingObject &operator=(const cTSMissingObject &) = delete;

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x4cbbb0
    uint32_t AddRef() override { return ++mRefCount; }       // slot 1, folded 0x148fb0
    uint32_t Release() override;                             // slot 2, folded 0x451970

    bool Init(const cIGZString *name, uint32_t guid, int32_t objectType, int16_t saveIndex, uint32_t tileFlag,
              uint32_t unidentified38) override;
    const cIGZString *GetName() override { return &mName; }
    uint32_t GetGuid() override { return mGuid; }
    int32_t GetObjectType() override { return mObjectType; }
    int16_t GetSaveIndex() override { return mSaveIndex; }
    uint32_t GetUnidentified38() override { return mProxyGuid; }
    uint32_t GetTileFlag() override { return mTileFlag; }

    uint32_t mRefCount = 0;       // +0x04
    cRZString mName;              // +0x08
    uint32_t mGuid = 0;           // +0x28
    int32_t mObjectType = 0;      // +0x2c
    int16_t mSaveIndex = 0;       // +0x30
    uint32_t mTileFlag = 0;       // +0x34
    // The GUID of the object's proxy as the lot was saved (definition field 0xd0, 0x4d4c30), or 0x3c08965f when only
    // the tile flag disagreed; no caller of slot 8 found.
    uint32_t mProxyGuid = 0; // +0x38
};
static_assert(offsetof(cTSMissingObject, mName) == 0x08);
static_assert(offsetof(cTSMissingObject, mGuid) == 0x28);
static_assert(offsetof(cTSMissingObject, mSaveIndex) == 0x30);
static_assert(offsetof(cTSMissingObject, mTileFlag) == 0x34);
static_assert(sizeof(cTSMissingObject) == 0x3c);
