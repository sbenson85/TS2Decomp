#include "cas/cTSSkinMaterialOverride.h"

#include <new>

namespace nTSCASCore {

// 0xb72730: constructor.
cTSSkinMaterialOverride::cTSSkinMaterialOverride() : mShape(0), mSubset(), mResourceKey{}, mRefCount(0) {}

// 0xb72d50: destructor (mSubset's std::string destructor frees any heap buffer).
cTSSkinMaterialOverride::~cTSSkinMaterialOverride() = default;

// ---- cIGZUnknown ----

// 0xb7bd40: QueryInterface.
bool cTSSkinMaterialOverride::QueryInterface(uint32_t iid, void **out)
{
    // ORIGINAL-BUG: 0xb7bd40 does not null-check out for matching IIDs.
    if (iid == kUnknownIid || iid == cITSSkinMaterialOverride::kInterfaceId) {
        *out = static_cast<cITSSkinMaterialOverride *>(this);
        AddRef();
        return true;
    }
    return false;
}

// 0xb740d0: AddRef.
uint32_t cTSSkinMaterialOverride::AddRef()
{
    return ++mRefCount;
}

// 0xb81510: Release.
uint32_t cTSSkinMaterialOverride::Release()
{
    if (mRefCount < 2) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

// ---- cITSSkinMaterialOverride ----

uint32_t cTSSkinMaterialOverride::GetShape() { return mShape; }

const char *cTSSkinMaterialOverride::GetSubset() { return mSubset.c_str(); }

// 0xb81760 (folded with cTSSimOutfitData, unhooked): GetResourceKey.
cGZPersistResourceKey cTSSkinMaterialOverride::GetResourceKey() { return mResourceKey; }

// ---- Non-virtual setters & copy ----

// 0xb81cf0: SetSubset.
void cTSSkinMaterialOverride::SetSubset(const char *subset)
{
    if (subset == nullptr) {
        mSubset.clear();
        return;
    }
    mSubset.assign(subset);
}

// 0xb76790: CopyFrom.
void cTSSkinMaterialOverride::CopyFrom(cITSSkinMaterialOverride *source)
{
    SetShape(source->GetShape());
    SetSubset(source->GetSubset());
    SetResourceKey(source->GetResourceKey());
}

// ---- Adapters (RVA hooks) ----

cTSSkinMaterialOverride *__fastcall cTSSkinMaterialOverrideAdapters::Construct(cTSSkinMaterialOverride *memory, void *)
{
    return ::new (memory) cTSSkinMaterialOverride;
}

void __fastcall cTSSkinMaterialOverrideAdapters::Destruct(cTSSkinMaterialOverride *self, void *)
{
    self->cTSSkinMaterialOverride::~cTSSkinMaterialOverride();
}

} // namespace nTSCASCore
