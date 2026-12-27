#pragma once
// cGZSndDefaultEventHandler (lane 261225zr): does what the sound system's own events ask for (class 0x7dc495cc, iid
// 0xbb523bb2): plays, pauses and resumes a sound, and changes the property cache. 0x10 bytes, /O1, vtable 0xe812cc.
// RVAs 1.18.0.187.
//
// Only the constructor and the destructor name the vtable, and only the factory calls the constructor.
#include "audio/AudioInterfaces.h" // cIGZSndEventHandler
#include "gz/cRZAutoRefCount.h"

#include <cstdint>

class cIGZMessage2Standard;
class cIGZSnd;
class cIGZSndMgr;
class cIGZSndPropertyCache;
class cIGZSndSys;

class cGZSndDefaultEventHandler : public cIGZSndEventHandler {
public:
    static constexpr uint32_t kVTable = 0xe812cc; // the game's
    static constexpr uint32_t kIid = 0xbb523bb2;  // cIGZSndEventHandler

    cGZSndDefaultEventHandler(); // 0xb275b1
    cGZSndDefaultEventHandler(const cGZSndDefaultEventHandler &) = delete;
    cGZSndDefaultEventHandler &operator=(const cGZSndDefaultEventHandler &) = delete;

    static cGZSndDefaultEventHandler *__cdecl Create(); // 0xb22307: the class's COM factory

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0xb278e8
    uint32_t AddRef() override { return ++mRefCount; }       // slot 1, folded 0x148fb0
    uint32_t Release() override;                             // slot 2, 0xb27920
    bool HandleEvent(cIGZUnknown *event) override;           // slot 3, 0xb27661

    virtual ~cGZSndDefaultEventHandler();                    // slot 4, 0xb27642 (0xb27609)

private:
    cRZAutoRefCount<cIGZSnd> GetSound(cIGZMessage2Standard &message) const;
    cIGZSndPropertyCache *GetPropertyCache() const;

    uint32_t mRefCount = 0;                     // +0x04
    cRZAutoRefCount<cIGZSndMgr> mSoundManager;  // +0x08
    cRZAutoRefCount<cIGZSndSys> mSoundSystem;   // +0x0c

    static void CheckLayout();
};
static_assert(sizeof(cGZSndDefaultEventHandler) == 0x10);
