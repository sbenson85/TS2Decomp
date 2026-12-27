#pragma once
#include "game/game.h"
#include "game/vtable.h"
#include "gz/cIGZUnknown.h"

#include <cstdint>
#include <cstring>
#include <emmintrin.h>

// Helpers shared by the AnimPaths group (lane 261119c, row AN-4a): cWayPoint, cPathData (and its Linear and Cubic
// kinds) and cPath. All of these classes are COM objects with virtual bases: a primary vtable at +0, a vbptr at +4
// (its words relative to +4), a vtordisp word before each virtual base. RVAs are 1.18.0.187.
namespace nGZSceneDBAnim::paths {

inline uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }
inline const uint8_t *Bytes(const void *p) { return static_cast<const uint8_t *>(p); }
inline void StoreWord(void *at, uint32_t value) { std::memcpy(at, &value, 4); }
inline uint32_t LoadWord(const void *at)
{
    uint32_t w;
    std::memcpy(&w, at, 4);
    return w;
}
// The vbtable whose pointer is stored at `at`.
inline const int32_t *VbTableAt(const void *at)
{
    const int32_t *table;
    std::memcpy(&table, at, 4);
    return table;
}
// The subobject `word` of the vbptr at `vbptr` (vbptr + vbtable[word]).
inline uint8_t *ThroughVbTable(void *vbptr, int word) { return Bytes(vbptr) + VbTableAt(vbptr)[word]; }

// A counted interface reference's cIGZUnknown: the interface's own vbptr at +4, its word 1. AddRef is slot 1,
// Release slot 2 there.
inline void AddRefThrough(void *iface)
{
    static_cast<cIGZUnknown *>(static_cast<void *>(ThroughVbTable(Bytes(iface) + 4, 1)))->AddRef();
}
inline void ReleaseThrough(void *iface)
{
    static_cast<cIGZUnknown *>(static_cast<void *>(ThroughVbTable(Bytes(iface) + 4, 1)))->Release();
}

// The element of the classes' interface vectors (cWayPoint's +0x28, cPath's +0xc): a counted pointer to an interface
// that reaches its cIGZUnknown through its own vbptr. The copy constructor AddRefs the new pointer; the copy assignment
// does nothing for itself or the same pointer, else AddRefs the new one, stores it and releases the old one; the
// destructor releases. No move operations (the vector's moves copy, as the original's do).
class InterfaceRef {
public:
    InterfaceRef() = default;
    explicit InterfaceRef(void *p) : mPointer(p)
    {
        if (mPointer) AddRefThrough(mPointer);
    }
    InterfaceRef(const InterfaceRef &other) : mPointer(other.mPointer)
    {
        if (mPointer) AddRefThrough(mPointer);
    }
    InterfaceRef &operator=(const InterfaceRef &other)
    {
        if (this != &other && mPointer != other.mPointer) {
            void *const old = mPointer;
            if (other.mPointer) AddRefThrough(other.mPointer);
            mPointer = other.mPointer;
            if (old) ReleaseThrough(old);
        }
        return *this;
    }
    ~InterfaceRef()
    {
        if (mPointer) ReleaseThrough(mPointer);
    }
    void *Get() const { return mPointer; }
    // For an out parameter that hands over a counted reference: the one held (if any) released first.
    void **Out()
    {
        if (void *const old = mPointer) {
            mPointer = nullptr;
            ReleaseThrough(old);
        }
        return &mPointer;
    }

private:
    void *mPointer = nullptr;
};
static_assert(sizeof(InterfaceRef) == 4, "a counted pointer is one word");

// The classes' element pools (cWayPoint 0x10656f0, cPathDataCubic 0x1065ed0, cLocoCycle 0x1067bcc): four words, the
// element size, the block size, the list of blocks and the free list.
//   Take: pops the free list; when it is empty, first takes a block from RZMemory::Malloc (block size + 8), links it
//   into the block list (its first word) and threads its elements, from block + 4, into the free list (the last link
//   null). A Malloc failure is not checked (the original writes through null).
//   Give: an element back onto the free list (null ignored).
struct Pool {
    uint32_t elementSize;
    uint32_t blockSize;
    void *blocks;
    void *freeList;
};
static_assert(sizeof(Pool) == 16);
void *PoolTake(Pool &pool);
void PoolGive(Pool &pool, void *element);

// ---- SSE scalar arithmetic in the original's operand order: of two NaNs the first operand's, quieted ----
inline float QuietNaN(float v)
{
    uint32_t bits;
    std::memcpy(&bits, &v, 4);
    bits |= 0x00400000u;
    std::memcpy(&v, &bits, 4);
    return v;
}
inline float Add(float a, float b) { return a != a ? QuietNaN(a) : a + b; }
inline float Sub(float a, float b) { return a != a ? QuietNaN(a) : a - b; }
inline float Mul(float a, float b) { return a != a ? QuietNaN(a) : a * b; }
inline float Div(float a, float b) { return a != a ? QuietNaN(a) : a / b; }
// The square root the original takes of a float: widened (cvtps2pd), sqrtsd, narrowed (cvtsd2ss) in MXCSR's rounding
// (lane 261119d).
inline float Root(float v)
{
    return static_cast<float>(_mm_cvtsd_f64(_mm_sqrt_sd(_mm_setzero_pd(), _mm_set_sd(static_cast<double>(v)))));
}

} // namespace nGZSceneDBAnim::paths
