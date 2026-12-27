#pragma once
#include "gz/cIGZUnknown.h"
#include "rz/RZFrameworkHelpers.h" // RZUnknownSlot

#include <cstddef>
#include <cstdint>

// cEdithObjectIterator (RVAs 1.18.0.187; 0x14 bytes, single face cIEdithObjectIterator : cIGZUnknown,
// IID 0xdb6c6a05, game vtable 0xe91a6c, 14 slots): depth-first iterator over objects on a tile and
// their containment slot trees.
//
// Starts at a root object on a tile (either supplied directly or fetched via worldobjects::FirstObjectOnTile).
// Advance() steps along the tile via ObjectOnTileAfter when the current object is directly on the tile
// (GetContainerId() == 0); when no further sibling follows on the tile or when descending from a contained
// object, it walks containment slots (GetSlotCount / GetSlotObject), backtracking up via GetLinkedObject /
// GetContainerSlot + 1 or ObjectOnTileBefore until it returns to the root object.

namespace ifaces {
class cTSObject;
}

// 3-byte tile coordinates (x, y, level) as stored in cEdithObjectIterator (+0x10) and returned by
// cTSObject::GetTileBytes (slot 101, 0x542660).
struct EdithTilePos {
    uint8_t mBytes[3] = {0, 0, 0};

    // 0xc0bdcf (__thiscall, ret 4): bytewise equality of all three tile coordinates.
    bool operator==(const EdithTilePos &other) const;
};
static_assert(sizeof(EdithTilePos) == 3, "EdithTilePos size");

// Counted pointer to a cTSObject held inside cEdithObjectIterator (AddRef on assign, Release on
// overwrite/destruction without nulling the slot on destroy, matching 0xc0bd79).
struct EdithObjectRef : RZUnknownSlot {
    EdithObjectRef() { mObject = nullptr; }
    ~EdithObjectRef();
    EdithObjectRef(const EdithObjectRef &) = delete;
    EdithObjectRef &operator=(const EdithObjectRef &) = delete;

    ifaces::cTSObject *Get() const { return static_cast<ifaces::cTSObject *>(mObject); }
    void Assign(ifaces::cTSObject *object) { RZUnknownSlot::Assign(object); }
};
static_assert(sizeof(EdithObjectRef) == 4, "EdithObjectRef size");

// cIEdithObjectIterator (IID 0xdb6c6a05, 14 slots: slots 0..2 from cIGZUnknown, slots 3..13 below).
class cIEdithObjectIterator : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xdb6c6a05;

    virtual bool InitFromIterator(cIEdithObjectIterator *other) = 0; // slot 3  (0xc0bf94, ret 4)
    virtual bool InitFromTile(const EdithTilePos *tile) = 0;         // slot 4  (0xc0c026, ret 4)
    virtual bool InitFromObject(ifaces::cTSObject *object) = 0;      // slot 5  (0xc0bfd9, ret 4)
    virtual bool Equals(cIEdithObjectIterator *other) = 0;           // slot 6  (0xc0bdf2, ret 4)
    virtual cIEdithObjectIterator *Advance() = 0;                    // slot 7  (0xc0be42, ret 0)
    virtual ifaces::cTSObject *GetObject() = 0;                      // slot 8  (folded 0x145770)
    virtual bool IsEmpty() = 0;                                      // slot 9  (folded 0x744eb0)
    virtual ifaces::cTSObject *GetStartObject() = 0;                 // slot 10 (folded 0x46390)
    virtual ifaces::cTSObject *GetCurrentObject() = 0;               // slot 11 (folded 0x145770)
    virtual EdithTilePos *GetTilePos() = 0;                          // slot 12 (folded 0x147780)
    virtual ~cIEdithObjectIterator() = default;                      // slot 13 (0xc0bf75, ret 4)
};

class cEdithObjectIterator : public cIEdithObjectIterator {
public:
    static constexpr uint32_t kOriginalVTable = 0xe91a6c;
    static constexpr uint32_t kSize = 0x14;
    static constexpr uint32_t kInterfaceId = cIEdithObjectIterator::kIid;

