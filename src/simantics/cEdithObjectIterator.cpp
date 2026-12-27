#include "simantics/cEdithObjectIterator.h"

#include "game/vtable.h"
#include "ifaces/cTSObject.h"
#include "simantics/SimGeometry.h"
#include "world/WorldObjectQueries.h"

#include <new>

bool EdithTilePos::operator==(const EdithTilePos &other) const
{
    return other.mBytes[0] == mBytes[0] && other.mBytes[1] == mBytes[1] && other.mBytes[2] == mBytes[2];
}

EdithObjectRef::~EdithObjectRef()
{
    // cTSObject's primary vtable slots 0..2 follow the cIGZUnknown QueryInterface/AddRef/Release layout.
    if (mObject) As<cIGZUnknown>(mObject)->Release();
}

cEdithObjectIterator::cEdithObjectIterator(ifaces::cTSObject *object)
{
    cEdithObjectIterator::InitFromObject(object);
}

cEdithObjectIterator::cEdithObjectIterator(const EdithTilePos *tile)
{
    cEdithObjectIterator::InitFromTile(tile);
}

cEdithObjectIterator::~cEdithObjectIterator() = default;

bool cEdithObjectIterator::QueryInterface(uint32_t riid, void **out)
{
    constexpr uint32_t kIidUnknown = 1;
    if (riid == kIidUnknown || riid == cIEdithObjectIterator::kIid) {
        *out = this;
        AddRef();
        return true;
    }
    return false;
}

uint32_t cEdithObjectIterator::AddRef()
{
    return ++mRefCount;
}

uint32_t cEdithObjectIterator::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

bool cEdithObjectIterator::InitFromIterator(cIEdithObjectIterator *other)
{
    mStartObject.Assign(other->GetStartObject());
    mCurrentObject.Assign(mStartObject.Get());
    mTile = *other->GetTilePos();
    return true;
}

bool cEdithObjectIterator::InitFromTile(const EdithTilePos *tile)
{
    nTSWorld::WorldTile worldTile{};
    simgeom::TileFromBytes(&worldTile.x, tile->mBytes);
    ifaces::cTSObject *const first = worldobjects::FirstObjectOnTile(&worldTile, 0);
    mStartObject.Assign(first);
    mCurrentObject.Assign(mStartObject.Get());
    mTile = *tile;
    return true;
}

bool cEdithObjectIterator::InitFromObject(ifaces::cTSObject *object)
{
    mStartObject.Assign(object);
    mCurrentObject.Assign(mStartObject.Get());
    if (mCurrentObject.Get() != nullptr) {
        uint8_t scratch[4]{};
        const uint8_t *const tileBytes = mCurrentObject.Get()->GetTileBytes(scratch);
        mTile.mBytes[0] = tileBytes[0];
        mTile.mBytes[1] = tileBytes[1];
        mTile.mBytes[2] = tileBytes[2];
    }
    return true;
}

bool cEdithObjectIterator::Equals(cIEdithObjectIterator *other)
{
    if (other->GetCurrentObject() != mCurrentObject.Get()) return false;
    if (mCurrentObject.Get() == nullptr) return true;
    if (other->GetStartObject() != mStartObject.Get()) return false;
    return *other->GetTilePos() == mTile;
}

cIEdithObjectIterator *cEdithObjectIterator::Advance()
{
    if (mCurrentObject.Get() == nullptr) return this;

    EdithObjectRef cur;
    cur.Assign(mCurrentObject.Get());

    if (mCurrentObject.Get()->GetContainerId() != 0) {
        mCurrentObject.Assign(nullptr);
    } else {
        nTSWorld::WorldTile worldTile{};
        simgeom::TileFromBytes(&worldTile.x, mTile.mBytes);
        mCurrentObject.Assign(worldobjects::ObjectOnTileAfter(&worldTile, cur.Get(), 0));
    }

    int32_t slotIndex = 0;
    while (mCurrentObject.Get() == nullptr && cur.Get() != nullptr) {
        const int32_t slotCount = static_cast<int32_t>(cur.Get()->GetSlotCount());
        for (; slotIndex < slotCount; ++slotIndex) {
            mCurrentObject.Assign(cur.Get()->GetSlotObject(slotIndex));
            if (mCurrentObject.Get() != nullptr) break;
        }
        if (mCurrentObject.Get() != nullptr) break;
        if (cur.Get() == mStartObject.Get()) break;

        if (cur.Get()->GetContainerId() == 0) {
            slotIndex = 0;
            nTSWorld::WorldTile worldTile{};
            simgeom::TileFromBytes(&worldTile.x, mTile.mBytes);
            cur.Assign(worldobjects::ObjectOnTileBefore(&worldTile, cur.Get(), 0));
        } else {
            slotIndex = static_cast<int32_t>(cur.Get()->GetContainerSlot()) + 1;
            cur.Assign(cur.Get()->GetLinkedObject());
        }
    }

    return this;
}

cEdithObjectIterator *__fastcall cEdithObjectIteratorAdapters::ConstructFromObject(
    void *memory, void *, ifaces::cTSObject *object)
{
    return ::new (memory) cEdithObjectIterator(object);
}

cEdithObjectIterator *__fastcall cEdithObjectIteratorAdapters::ConstructFromTile(
    void *memory, void *, const EdithTilePos *tile)
{
    return ::new (memory) cEdithObjectIterator(tile);
}

void __fastcall cEdithObjectIteratorAdapters::Destruct(cEdithObjectIterator *self, void *)
{
    self->cEdithObjectIterator::~cEdithObjectIterator();
}

bool __fastcall cEdithObjectIteratorAdapters::QueryInterface(
    cEdithObjectIterator *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->cEdithObjectIterator::QueryInterface(riid, out);
}

bool __fastcall cEdithObjectIteratorAdapters::InitFromIterator(
    cEdithObjectIterator *self, void *, cIEdithObjectIterator *other)
{
    [[msvc::forceinline_calls]] return self->cEdithObjectIterator::InitFromIterator(other);
}

bool __fastcall cEdithObjectIteratorAdapters::InitFromTile(
    cEdithObjectIterator *self, void *, const EdithTilePos *tile)
{
    [[msvc::forceinline_calls]] return self->cEdithObjectIterator::InitFromTile(tile);
}

bool __fastcall cEdithObjectIteratorAdapters::InitFromObject(
    cEdithObjectIterator *self, void *, ifaces::cTSObject *object)
{
    [[msvc::forceinline_calls]] return self->cEdithObjectIterator::InitFromObject(object);
}

bool __fastcall cEdithObjectIteratorAdapters::Equals(
    cEdithObjectIterator *self, void *, cIEdithObjectIterator *other)
{
    [[msvc::forceinline_calls]] return self->cEdithObjectIterator::Equals(other);
}

cIEdithObjectIterator *__fastcall cEdithObjectIteratorAdapters::Advance(cEdithObjectIterator *self, void *)
{
    [[msvc::forceinline_calls]] return self->cEdithObjectIterator::Advance();
}

cEdithObjectIterator *__fastcall cEdithObjectIteratorAdapters::DeletingDestructor(
    cEdithObjectIterator *self, void *, uint32_t flags)
{
    self->cEdithObjectIterator::~cEdithObjectIterator();
    if (flags & 1) ::operator delete(self, sizeof(cEdithObjectIterator));
    return self;
}
