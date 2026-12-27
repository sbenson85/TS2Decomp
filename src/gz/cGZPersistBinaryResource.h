#pragma once
#include "gz/cGZPersistResource.h"
#include "gz/cIGZPersistBinaryResource.h"

#include <cstddef>
#include <cstdint>

// The persist resource of a record kept as raw bytes, 0x2c bytes, /O2. Lane 261217h (standalone shape,
// docs/standalone-shape.md). RVAs 1.18.0.187.
//
// Faces (RTTI order): +0 cGZPersistResource (vtable 0xe60df8, 13 slots: 0 QI 0x9becd0, 1 AddRef 0x5522b0 and 2 Release
// 0x556090 (folded, jumps to cGZPersistResource's), 3-11 the base's folded accessors, 12 the deleting destructor 0x9beb50),
// +0x1c cIGZPersistBinaryResource (vtable 0xe60e30: 0-2 thunks, 3 SetData 0x9bedf0, 4 / 5 the folded getters 0x147a30 /
// 0x145770).
//
// Built by Create (the COM director's class) and by cGZPersistBinaryResourceFactory::CreateResource; only those two and the
// destructor store its vtables.
class cGZPersistBinaryResource : public cGZPersistResource, public cIGZPersistBinaryResource {
public:
    static constexpr uint32_t kVTable = 0xe60df8;       // the game's
    static constexpr uint32_t kBinaryFaceVTable = 0xe60e30;
    static const void *OwnVTable();                     // ours: the words our constructor stores
    static const void *OwnBinaryFaceVTable();

    static cIGZPersistBinaryResource *__cdecl Create(); // 0x9bec60: a new one, not counted

    cGZPersistBinaryResource() = default;
    ~cGZPersistBinaryResource() override;               // slot 12, 0x9beb50 (the scalar deleting destructor)

    // cGZPersistResource (primary vtable)
    bool QueryInterface(uint32_t riid, void **out) override;                // slot 0, 0x9becd0 (+0x1c thunk 0x9bed0b)
    uint32_t AddRef() override { return cGZPersistResource::AddRef(); }     // slot 1, folded 0x5522b0
    uint32_t Release() override { return cGZPersistResource::Release(); }   // slot 2, folded 0x556090

    // cIGZPersistBinaryResource (face at +0x1c)
    bool SetData(const void *data, uint32_t size) override;  // slot 3, 0x9bedf0
    void *GetData() override { return mData; }               // slot 4, folded 0x147a30
    uint32_t GetSize() override { return mSize; }            // slot 5, folded 0x145770

    uint8_t *mData = nullptr; // +0x20, owned (new[])
    uint32_t mCapacity = 0;   // +0x24: bytes allocated (kept when smaller data arrives)
    uint32_t mSize = 0;       // +0x28

private:
    void Clear();
};
static_assert(sizeof(cGZPersistBinaryResource) == 0x2c);
static_assert(offsetof(cGZPersistBinaryResource, mData) == 0x20);
static_assert(offsetof(cGZPersistBinaryResource, mCapacity) == 0x24);
static_assert(offsetof(cGZPersistBinaryResource, mSize) == 0x28);

// The compiler's vtables of the class, as plain symbols.
extern "C" const uint8_t ts2_cGZPersistBinaryResource_vftable;
extern "C" const uint8_t ts2_cGZPersistBinaryResource_binary_vftable;
#pragma comment(linker, "/alternatename:_ts2_cGZPersistBinaryResource_vftable=??_7cGZPersistBinaryResource@@6BcGZPersistResource@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZPersistBinaryResource_binary_vftable=??_7cGZPersistBinaryResource@@6BcIGZPersistBinaryResource@@@")
inline const void *cGZPersistBinaryResource::OwnVTable() { return &ts2_cGZPersistBinaryResource_vftable; }
inline const void *cGZPersistBinaryResource::OwnBinaryFaceVTable() { return &ts2_cGZPersistBinaryResource_binary_vftable; }
