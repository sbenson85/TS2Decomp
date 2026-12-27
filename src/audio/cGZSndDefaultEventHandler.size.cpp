// What the sound system's own events do: see cGZSndDefaultEventHandler.h.
#include "audio/cGZSndDefaultEventHandler.h"

#include "gz/cGZSndMgr.h"
#include "gz/cGZSndSys.h"
#include "gz/cHitTrackPlayerServices.h" // SoundManagerRef, SoundSystemRef
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZSnd.h"
#include "gz/cIGZSndEventStd.h"
#include "gz/cIGZSndFaces.h"

#include <cstddef>

namespace {

// The events. A sound is named by the two halves of its id, and the second may be left out.
enum Event : uint32_t {
    kPlaySound = 1,
    kStopSound = 2,
    kFinishSound = 4,
    kAddObject = 0xca3553d6,         // the object
    kRemoveObject = 0xca3553e7,      // the object
    kSetObjectValue = 0xea355407,    // the object, the key, the value
    kRemoveObjectValue = 0x0a35540c, // the object, the key
    kSetGlobalValue = 0x0a355411,    // the key, the value
    kRemoveGlobalValue = 0x0a355417, // the key
};

uint64_t SoundId(cIGZMessage2Standard &message)
{
    const uint32_t low = message.GetData1();
    const uint32_t high = message.HasData2() ? message.GetData2() : 0;
    return uint64_t(high) << 32 | low;
}

bool NamesSound(uint64_t id) { return static_cast<uint32_t>(id) != 0; }

} // namespace

void cGZSndDefaultEventHandler::CheckLayout()
{
    static_assert(offsetof(cGZSndDefaultEventHandler, mSoundManager) == 0x08);
    static_assert(offsetof(cGZSndDefaultEventHandler, mSoundSystem) == 0x0c);
}

cGZSndDefaultEventHandler::cGZSndDefaultEventHandler()
{
    const SoundSystemRef soundSystem;
    mSoundSystem = soundSystem.Get();
    const SoundManagerRef soundManager;
    mSoundManager = soundManager.Get();
}

cGZSndDefaultEventHandler::~cGZSndDefaultEventHandler() = default;

cGZSndDefaultEventHandler *__cdecl cGZSndDefaultEventHandler::Create() { return new cGZSndDefaultEventHandler; }

bool cGZSndDefaultEventHandler::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cGZSndDefaultEventHandler::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

// The sound the message names, or null.
cRZAutoRefCount<cIGZSnd> cGZSndDefaultEventHandler::GetSound(cIGZMessage2Standard &message) const
{
    cRZAutoRefCount<cIGZSnd> sound;
    const uint64_t id = SoundId(message);
    if (NamesSound(id) && !mSoundManager->CreateObject(id, 0, 0, cIGZSnd::kIid, sound.AsPPVoid())) sound = nullptr;
    return sound;
}

cIGZSndPropertyCache *cGZSndDefaultEventHandler::GetPropertyCache() const
{
    return static_cast<cIGZSndPropertyCache *>(mSoundSystem->GetPropertyCache());
}

// Never says that the event was handled: the other handlers get it too.
bool cGZSndDefaultEventHandler::HandleEvent(cIGZUnknown *event)
{
    cRZAutoRefCount<cIGZMessage2Standard> message;
    event->QueryInterface(cIGZMessage2Standard::kIid, message.AsPPVoid());

    switch (static_cast<cIGZSndEventStd *>(event)->GetEventId()) {
    case kPlaySound:
        if (const uint64_t id = SoundId(*message.Get()); NamesSound(id)) mSoundManager->Play(id);
        break;
    case kStopSound:
        if (const auto sound = GetSound(*message.Get())) sound->Stop();
        break;
    case kFinishSound:
        if (const auto sound = GetSound(*message.Get())) sound->Finish();
        break;
    case kAddObject:
        GetPropertyCache()->AddObject(message->GetData1());
        break;
    case kRemoveObject:
        GetPropertyCache()->RemoveObject(message->GetData1());
        break;
    case kSetObjectValue:
        GetPropertyCache()->SetObjectValue(message->GetData1(), message->GetData2(), message->GetData3());
        break;
    case kRemoveObjectValue:
        GetPropertyCache()->RemoveObjectValue(message->GetData1(), message->GetData2());
        break;
    case kSetGlobalValue:
        GetPropertyCache()->SetGlobalValue(message->GetData1(), message->GetData2());
        break;
    case kRemoveGlobalValue:
        GetPropertyCache()->RemoveGlobalValue(message->GetData1());
        break;
    default:
        break;
    }
    return false;
}