    // Default constructor used by shape::Ours<cEdithObjectIterator> to inspect our compiler-emitted vtable.
    cEdithObjectIterator() = default;
    // 0xc0bcef (ret 4): initializes refcount 0, null pointers, and calls InitFromObject(object).
    explicit cEdithObjectIterator(ifaces::cTSObject *object);
    // 0xc0bd34 (ret 4): initializes refcount 0, null pointers, and calls InitFromTile(tile).
    explicit cEdithObjectIterator(const EdithTilePos *tile);
    // 0xc0bd79 (deleting dtor 0xc0bf75, slot 13): releases mCurrentObject then mStartObject.
    ~cEdithObjectIterator() override;

    cEdithObjectIterator(const cEdithObjectIterator &) = delete;
    cEdithObjectIterator &operator=(const cEdithObjectIterator &) = delete;

    // cIGZUnknown
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0 (0xc0c079)
    uint32_t AddRef() override;                              // slot 1 (folded 0x148fb0)
    uint32_t Release() override;                             // slot 2 (folded 0x1bf485)

    // cIEdithObjectIterator
    bool InitFromIterator(cIEdithObjectIterator *other) override; // slot 3 (0xc0bf94)
    bool InitFromTile(const EdithTilePos *tile) override;         // slot 4 (0xc0c026)
    bool InitFromObject(ifaces::cTSObject *object) override;      // slot 5 (0xc0bfd9)
    bool Equals(cIEdithObjectIterator *other) override;           // slot 6 (0xc0bdf2)
    cIEdithObjectIterator *Advance() override;                    // slot 7 (0xc0be42)
    ifaces::cTSObject *GetObject() override { return mCurrentObject.Get(); }        // slot 8  (folded 0x145770)
    bool IsEmpty() override { return mCurrentObject.Get() == nullptr; }             // slot 9  (folded 0x744eb0)
    ifaces::cTSObject *GetStartObject() override { return mStartObject.Get(); }     // slot 10 (folded 0x46390)
    ifaces::cTSObject *GetCurrentObject() override { return mCurrentObject.Get(); } // slot 11 (folded 0x145770)
    EdithTilePos *GetTilePos() override { return &mTile; }                          // slot 12 (folded 0x147780)

    uint32_t mRefCount = 0;         // +0x04
    EdithObjectRef mStartObject;    // +0x08 root object where iteration began
    EdithObjectRef mCurrentObject;  // +0x0c current object (null at end)
    EdithTilePos mTile;             // +0x10 3-byte tile position (+0x13 pad)
};
static_assert(sizeof(cEdithObjectIterator) == cEdithObjectIterator::kSize, "cEdithObjectIterator size");
static_assert(offsetof(cEdithObjectIterator, mRefCount) == 0x04, "cEdithObjectIterator layout");
static_assert(offsetof(cEdithObjectIterator, mStartObject) == 0x08, "cEdithObjectIterator layout");
static_assert(offsetof(cEdithObjectIterator, mCurrentObject) == 0x0c, "cEdithObjectIterator layout");
static_assert(offsetof(cEdithObjectIterator, mTile) == 0x10, "cEdithObjectIterator layout");

// RVA hook entry points (qualified calls; never dispatch virtually).
struct cEdithObjectIteratorAdapters {
    using Self = cEdithObjectIterator;
    static Self *__fastcall ConstructFromObject(void *memory, void *, ifaces::cTSObject *object); // 0xc0bcef
    static Self *__fastcall ConstructFromTile(void *memory, void *, const EdithTilePos *tile);    // 0xc0bd34
    static void __fastcall Destruct(Self *self, void *);                                          // 0xc0bd79
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **out);         // 0xc0c079
    static bool __fastcall InitFromIterator(Self *self, void *, cIEdithObjectIterator *other);    // 0xc0bf94
    static bool __fastcall InitFromTile(Self *self, void *, const EdithTilePos *tile);            // 0xc0c026
    static bool __fastcall InitFromObject(Self *self, void *, ifaces::cTSObject *object);         // 0xc0bfd9
    static bool __fastcall Equals(Self *self, void *, cIEdithObjectIterator *other);              // 0xc0bdf2
    static cIEdithObjectIterator *__fastcall Advance(Self *self, void *);                         // 0xc0be42
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);               // 0xc0bf75
};
