// The size-built foundations helpers (/O1 modules): 0x141533, 0xc260bc, 0xc9bff9. Declarations: rz/FoundationsHelpers.h.
#include "rz/FoundationsHelpers.h"

#include "game/vtable.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/cGZFramework.h"
#include "rz/Singleton_20ddfb.h" // RZFramework (0x1427b5)

namespace {

constexpr uint32_t kSettingsDelegateId = 0x9b3798f7, kSettingsDelegateIid = 0xfb3798e8;

} // namespace

KeyRefPair *KeyRefPair::Construct(const uint32_t *key, void *const *ref)
{
    mKey[0] = key[0];
    mKey[1] = key[1];
    mRef = *ref;
    if (mRef) static_cast<cIGZUnknown *>(mRef)->AddRef();
    return this;
}

ServiceRefHolder *ServiceRefHolder::AcquireSettingsDelegate()
{
    mObject = nullptr;
    if (cIGZFrameWork *service = RZFramework()) {
        As<ifaces::cGZFramework>(service)->GetSystemService(kSettingsDelegateId, kSettingsDelegateIid, &mObject);
    }
    return this;
}

namespace nGZLog {

LevelMap::iterator *__fastcall LogTableAdapters::FindLogTableEntry(LevelMap *self, void *, LevelMap::iterator *out, const LogString &key)
{
    *out = self->find(key);
    return out;
}

} // namespace nGZLog
