#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cITSStringPool;

// cTSPooledString (12 bytes): a counted handle on one string of a cITSStringPool, the value cITSStringPool::Acquire
// answers. It holds the pooled text, the pool and the address of the entry's reference count (the word after the text
// in the pool's entry). A copy counts the entry up; dropping a handle counts it down while others remain and hands the
// last reference back to the pool (ReleaseString), which may then free the entry. Two handles are equal when they name
// the same pooled text of the same pool: pooled text is unique per pool, so its address is the string's identity.
class cTSPooledString {
public:
    cTSPooledString() = default;
    cTSPooledString(const char *text, cITSStringPool *pool, int32_t *refCount) noexcept
        : mText(text), mPool(pool), mRefCount(refCount)
    {
    }
    cTSPooledString(const cTSPooledString &other) noexcept
        : mText(other.mText), mPool(other.mPool), mRefCount(other.mRefCount)
    {
        if (mRefCount) ++*mRefCount;
    }
    cTSPooledString &operator=(const cTSPooledString &other) noexcept
    {
        if (&other != this) {
            Drop();
            mText = other.mText;
            mPool = other.mPool;
            mRefCount = other.mRefCount;
            if (mRefCount) ++*mRefCount;
        }
        return *this;
    }
    ~cTSPooledString() { Drop(); }

    const char *Text() const { return mText; }
    friend bool operator==(const cTSPooledString &a, const cTSPooledString &b)
    {
        return a.mText == b.mText && a.mPool == b.mPool;
    }

private:
    inline void Drop() noexcept;

    const char *mText = nullptr;      // +0
    cITSStringPool *mPool = nullptr;  // +4
    int32_t *mRefCount = nullptr;     // +8: the pool entry's count
};
static_assert(sizeof(cTSPooledString) == 0xc, "text, pool, count");

// cITSStringPool (interface id 0xf074e02a; the game's class cTSStringPool, class id 0xf074e038, table 0xeb9ed0): a pool
// of reference-counted unique copies of strings. The object-file references keep their names and their directory
// listings' resource names in one (cTSObjectFileRef.h). With flag 1 set, entries whose count reaches 0 stay until
// PurgeUnused.
class cITSStringPool : public cIGZUnknown {
public:
    static constexpr uint32_t kClassId = 0xf074e038;
    static constexpr uint32_t kIid = 0xf074e02a;

    virtual bool HasFlags(uint32_t flags) = 0;              // slot 3 (0xcd9200)
    virtual void SetFlags(uint32_t flags) = 0;              // slot 4 (0xcd92c0)
    virtual void PurgeUnused() = 0;                         // slot 5 (0xcd9070): frees the entries counted down to 0
    virtual const char *Intern(const char *text) = 0;       // slot 6 (0xcd9150): the pooled copy, counted up
    virtual void ReleaseString(const char *pooled) = 0;     // slot 7 (0xcd9250): counts the entry down
    virtual cTSPooledString Acquire(const char *text) = 0;  // slot 8 (0xcd9120): a handle on the counted-up entry
};

void cTSPooledString::Drop() noexcept
{
    if (mRefCount && *mRefCount >= 2)
        --*mRefCount;
    else if (mPool && mText)
        mPool->ReleaseString(mText);
}
