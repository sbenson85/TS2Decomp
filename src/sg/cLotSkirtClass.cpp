// nTSSG::cLotSkirt's life cycle and COM slots (lane 261112t, row LT1a4; standalone polymorphic shape lane 261213q;
// see sg/cLotSkirt.h): the constructor, the destructor, the deleting destructor (slot 3), QueryInterface (slot 0),
// the factory, and the virtual interface forwarders to cLotSkirtFace / cLotSkirtTarget.
#include "world/cWorldDB.h"
#include "sg/cLotSkirt.h"

#include <cstdint>
#include <cstring>
#include <new>
#include <vector>

namespace nTSSG {

namespace {

// A member's Release (slot 2) when there is one; the member is left as it is.
void ReleaseMember(void *member)
{
    if (member) static_cast<cIGZUnknown *>(member)->Release();
}

struct SkirtVTables {
    const void *primary;
    const void *skirt;
    const void *target;
    SkirtVTables()
    {
        cLotSkirt sample;
        const cILotSkirt *const skirtFace = &sample;
        const cIGZMessageTarget2 *const targetFace = &sample;
        std::memcpy(&primary, &sample, sizeof(primary));
        std::memcpy(&skirt, skirtFace, sizeof(skirt));
        std::memcpy(&target, targetFace, sizeof(target));
    }
};

const SkirtVTables &OwnVTables()
{
    static const SkirtVTables tables;
    return tables;
}

} // namespace

const void *cLotSkirt::OwnVTable() { return OwnVTables().primary; }
const void *cLotSkirt::OwnSkirtVTable() { return OwnVTables().skirt; }
const void *cLotSkirt::OwnTargetVTable() { return OwnVTables().target; }

// 0x2f6ab0.
cLotSkirt::cLotSkirt()
    : mReady(0),
      mShown(1),
      mLotTerrain(nullptr),
      mRenderGroup(nullptr),
      mTileSource(nullptr),
      mSkirtTerrain(nullptr),
      mOccupants(nullptr),
      mTerrain(nullptr),
      mHeightsBegin(nullptr),
      mHeightsEnd(nullptr),
      mHeightsCapacity(nullptr),
      mWatchingReflection(0),
      mSeaViewer(nullptr),
      mSeaShapes(nullptr),
      mSeaBuilder(nullptr),
      mSeaReflecting(0),
      mHasSea(0),
      mOverlay(nullptr)
{
}

// 0x2f6d60.
cLotSkirt::~cLotSkirt()
{
    Face()->Shutdown();
    ReleaseMember(mOverlay);
    ReleaseMember(mSeaBuilder);
    ReleaseMember(mSeaShapes);
    ReleaseMember(mSeaViewer);
    // The heights vector's destructor frees the storage (sized, the big-block form from 0x1000 bytes) and nulls the
    // three words, as the original's inlined one does.
    reinterpret_cast<std::vector<float> *>(&mHeightsBegin)->~vector();
    ReleaseMember(mTerrain);
    ReleaseMember(mOccupants);
    ReleaseMember(mSkirtTerrain);
    ReleaseMember(mTileSource);
    ReleaseMember(mRenderGroup);
    ReleaseMember(mLotTerrain);
}

// 0x2f7120.
cLotSkirt *cLotSkirt::DeletingDestructor(uint32_t flags)
{
    this->cLotSkirt::~cLotSkirt();
    if (flags & 1) ::operator delete(this, kSize);
    return this;
}

// 0x2fba90.
bool cLotSkirt::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid != kIid) return cRZUnknown::QueryInterface(iid, out);
    *out = static_cast<cILotSkirt *>(this);
    AddRef();
    return true;
}

// cILotSkirt overrides: forward to the cLotSkirtFace bodies (hooked at their own RVAs).
bool cLotSkirt::MarkReady() { return Face()->MarkReady(); }
bool cLotSkirt::Shutdown() { return Face()->Shutdown(); }
void cLotSkirt::Build() { Face()->Build(); }
void cLotSkirt::TearDown() { Face()->TearDown(); }
void cLotSkirt::SetShown(uint8_t shown) { Face()->SetShown(shown); }
void cLotSkirt::GetWorldOrigin(int32_t *x, int32_t *z) { Face()->GetWorldOrigin(x, z); }
void cLotSkirt::GetHeights(float **heights, int32_t *width, int32_t *depth) { Face()->GetHeights(heights, width, depth); }
bool cLotSkirt::LeavesLot(const float rect[4]) { return Face()->LeavesLot(rect); }
bool cLotSkirt::GetRectHeightRange(const float rect[4], float *lowest, float *highest)
{
    return Face()->GetRectHeightRange(rect, lowest, highest) != 0;
}
void cLotSkirt::GetHeightRange(float *lowest, float *highest) { Face()->GetHeightRange(lowest, highest); }
uint8_t cLotSkirt::GetSkirtRect(int32_t out[4]) { return Face()->GetSkirtRect(out); }
void cLotSkirt::LotToWorldTile(int32_t x, int32_t z, int32_t *worldX, int32_t *worldZ)
{
    Face()->LotToWorldTile(x, z, worldX, worldZ);
}
void cLotSkirt::WorldToLot(float point[3]) { Face()->WorldToLot(point); }
void cLotSkirt::Load() { Face()->Load(); }

// cIGZMessageTarget2 override: forward to cLotSkirtTarget::DoMessage.
bool cLotSkirt::DoMessage(void *message) { return Target()->DoMessage(message); }

// 0x2fadd0.
void *__cdecl cLotSkirt::Create()
{
    void *const memory = ::operator new(kSize);
    if (!memory) return nullptr;
    return static_cast<cILotSkirt *>(::new (memory) cLotSkirt());
}

} // namespace nTSSG
