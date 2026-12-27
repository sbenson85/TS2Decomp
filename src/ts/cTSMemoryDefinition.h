#pragma once
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "rz/cRZRefCount.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>

// cITSMemoryDefinition (interface id 0x0ce45384): what a memory object (definition type 0xf) says about itself: its catalog
// texts, the name and description it takes for a male and for a female subject, and its picture.
class cITSMemoryDefinition : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x0ce45384;

    // From the memory object's definition fields 0x20, the aspirations it matters to (a set of bits), and 0x21, which
    // is 0 for a good memory and 1 for a bad one. No caller of the three read yet.
    virtual int32_t GetAspirationFlags() = 0;             // slot 3
    virtual bool IsGood() = 0;             // slot 4
    virtual bool IsBad() = 0;             // slot 5
    virtual cIGZString *GetCatalogName() = 0;              // slot 6
    virtual cIGZString *GetCatalogText() = 0;              // slot 7
    virtual cIGZString *GetName(bool female) = 0;          // slot 8
    virtual cIGZString *GetDescription(bool female) = 0;   // slot 9
    virtual const cGZPersistResourceKey *GetThumbnailKey() = 0; // slot 10
};

// cTSMemoryDefinition: 0xe4 bytes, made only by cTSMemorySimulator::GetOrLoadDefinition, which keeps one per memory object.
//
// Standalone shape (docs/standalone-shape.md): the compiler emits both vtables; every body is reached through the
// simulator's or its game vtable and is trapped ("in_effect": "callers").
class cTSMemoryDefinition : public cRZUnknown, public cITSMemoryDefinition {
public:
    static constexpr uint32_t kVTable = 0xdd4554;           // the game's primary, 6 slots
    static constexpr uint32_t kDefinitionVTable = 0xdd4570; // the game's at +8, 11 slots
    static constexpr uint32_t kSize = 0xe4;

    cTSMemoryDefinition();           // 0x557f30
    ~cTSMemoryDefinition() override; // 0x558090; deleting destructor 0x5582b0

    // cIGZUnknown
    bool QueryInterface(uint32_t riid, void **out) override; // 0x558650
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }
    uint32_t Release() override { return cRZUnknown::Release(); }

    // 0x558340: fills this from the memory object `guid`. False when there is no such object, it is no memory, or it came
    // from no file.
    bool Load(uint32_t guid);

    // cITSMemoryDefinition
    int32_t GetAspirationFlags() override { return mAspirationFlags; }    // slot 3, folded 0x147a30
    bool IsGood() override { return mIsGood; }    // slot 4, folded 0x1480a0
    bool IsBad() override { return mIsBad; }    // slot 5, folded 0x4e9cc0
    cIGZString *GetCatalogName() override { return &mCatalogName; }       // slot 6, folded 0x4e4420
    cIGZString *GetCatalogText() override { return &mCatalogText; }       // slot 7, 0x5582e0
    cIGZString *GetName(bool female) override;                            // slot 8, 0x558310
    cIGZString *GetDescription(bool female) override;                     // slot 9, 0x5582f0
    const cGZPersistResourceKey *GetThumbnailKey() override { return &mThumbnailKey; } // slot 10, 0x558330

private:
    friend struct cTSMemoryDefinitionLayout;

    // DEVIATION(init): 0x557f30 leaves these three unset until Load.
    int32_t mAspirationFlags = 0;    // +0x0c definition field 0x20
    bool mIsGood = false;   // +0x10 definition field 0x21 is 0
    bool mIsBad = false;   // +0x11 definition field 0x21 is 1
    cRZString mMaleName;
    cRZString mFemaleName;
    cRZString mMaleDescription;
    cRZString mFemaleDescription;
    cRZString mCatalogName;
    cRZString mCatalogText;
    cGZPersistResourceKey mThumbnailKey = {};
};

struct cTSMemoryDefinitionLayout {
    static_assert(sizeof(cTSMemoryDefinition) == cTSMemoryDefinition::kSize);
    static_assert(offsetof(cTSMemoryDefinition, mAspirationFlags) == 0x0c);
    static_assert(offsetof(cTSMemoryDefinition, mIsGood) == 0x10);
    static_assert(offsetof(cTSMemoryDefinition, mIsBad) == 0x11);
    static_assert(offsetof(cTSMemoryDefinition, mMaleName) == 0x14);
    static_assert(offsetof(cTSMemoryDefinition, mFemaleName) == 0x34);
    static_assert(offsetof(cTSMemoryDefinition, mMaleDescription) == 0x54);
    static_assert(offsetof(cTSMemoryDefinition, mFemaleDescription) == 0x74);
    static_assert(offsetof(cTSMemoryDefinition, mCatalogName) == 0x94);
    static_assert(offsetof(cTSMemoryDefinition, mCatalogText) == 0xb4);
    static_assert(offsetof(cTSMemoryDefinition, mThumbnailKey) == 0xd4);
};
