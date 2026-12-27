#pragma once
// cGZMessageQueueManager2 (lane 261215b): the framework's registry of named/id-keyed cIGZMessageQueue2 instances.
// Inherits cIGZMessageQueueManager2 (+0, vtable 0xe9e5f0, 10 slots), rz::cRZSystemService (+4, vtables 0xe9e61c and
// 0xe9e654), and rz::cRZThreadSafeObject (+0x20). Size 0x34 bytes. RVAs are 1.18.0.187.
#include "gz/Framework.h" // FwRef
#include "gz/cIGZMessageQueue2.h"
#include "gz/cIGZUnknown.h"
#include "rz/RZSystemServiceBase.h"
#include "rz/cRZCriticalSection.h"
#include "rz/cRZLock.h"

#include <cstddef>
#include <cstdint>
#include <map>

class cIGZMessageQueueManager2 : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x652294bc;

    virtual bool GetMessageQueue(uint32_t id, cIGZMessageQueue2 **out) = 0; // slot 3 (0xc67604)
    virtual bool AddMessageQueue(uint32_t id, cIGZMessageQueue2 *queue) = 0; // slot 4 (0xc6709f)
    virtual bool CreateMessageQueue(uint32_t id) = 0;                        // slot 5 (0xc66ff9)
    virtual bool RemoveMessageQueue(cIGZMessageQueue2 *queue) = 0;           // slot 6 (0xc67efe)
    virtual bool RemoveMessageQueueById(uint32_t id) = 0;                    // slot 7 (0xc67eb1)
    virtual bool RemoveAllMessageQueues() = 0;                               // slot 8 (0xc67c32)
    virtual uint32_t GetMessageQueueCount() = 0;                             // slot 9 (folded 0x1457d0)
};

class cGZMessageQueueManager2 : public cIGZMessageQueueManager2,
                                public rz::cRZThreadSafeObject,
                                public rz::cRZSystemService {
public:
    static constexpr uint32_t kVTable = 0xe9e5f0;
    static constexpr uint32_t kSystemVTable = 0xe9e61c;
    static constexpr uint32_t kUnknownVTable = 0xe9e654;
    static constexpr uint32_t kServiceId = 0x64fa8434;
    static constexpr int32_t kPriority = 5000000; // 0x4c4b40

    cGZMessageQueueManager2();           // 0xc66b38
    ~cGZMessageQueueManager2() override; // 0xc66cb3; deleting 0xc66e78 (+8 slot 3 thunk 0xc66e23)

    // 0xc673ad: a new one, not counted; its system service face (the COM director's class 0x452294df).
    static rz::cRZSystemService *__cdecl Create();

    cGZMessageQueueManager2(const cGZMessageQueueManager2 &) = delete;
    cGZMessageQueueManager2 &operator=(const cGZMessageQueueManager2 &) = delete;

    // cIGZUnknown (all three faces)
    bool QueryInterface(uint32_t riid, void **out) override; // 0xc67ad0 (+4 thunk 0xc67af2, +8 thunk 0xc67afa)
    uint32_t AddRef() override;                              // folded 0x145240 -> cRZUnknownMT::AddRef
    uint32_t Release() override;                             // 0x1a85b0 -> cRZUnknownMT::Release

    // cIGZMessageQueueManager2
    bool GetMessageQueue(uint32_t id, cIGZMessageQueue2 **out) override; // 0xc67604
    bool AddMessageQueue(uint32_t id, cIGZMessageQueue2 *queue) override; // 0xc6709f
    bool CreateMessageQueue(uint32_t id) override;                        // 0xc66ff9
    bool RemoveMessageQueue(cIGZMessageQueue2 *queue) override;           // 0xc67efe
    bool RemoveMessageQueueById(uint32_t id) override;                    // 0xc67eb1
    bool RemoveAllMessageQueues() override;                               // 0xc67c32
    uint32_t GetMessageQueueCount() override;                             // folded 0x1457d0

    cRZCriticalSection mCriticalSection; // +0x24 (mLock at +0x20 points here)
    std::map<uint32_t, FwRef> mQueues;   // +0x2c
};
static_assert(sizeof(cGZMessageQueueManager2) == 0x34, "cGZMessageQueueManager2 size");
static_assert(offsetof(cGZMessageQueueManager2, mRefCount) == 0x0c, "cGZMessageQueueManager2 layout");
static_assert(offsetof(cGZMessageQueueManager2, mServiceId) == 0x10, "cGZMessageQueueManager2 layout");
static_assert(offsetof(cGZMessageQueueManager2, mLock) == 0x20, "cGZMessageQueueManager2 layout");
static_assert(offsetof(cGZMessageQueueManager2, mCriticalSection) == 0x24, "cGZMessageQueueManager2 layout");
static_assert(offsetof(cGZMessageQueueManager2, mQueues) == 0x2c, "cGZMessageQueueManager2 layout");

struct cGZMessageQueueManager2Adapters {
    static cGZMessageQueueManager2 *__fastcall Construct(void *memory, void *edx);                         // 0xc66b38
    static void __fastcall Destruct(cGZMessageQueueManager2 *self, void *edx);                             // 0xc66cb3
    static cGZMessageQueueManager2 *__fastcall DeletingDestructor(cGZMessageQueueManager2 *self, void *edx,
                                                                  uint32_t flags);                         // 0xc66e78
    static cRZLock *__fastcall ConstructLock(void *memory, void *edx, rz::cRZThreadSafeObject *owner);     // 0xc66c16
    static bool __fastcall QueryInterface(cGZMessageQueueManager2 *self, void *edx, uint32_t riid,
                                          void **out);                                                     // 0xc67ad0
    static bool __fastcall GetMessageQueue(cGZMessageQueueManager2 *self, void *edx, uint32_t id,
                                           cIGZMessageQueue2 **out);                                       // 0xc67604
    static bool __fastcall AddMessageQueue(cGZMessageQueueManager2 *self, void *edx, uint32_t id,
                                           cIGZMessageQueue2 *queue);                                      // 0xc6709f
    static bool __fastcall CreateMessageQueue(cGZMessageQueueManager2 *self, void *edx, uint32_t id);      // 0xc66ff9
    static bool __fastcall RemoveMessageQueue(cGZMessageQueueManager2 *self, void *edx,
                                              cIGZMessageQueue2 *queue);                                   // 0xc67efe
    static bool __fastcall RemoveMessageQueueById(cGZMessageQueueManager2 *self, void *edx, uint32_t id);  // 0xc67eb1
    static bool __fastcall RemoveAllMessageQueues(cGZMessageQueueManager2 *self, void *edx);               // 0xc67c32
};
