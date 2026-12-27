#pragma once
// nTSWorld::cWorldPool (framework class 0x0c900fdb; size 0x38): the lot's rectangular pools, each a rectangle of
// tiles on one level. The world database makes it (its slot 37) and saves and loads it with itself; build mode asks
// it whether a drag may add water, and which parts of the pools it cuts remain. Method names are ours.
#include "gz/cIGZSerializable.h"
#include "rz/cRZRefCount.h"
#include "world/cWorldCurvedPool.h" // PoolRect
#include "world/cWorldDB.h"         // cIWorldLayer, cIWorldDB

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace nTSWorld {

// One pool, as the layer keeps it.
struct PoolRecord {
    int32_t mId;      // +0x00 the pool's id (its key)
    float mX, mY;     // +0x04 the low corner
    int32_t mLevel;   // +0x0c
    int32_t mWidth;   // +0x10 tiles along x
    int32_t mHeight;  // +0x14 tiles along y
    // UNKNOWN: what these three describe (an integer and two floats). The class only carries them: AddPool takes them,
    // they are stored (0x810fa0), saved (0x8121f0), loaded (0x811e60) and copied into cPoolSpecData (0x810dc0,
    // 0x811fc0), whose iid 0xec9108d4 nothing in the image asks for. AddPool's only caller hands on what
    // cTSUserToolUndoablePool was given, and no tool of the image that makes one was found.
    int32_t mUnidentified18;
    float mUnidentified1c;
    float mUnidentified20;
};
static_assert(sizeof(PoolRecord) == 0x24, "PoolRecord");

using PoolIds = std::vector<int32_t, GZServiceAllocator<int32_t>>;
using PoolRects = std::vector<PoolRect, GZServiceAllocator<PoolRect>>; // grown by 0x255f70

// The data of the pool added and removed messages (iid 0xec9108d4): the pool's values when it was posted.
class cPoolSpecData : public cRZUnknown {
public:
    static constexpr uint32_t kIID = 0xec9108d4;
    // The destructor (0x810d30; deleting form 0x810d60) is the compiler's.
    bool QueryInterface(uint32_t riid, void **out) override; // as 0x811dc0
    explicit cPoolSpecData(const PoolRecord &pool)
        : mId(pool.mId), mX(pool.mX), mY(pool.mY), mLevel(pool.mLevel), mWidth(pool.mWidth), mHeight(pool.mHeight),
          mUnidentified20(pool.mUnidentified1c), mUnidentified24(pool.mUnidentified20),
          mUnidentified28(pool.mUnidentified18)
    {
    }
    int32_t mId;      // +0x08
    float mX, mY;     // +0x0c
    int32_t mLevel;   // +0x14
    int32_t mWidth;   // +0x18
    int32_t mHeight;  // +0x1c
    float mUnidentified20;   // +0x20 PoolRecord::mUnidentified1c
    float mUnidentified24;   // +0x24 PoolRecord::mUnidentified20
    int32_t mUnidentified28; // +0x28 PoolRecord::mUnidentified18
};
static_assert(sizeof(cPoolSpecData) == 0x2c, "cPoolSpecData");

// The interface (iid 0x2c900fe6; the face at +8).
class cIWorldPool : public cIWorldLayer {
public:
    // 8: a pool spanning the corners a and b (x, y; the level is a's third word); id -1 takes the next one.
    virtual int32_t AddPool(const float *a, const float *b, int32_t unidentified18, float unidentified1c,
                            float unidentified20, int32_t id) = 0;
    virtual bool RemovePool(int32_t id) = 0;              // 9
    virtual const PoolRecord *GetPool(int32_t id) = 0;    // 10: null when there is none
    virtual void ListPools(PoolIds *out) = 0;             // 11: appends every id
    // 12, 13: the ids of the pools inside, or on the border of, the tile rectangle with corners a and b; appended.
    virtual void ListPoolsInside(PoolIds *out, const int32_t *a, const int32_t *b) = 0;
    virtual void ListPoolsOnBorder(PoolIds *out, const int32_t *a, const int32_t *b) = 0;
    // 14: every pool the rectangle cuts into is cut across its whole width or height, leaving no 1 tile strip.
    virtual bool CutsPoolsCleanly(const int32_t *a, const int32_t *b) = 0;
    // 15: what is left of the pools the rectangle cuts across; appended.
    virtual void ListRemainders(PoolRects *out, const int32_t *a, const int32_t *b) = 0;
    // 16: whether the rectangle and the pools touching it make one rectangle of at most 900 tiles.
    virtual bool CanAddPool(const int32_t *a, const int32_t *b) = 0;
    virtual float DepthAt(const float *position) = 0;     // 17: 2.75 over a pool foundation, else 0
};

class cWorldPool : public cRZUnknown, public cIWorldPool, public cIGZSerializable {
public:
    static constexpr uint32_t kClassId = 0x0c900fdb;
    static constexpr uint32_t kIID = 0x2c900fe6;
    static constexpr uint32_t kSerializableIID = 0xe4fda3d4;
    static constexpr uint32_t kPoolAddedMessage = 0xec910cbc;
    static constexpr uint32_t kPoolRemovedMessage = 0xec910cc2;
    static constexpr float kMaxArea = 900.0f;
    static constexpr float kDepth = 2.75f;

    bool QueryInterface(uint32_t riid, void **out) override; // 0x811e00
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }
    uint32_t Release() override { return cRZUnknown::Release(); }

    bool Init() override;              // 0x811290: remembers the world database (not counted)
    bool Shutdown() override;          // 0x8121e0
    void Write(void *writer) override; // 0x80ff70; eax-ignored: the world database does not read it
    void Load(void *segment) override; // 0x80f1b0; eax-ignored: the world database does not read it
    void Reset() override;             // 0x8112e0; eax-ignored: the world database does not read it
    int32_t AddPool(const float *a, const float *b, int32_t unidentified18, float unidentified1c,
                    float unidentified20, int32_t id) override;                                   // 0x810dc0
    bool RemovePool(int32_t id) override;                                                         // 0x811fc0
    const PoolRecord *GetPool(int32_t id) override;                                               // 0x8117f0
    void ListPools(PoolIds *out) override;                                                        // 0x810d80
    void ListPoolsInside(PoolIds *out, const int32_t *a, const int32_t *b) override;              // 0x8116c0
    void ListPoolsOnBorder(PoolIds *out, const int32_t *a, const int32_t *b) override;            // 0x811540
    bool CutsPoolsCleanly(const int32_t *a, const int32_t *b) override;                           // 0x811350
    void ListRemainders(PoolRects *out, const int32_t *a, const int32_t *b) override;           // 0x8118e0
    bool CanAddPool(const int32_t *a, const int32_t *b) override;                                 // 0x811040
    float DepthAt(const float *position) override;                                                // 0x811840

    bool Write(ifaces::cIGZOStream *stream) override; // 0x8121f0
    bool Read(ifaces::cIGZIStream *stream) override;  // 0x811e60
    uint32_t GetGZCLSID() override { return kClassId; } // 0x811280

    // 0x810fa0: the pool stored under pool.mId (-1: the next id), the id returned.
    int32_t StorePool(PoolRecord pool);

    int32_t mLastId = 0;          // +0x10 the highest id given out (after a load, one above the highest read)
    cIWorldDB *mWorld = nullptr;  // +0x14 set by Init; nothing here reads it
    std::unordered_map<int32_t, PoolRecord> mPools; // +0x18
};
static_assert(sizeof(cWorldPool) == 0x38, "cWorldPool");
static_assert(offsetof(cWorldPool, mLastId) == 0x10 && offsetof(cWorldPool, mWorld) == 0x14 &&
                  offsetof(cWorldPool, mPools) == 0x18,
              "cWorldPool members");

// Entry point of the factory the class director registers.
struct cWorldPoolAdapters {
    static cIWorldPool *__cdecl Create(); // 0x811220: a new pool layer's interface, no reference taken
};

} // namespace nTSWorld
