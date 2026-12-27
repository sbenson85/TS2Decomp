#pragma once
// The second message queue's interface, used by gz/cGZMessageQueue.h (its class) and gz/cGZMessageServer2.h. RVAs are
// 1.18.0.187.
#include "gz/cIGZMessage2Standard.h" // cIGZMessage2
#include "gz/cIGZUnknown.h"

#include <cstdint>

// cIGZMessageQueue2: a locked FIFO of counted cIGZMessage2 pointers with an event raised when the first message arrives
// (the Wait* slots block on it). Slot meanings from cGZMessageQueue2's bodies (vtable 0xe9e588, 25 slots). A message's
// type is its slot 4 (GetType), equality its slot 6 (IsEqual). The out slots hand out a counted message (null and false
// when there is none).
class cIGZMessageQueue2 : public cIGZUnknown {
public:
    virtual void PushBack(cIGZMessage2 *message) = 0;                      // 3 0xc679e6 (ret 4): counted
    virtual void PushFront(cIGZMessage2 *message) = 0;                     // 4 0xc67a3e (ret 4)
    virtual bool RemoveFirstWithType(uint32_t type) = 0;                   // 5 0xc67cb7 (ret 4)
    virtual bool RemoveFirst(cIGZMessage2 *message) = 0;                   // 6 0xc67c63 (ret 4): the first equal one
    virtual bool RemoveLastWithType(uint32_t type) = 0;                    // 7 0xc67d5e (ret 4)
    virtual bool RemoveLast(cIGZMessage2 *message) = 0;                    // 8 0xc67d09 (ret 4)
    virtual uint32_t RemoveAllWithType(uint32_t type) = 0;                 // 9 0xc67bd3 (ret 4): the count removed
    virtual uint32_t RemoveAll(cIGZMessage2 *message) = 0;                 // 10 0xc67b72 (ret 4): the count removed
    virtual uint32_t Clear() = 0;                                          // 11 0xc67b4b: the count before
    virtual uint32_t FrontType() = 0;                                      // 12 0xc679b4: 0 when empty
    virtual uint32_t BackType() = 0;                                       // 13 0xc6793f: 0 when empty
    virtual bool ContainsType(uint32_t type) = 0;                          // 14 0xc678ba (ret 4)
    virtual bool Front(cIGZMessage2 **out) = 0;                            // 15 0xc67972 (ret 4)
    virtual bool Back(cIGZMessage2 **out) = 0;                             // 16 0xc678fc (ret 4)
    virtual bool Find(cIGZMessage2 *message, cIGZMessage2 **out) = 0;      // 17 0xc67862 (ret 8): the first equal one
    virtual bool PopFront(cIGZMessage2 **out) = 0;                         // 18 0xc6753f (ret 4)
    virtual bool PopBack(cIGZMessage2 **out) = 0;                          // 19 0xc674b9 (ret 4)
    virtual bool WaitPopFront(cIGZMessage2 **out) = 0;                     // 20 0xc6758e (ret 4)
    virtual bool WaitPopBack(cIGZMessage2 **out) = 0;                      // 21 0xc6750a (ret 4)
    virtual uint32_t Size() = 0;                                           // 22 shared 0xc675c3
};
