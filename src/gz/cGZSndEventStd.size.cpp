// cGZSndEventStd (lane 261215y): src/gz/cGZSndEventStd.h. /O1 code in the original.
#include "gz/cGZSndEventStd.h"

#include <new>

#pragma comment(linker, "/alternatename:_ts2_cGZSndEventStd_vftable=??_7cGZSndEventStd@@6BcRZMessage2Standard@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZSndEventStd_event_vftable=??_7cGZSndEventStd@@6BcIGZSndEventStd@@@")
#pragma comment(linker, "/alternatename:_cGZSndEventStd_Constructor=??0cGZSndEventStd@@QAE@IIIII@Z")
#pragma comment(linker, "/alternatename:_cGZSndEventStd_DefaultConstructor=??0cGZSndEventStd@@QAE@XZ")

namespace {

inline rz::cRZFastAllocator<rz::pooled::cGZSndEventStd> &EventPool() { return ts2_rva_10fad94; }
inline cIGZCriticalSection *EventPoolLock() { return &ts2_rva_10fada0; }

struct PoolLock {
    cIGZCriticalSection *lock = EventPoolLock();
    PoolLock() { lock->Lock(); }
    ~PoolLock() { lock->Unlock(); }
};

} // namespace

void *cGZSndEventStd::operator new(size_t size)
{
    if (size != kSize) return ::operator new(size);
    PoolLock lock;
    return EventPool().Alloc();
}

void cGZSndEventStd::operator delete(void *block, size_t size)
{
    if (!block) return;
    if (size != kSize) {
        ::operator delete(block);
        return;
    }
    PoolLock lock;
    EventPool().Free(block);
}

cGZSndEventStd::cGZSndEventStd(uint32_t eventId, uint32_t data1, uint32_t data2, uint32_t data3, uint32_t data4)
    : mEventId(eventId), mHasEventId(true)
{
    cRZMessage2Standard::SetType(kMessageType);
    cRZMessage2Standard::SetData1(data1);
    cRZMessage2Standard::SetData2(data2);
    cRZMessage2Standard::SetData3(data3);
    cRZMessage2Standard::SetData4(data4);
}

cGZSndEventStd::cGZSndEventStd() : mEventId(0), mHasEventId(false)
{
    cRZMessage2Standard::SetType(kMessageType);
}

cIGZSndEventStd *__cdecl cGZSndEventStd::Create() { return new cGZSndEventStd; }

cGZSndEventStd::~cGZSndEventStd() = default;

bool cGZSndEventStd::QueryInterface(uint32_t riid, void **out)
{
    if (riid == cIGZSndEventStd::kIid) {
        *out = static_cast<cIGZSndEventStd *>(this);
        AddRef();
        return true;
    }
    return cRZMessage2Standard::QueryInterface(riid, out);
}

uint32_t cGZSndEventStd::AddRef()
{
    return cRZMessage2Standard::AddRef();
}

uint32_t cGZSndEventStd::Release()
{
    return cRZMessage2Standard::Release();
}

void *cGZSndEventStd::GetVoid1() { return nullptr; }
void cGZSndEventStd::SetVoid1(void *) {}
void *cGZSndEventStd::GetVoid2() { return nullptr; }
void cGZSndEventStd::SetVoid2(void *) {}
void *cGZSndEventStd::GetVoid3() { return nullptr; }
void cGZSndEventStd::SetVoid3(void *) {}
void *cGZSndEventStd::GetVoid4() { return nullptr; }
void cGZSndEventStd::SetVoid4(void *) {}
bool cGZSndEventStd::HasIGZUnknown() { return false; }
bool cGZSndEventStd::HasExtra() { return false; }
void cGZSndEventStd::SetExtra(cIGZUnknown *) {}

bool cGZSndEventStd::IsEvent()
{
    return mHasEventId;
}

uint32_t cGZSndEventStd::GetEventId()
{
    return mEventId;
}

uint32_t cGZSndEventStd::SetEventId(uint32_t id)
{
    mEventId = id;
    mHasEventId = true;
    return id;
}

cIGZMessage2Standard *cGZSndEventStd::AsMessage()
{
    return this;
}
