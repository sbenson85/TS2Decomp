#pragma once
// nGZSceneGraph::cTextureHandleIterator (lane 261128d, milestone O; the game's class in 0xadd100-0xaddb10, vtable
// 0xe7c7f4): the iterator the texture manager's slot 28 (Range 0xadd700) hands out as {a clone of begin, begin, end}.
// A counted, forward-only iterator over the manager's by-id table (a position is live when its record is not null;
// Get answers the id), 0x10 bytes from its own fixed-size pool 0x10f8bd4. The same shape as the material manager's
// cMaterialHandleIterator (sg/cMaterialIterators.h): the two vtables share every slot body but Clone and the deleting
// destructor (QueryInterface 0x178b20, AddRef 0x148fb0, Release 0x1a84c0, IsEqual 0x17b680, Get 0x46390, Next
// 0xacc480).
//   +0 vtable, +4 count, +8 the index, +0xc the by-id table
#include "game/owned.h"
#include "gz/cGZEventReflector.h" // nGZEvent::cIAttributeIDIterator
#include "rz/RZFastFixedAllocators.h"
#include "sg/cTextureManager.h"

#include <cstddef>
#include <cstdint>
#include <vector>

TS2_OWNED_STATIC(rz::cRZFastFixedAllocator2<0x10>, 10f8bd4); // cTextureHandleIterator's pool (operator new / delete)

namespace nGZSceneGraph {

class cTextureHandleIterator : public nGZEvent::cIAttributeIDIterator {
public:
    using Records = std::vector<cTextureManager::Record *>;
    static constexpr uint32_t kPool = 0x10f8bd4;
    static void *operator new(size_t size) noexcept;   // 0xadd550
    static void operator delete(void *block) noexcept; // 0xadd580

    cTextureHandleIterator(const Records *records, uint32_t index); // 0xadd130 (ret 8): at the first live id >= index
    cTextureHandleIterator(const cTextureHandleIterator &other);    // 0xadd100 (ret 4): same place, its own count
    virtual ~cTextureHandleIterator() = default;                    // 7 (0xadd6a0; the body 0xadd420)

    bool QueryInterface(uint32_t riid, void **out) override;     // 0 (shared 0x178b20): only cIGZUnknown
    uint32_t AddRef() override;                                  // 1 (shared 0x148fb0)
    uint32_t Release() override;                                 // 2 (shared 0x1a84c0)
    cIAttributeIDIterator *Clone() override;                     // 3 (0xaddb10)
    bool IsEqual(const cIAttributeIDIterator *other) override;   // 4 (shared 0x17b680): same index
    uint32_t Get() override;                                     // 5 (shared 0x46390): the id
    void Next() override;                                        // 6 (shared 0xacc480): the next live id

private:
    uint32_t mCount;          // +4
    uint32_t mIndex;          // +8
    const Records *mRecords;  // +0xc
};

} // namespace nGZSceneGraph
