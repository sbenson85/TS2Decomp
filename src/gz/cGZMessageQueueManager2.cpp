#include "gz/cGZMessageQueueManager2.h"

#include "gz/cGZMessageQueue.h"

#include <new>

cGZMessageQueueManager2::cGZMessageQueueManager2()
    : rz::cRZSystemService(kServiceId, kPriority)
{
    mLock = &mCriticalSection;
}

cGZMessageQueueManager2::~cGZMessageQueueManager2() = default;

rz::cRZSystemService *__cdecl cGZMessageQueueManager2::Create() { return new cGZMessageQueueManager2; }

bool cGZMessageQueueManager2::QueryInterface(uint32_t riid, void **out)
{
    if (riid == cIGZMessageQueueManager2::kIid) {
        *out = static_cast<cIGZMessageQueueManager2 *>(this);
        AddRef();
        return true;
    }
    return rz::cRZSystemService::QueryInterface(riid, out);
}

uint32_t cGZMessageQueueManager2::AddRef()
{
    return rz::cRZSystemService::AddRef();
}

uint32_t cGZMessageQueueManager2::Release()
{
    return rz::cRZSystemService::Release();
}

bool cGZMessageQueueManager2::GetMessageQueue(uint32_t id, cIGZMessageQueue2 **out)
{
    cRZLock lock(&mCriticalSection);
    auto it = mQueues.find(id);
    if (it == mQueues.end()) {
        *out = nullptr;
        return false;
    }
    auto *queue = it->second.Get<cIGZMessageQueue2>();
    *out = queue;
    // ORIGINAL-BUG (0xc6763a): dereferences *out to call AddRef without checking for null
    // even though AddMessageQueue (0xc6709f) permits storing a null queue pointer.
    if (queue != nullptr) {
        queue->AddRef();
    }
    return *out != nullptr;
}

bool cGZMessageQueueManager2::AddMessageQueue(uint32_t id, cIGZMessageQueue2 *queue)
{
    cRZLock lock(&mCriticalSection);
    if (mQueues.find(id) != mQueues.end()) {
        return false;
    }
    mQueues.emplace(id, FwRef(queue));
    return true;
}

bool cGZMessageQueueManager2::CreateMessageQueue(uint32_t id)
{
    cRZLock lock(&mCriticalSection);
    if (mQueues.find(id) != mQueues.end()) {
        return false;
    }
    auto *queue = new cGZMessageQueue2();
    mQueues.emplace(id, FwRef(queue));
    return true;
}

bool cGZMessageQueueManager2::RemoveMessageQueue(cIGZMessageQueue2 *queue)
{
    cRZLock lock(&mCriticalSection);
    for (auto it = mQueues.begin(); it != mQueues.end(); ++it) {
        if (it->second.Get<cIGZMessageQueue2>() == queue) {
            mQueues.erase(it);
            return true;
        }
    }
    return false;
}

bool cGZMessageQueueManager2::RemoveMessageQueueById(uint32_t id)
{
    cRZLock lock(&mCriticalSection);
    auto it = mQueues.find(id);
    if (it == mQueues.end()) {
        return false;
    }
    mQueues.erase(it);
    return true;
}

bool cGZMessageQueueManager2::RemoveAllMessageQueues()
{
    cRZLock lock(&mCriticalSection);
    mQueues.clear();
    return true;
}

uint32_t cGZMessageQueueManager2::GetMessageQueueCount()
{
    return static_cast<uint32_t>(mQueues.size());
}

cGZMessageQueueManager2 *__fastcall cGZMessageQueueManager2Adapters::Construct(void *memory, void *)
{
    return ::new (memory) cGZMessageQueueManager2();
}

void __fastcall cGZMessageQueueManager2Adapters::Destruct(cGZMessageQueueManager2 *self, void *)
{
    self->cGZMessageQueueManager2::~cGZMessageQueueManager2();
}

cGZMessageQueueManager2 *__fastcall cGZMessageQueueManager2Adapters::DeletingDestructor(cGZMessageQueueManager2 *self,
                                                                                         void *, uint32_t flags)
{
    self->cGZMessageQueueManager2::~cGZMessageQueueManager2();
    if ((flags & 1u) != 0) {
        ::operator delete(self, sizeof(cGZMessageQueueManager2));
    }
    return self;
}

cRZLock *__fastcall cGZMessageQueueManager2Adapters::ConstructLock(void *memory, void *,
                                                                   rz::cRZThreadSafeObject *owner)
{
    // In classes deriving from cRZThreadSafeObject (such as cGZMessageQueueManager2), the embedded cRZCriticalSection
    // immediately follows the 4-byte cRZThreadSafeObject subobject at byte offset sizeof(rz::cRZThreadSafeObject).
    auto *section = reinterpret_cast<cIGZCriticalSection *>(
        reinterpret_cast<uint8_t *>(owner) + sizeof(rz::cRZThreadSafeObject));
    return ::new (memory) cRZLock(section);
}

bool __fastcall cGZMessageQueueManager2Adapters::QueryInterface(cGZMessageQueueManager2 *self, void *, uint32_t riid,
                                                                void **out)
{
    return self->cGZMessageQueueManager2::QueryInterface(riid, out);
}

bool __fastcall cGZMessageQueueManager2Adapters::GetMessageQueue(cGZMessageQueueManager2 *self, void *, uint32_t id,
                                                                 cIGZMessageQueue2 **out)
{
    return self->cGZMessageQueueManager2::GetMessageQueue(id, out);
}

bool __fastcall cGZMessageQueueManager2Adapters::AddMessageQueue(cGZMessageQueueManager2 *self, void *, uint32_t id,
                                                                 cIGZMessageQueue2 *queue)
{
    return self->cGZMessageQueueManager2::AddMessageQueue(id, queue);
}

bool __fastcall cGZMessageQueueManager2Adapters::CreateMessageQueue(cGZMessageQueueManager2 *self, void *, uint32_t id)
{
    return self->cGZMessageQueueManager2::CreateMessageQueue(id);
}

bool __fastcall cGZMessageQueueManager2Adapters::RemoveMessageQueue(cGZMessageQueueManager2 *self, void *,
                                                                    cIGZMessageQueue2 *queue)
{
    return self->cGZMessageQueueManager2::RemoveMessageQueue(queue);
}

bool __fastcall cGZMessageQueueManager2Adapters::RemoveMessageQueueById(cGZMessageQueueManager2 *self, void *,
                                                                        uint32_t id)
{
    return self->cGZMessageQueueManager2::RemoveMessageQueueById(id);
}

bool __fastcall cGZMessageQueueManager2Adapters::RemoveAllMessageQueues(cGZMessageQueueManager2 *self, void *)
{
    return self->cGZMessageQueueManager2::RemoveAllMessageQueues();
}
