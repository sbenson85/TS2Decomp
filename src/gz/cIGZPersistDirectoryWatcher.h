#pragma once
#include <cstdint>

#include "gz/cIGZUnknown.h"

class cIGZMessageTarget2;
class cIGZString;

// cIGZPersistDirectoryWatcher (COM class 0xe953da68, interface 0xe953da64; vtable 0xe61184, 15 slots including dtor).
class cIGZPersistDirectoryWatcher : public cIGZUnknown {
public:
    static constexpr uint32_t kClassId = 0xe953da68;
    static constexpr uint32_t kIID = 0xe953da64;

    virtual uint32_t GetWatchFlags() = 0;                                                  // slot 3 (0x147770)
    virtual bool Init() = 0;                                                               // slot 4 (0x144910)
    virtual bool Shutdown() = 0;                                                           // slot 5 (0x9c1930)
    virtual bool Start() = 0;                                                              // slot 6 (0x9c1970)
    virtual bool Stop() = 0;                                                               // slot 7 (0x9c19f0)
    virtual void SetTarget(cIGZMessageTarget2 *target) = 0;                                // slot 8 (0x9c1900)
    virtual void SetUserData(uint32_t data) = 0;                                           // slot 9 (0x3bdc80)
    // slot 10 (0x9c18b0, ret 0xc): directory to watch, notify filter, and subtree/watch flags (cFileParser passes bool subtree).
    virtual void SetDirectory(cIGZString *directory, uint32_t filter, uint32_t subtree) = 0;
    virtual bool IsRunning() = 0;                                                          // slot 11 (0x9c1690)
    virtual bool GetDirectory(cIGZString *out) = 0;                                        // slot 12 (0x9c15a0)
    virtual uint32_t GetNotifyFilter() = 0;                                                // slot 13 (0x15f390)
};
