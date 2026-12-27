// nGZSceneGraph::cTextureHandleIterator (lane 261128d); see the header.
#include "sg/cTextureHandleIterator.h"

#include "game/game.h"
#include "rz/RZFastFixedAllocators.h"
#include "rz/RZFixedAllocator.h"

namespace nGZSceneGraph {

void *cTextureHandleIterator::operator new(size_t) noexcept
{
    return reinterpret_cast<RZFixedAllocatorBase *>(&ts2_rva_10f8bd4)->Alloc();
}

void cTextureHandleIterator::operator delete(void *block) noexcept
{
    reinterpret_cast<RZFastFixed0x10 *>(&ts2_rva_10f8bd4)->Free(block);
}

cTextureHandleIterator::cTextureHandleIterator(const Records *records, uint32_t index)
    : mCount(0), mIndex(index), mRecords(records)
{
    if (index < records->size() && (*records)[index] == nullptr) Next();
}

cTextureHandleIterator::cTextureHandleIterator(const cTextureHandleIterator &other)
    : mCount(0), mIndex(other.mIndex), mRecords(other.mRecords)
{
}

bool cTextureHandleIterator::QueryInterface(uint32_t riid, void **out)
{
    if (out == nullptr || riid != 1) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cTextureHandleIterator::AddRef() { return ++mCount; }

uint32_t cTextureHandleIterator::Release()
{
    if (--mCount != 0) return mCount;
    delete this;
    return 0;
}

nGZEvent::cIAttributeIDIterator *cTextureHandleIterator::Clone() { return new cTextureHandleIterator(*this); }

bool cTextureHandleIterator::IsEqual(const cIAttributeIDIterator *other)
{
    return mIndex == static_cast<const cTextureHandleIterator *>(other)->mIndex;
}

uint32_t cTextureHandleIterator::Get() { return mIndex; }

void cTextureHandleIterator::Next()
{
    do {
        ++mIndex;
        if (mIndex >= mRecords->size()) return;
    } while ((*mRecords)[mIndex] == nullptr);
}

} // namespace nGZSceneGraph
