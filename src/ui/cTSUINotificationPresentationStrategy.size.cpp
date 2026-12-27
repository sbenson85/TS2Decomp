#include "ui/cTSUINotificationPresentationStrategy.h"

#include <new>

#pragma comment(linker, "/alternatename:_ts2_cTSUINotificationPresentationStrategy_vftable=??_7cTSUINotificationPresentationStrategy@@6B@")

// 0x7acd01
cTSUINotificationPresentationStrategy::cTSUINotificationPresentationStrategy() : mRefCount(0), mFlags(1), mVisible(true)
{
    static_assert(offsetof(cTSUINotificationPresentationStrategy, mRefCount) == 4);
    static_assert(offsetof(cTSUINotificationPresentationStrategy, mFlags) == 8);
    static_assert(offsetof(cTSUINotificationPresentationStrategy, mVisible) == 0xc);
}

// 0x7acd3f
bool cTSUINotificationPresentationStrategy::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv || riid != kIid) return false;
    *ppv = static_cast<cITSUINotificationPresentationStrategy *>(this);
    AddRef();
    return true;
}

// 0x7acd61: the last reference (a count of 0 or 1) destroys the object through the deleting destructor.
uint32_t cTSUINotificationPresentationStrategy::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

namespace cTSUINotificationPresentationStrategyAdapters {

void *__fastcall Construct(void *self, void *) { return ::new (self) cTSUINotificationPresentationStrategy(); }
void __fastcall Destruct(void *self, void *)
{
    static_cast<cTSUINotificationPresentationStrategy *>(self)->cTSUINotificationPresentationStrategy::~cTSUINotificationPresentationStrategy();
}
bool __fastcall QueryInterface(void *self, void *, uint32_t riid, void **ppv)
{
    return static_cast<cTSUINotificationPresentationStrategy *>(self)->cTSUINotificationPresentationStrategy::QueryInterface(riid, ppv);
}

} // namespace cTSUINotificationPresentationStrategyAdapters
