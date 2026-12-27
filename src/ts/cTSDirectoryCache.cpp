#include "ts/cTSDirectoryCache.h"

#include "gz/cIGZCOM.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/StaticGetters.h"

// 0x1f20a0 (the deleting destructor; the complete one is inlined in it): the listings are cleared first (each pooled name
// handing its text back to the pool once its last handle is dropped), then the emptied map goes. The explicit clear
// keeps the original's order of frees: the nodes before the bucket vector and the head node.
cTSDirectoryCache::~cTSDirectoryCache()
{
    mListings.clear();
}

bool cTSDirectoryCache::Forget(uint32_t group)
{
    mListings.erase(group);
    return true;
}

void cTSDirectoryCache::Startup()
{
    DirectoryCache() = new cTSDirectoryCache;
    cRZAutoRefCount<cITSStringPool> pool;
    GZCOM()->GetClassObject(cITSStringPool::kClassId, cITSStringPool::kIid, pool.AsPPVoid());
    // ORIGINAL-BUG: no check that the director made the pool; the game always registers class 0xf074e038.
    ObjectStringPool() = pool.Get();
    ObjectStringPool()->AddRef();
    ObjectStringPool()->SetFlags(1);
}

void cTSDirectoryCache::Shutdown()
{
    delete DirectoryCache();
    DirectoryCache() = nullptr;
    ObjectStringPool()->PurgeUnused();
    ObjectStringPool()->Release();
    ObjectStringPool() = nullptr;
}

