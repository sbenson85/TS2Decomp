#pragma once
// nTSWorld::cWorldCurvedPool (framework class 0x916da14d; size 0x38): the lot's curved pool corners, one quarter
// circle per record, each a 2x2 square of tiles about a tile corner. The world database makes it (its slot 38), saves
// and loads it with itself, and the pool geometry and lighting read it. Method names are ours.
#include "gz/cIGZSerializable.h"
#include "rz/cRZRefCount.h"
#include "sg/cWorldCurvedPoolQueries.h" // CurvedPoolRecord, CurvedPoolIds
#include "world/cWorldDB.h"             // cIWorldLayer, cIWorldDB

#include <cstddef>
#include <cstdint>
#include <unordered_map>

namespace nTSWorld {

using nTSSG::CurvedPoolIds;
using nTSSG::CurvedPoolRecord;

// A rectangle of the floor plane, edges included in every test; both pool layers work in these.
struct PoolRect {
    float minX, minY, maxX, maxY;
    bool Contains(const PoolRect &other) const
    {
        return minX <= other.minX && minY <= other.minY && other.maxX <= maxX && other.maxY <= maxY;
    }
    // 0x19d510 (ret 4): negated strict-greater checks match the original's `comiss; ja` (including NaN).
    bool Intersects(const PoolRect &other) const
    {
        return !(other.minX > maxX) && !(other.minY > maxY) && !(minX > other.maxX) && !(minY > other.maxY);
    }
    bool Holds(float x, float y) const { return !(minX > x) && !(minY > y) && !(x > maxX) && !(y > maxY); }
};

// The interface (iid 0x916da151; the face at +8).
class cIWorldCurvedPool : public cIWorldLayer {
public:
    // 8: a pool at `tile` (x, y, level) turning to `direction` (0, 2, 4 or 6); id -1 takes the next one.
    virtual int32_t AddPool(const int32_t *tile, uint32_t direction, int32_t id) = 0;
    virtual bool RemovePool(int32_t id) = 0;                    // 9
    virtual const CurvedPoolRecord *GetPool(int32_t id) = 0;    // 10: null when there is none
    virtual void ListPools(CurvedPoolIds *out) = 0;             // 11: appends every id
    // 12, 13: the ids of the pools on the border of, or inside, the tile rectangle with corners a and b; appended.
    virtual void ListPoolsOnBorder(CurvedPoolIds *out, const int32_t *a, const int32_t *b) = 0;
    virtual void ListPoolsInside(CurvedPoolIds *out, const int32_t *a, const int32_t *b) = 0;
    virtual bool FindPoolAt(float x, float y, int32_t *outId) = 0; // 14: by the pool's square; outId may be null
    virtual bool IsInPool(float x, float y) = 0;                   // 15: within the quarter circle
    virtual bool CanAddPool(const int32_t *a, const int32_t *b) = 0; // 16: always (cWorldPool limits the size)
    virtual void Ignored(uint32_t a, uint32_t b, uint32_t c) = 0;    // 17: empty for curved pools
};

class cWorldCurvedPool : public cRZUnknown, public cIWorldCurvedPool, public cIGZSerializable {
public:
    static constexpr uint32_t kClassId = 0x916da14d;
    static constexpr uint32_t kIID = 0x916da151;
    static constexpr uint32_t kSerializableIID = 0xe4fda3d4;
    static constexpr uint32_t kPoolAddedMessage = 0xec910cbc;
    static constexpr uint32_t kPoolRemovedMessage = 0xec910cc2;

    // The destructor (0x812860; deleting form 0x812890) is the compiler's.
    bool QueryInterface(uint32_t riid, void **out) override; // 0x812f60
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }
    uint32_t Release() override { return cRZUnknown::Release(); }

    bool Init() override;                  // 0x811290: remembers the world database (not counted)
    bool Shutdown() override;              // 0x813200
    void Write(void *writer) override;     // 0x80ff70; eax-ignored: the world database does not read it
    void Load(void *segment) override;     // 0x80f1b0; eax-ignored: the world database does not read it
    void Reset() override;                 // 0x812f40; eax-ignored: the world database does not read it
    int32_t AddPool(const int32_t *tile, uint32_t direction, int32_t id) override; // 0x8128b0
    bool RemovePool(int32_t id) override;                                          // 0x8130b0
    const CurvedPoolRecord *GetPool(int32_t id) override;                          // 0x8117f0
    void ListPools(CurvedPoolIds *out) override;                                   // 0x810d80
    void ListPoolsOnBorder(CurvedPoolIds *out, const int32_t *a, const int32_t *b) override; // 0x812b10
    void ListPoolsInside(CurvedPoolIds *out, const int32_t *a, const int32_t *b) override;   // 0x8129d0
    bool FindPoolAt(float x, float y, int32_t *outId) override;                    // 0x812ca0
    bool IsInPool(float x, float y) override;                                      // 0x812d50
    bool CanAddPool(const int32_t *, const int32_t *) override { return true; }    // 0x1477b0
    void Ignored(uint32_t, uint32_t, uint32_t) override {}                         // 0x377e0

    bool Write(ifaces::cIGZOStream *stream) override; // 0x813210
    bool Read(ifaces::cIGZIStream *stream) override;  // 0x812fc0
    uint32_t GetGZCLSID() override { return kClassId; } // 0x812f30

    // 0x812970: the record stored under `id` (-1: the next id), the id returned.
    int32_t StorePool(const int32_t *tile, uint32_t direction, int32_t id);

    int32_t mLastId = 0;            // +0x10 the highest id given out (after a load, one above the highest read)
    cIWorldDB *mWorld = nullptr;    // +0x14 set by Init; nothing here reads it
    std::unordered_map<int32_t, CurvedPoolRecord> mPools; // +0x18
};
static_assert(sizeof(cWorldCurvedPool) == 0x38, "cWorldCurvedPool");
static_assert(offsetof(cWorldCurvedPool, mLastId) == 0x10 && offsetof(cWorldCurvedPool, mWorld) == 0x14 &&
                  offsetof(cWorldCurvedPool, mPools) == 0x18,
              "cWorldCurvedPool members");

// Entry point of the factory the class director registers.
struct cWorldCurvedPoolAdapters {
    static cIWorldCurvedPool *__cdecl Create(); // 0x812ed0: a new pool layer's interface, no reference taken
    static bool __fastcall PoolRectIntersects(const PoolRect *self, void *, const PoolRect &other) // 0x19d510
    {
        return self->Intersects(other);
    }
};

} // namespace nTSWorld
