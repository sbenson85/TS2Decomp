// nTSSG::cVideoBroadcastReceiver (lane 261124a): src/sg/cVideoBroadcastReceiver.h.
#include "sg/cVideoBroadcastReceiver.h"

#include "audio/cTSAudioEvent.h"        // cITSAudioEvent
#include "audio/cTSAudioSoundManager.h" // cITSAudioSoundManager
#include "game/vtable.h"                // As
#include "gz/cGZAny.h"                  // gz::AnyFloat32
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPropertySet.h" // GZServiceString
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZFrameWork.h"
#include "ifaces/cIGZPropertySetString.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h" // RZFramework, TSGlobals, ScopedRef
#include "rz/StaticGetters.h"    // GZCOM

#include <bit>
#include <new>

namespace nTSSG {

namespace {

constexpr uint32_t kSoundManagerIid = 0x4ba8123a;

// The stream's sound parameters (Start's first event, handed to the sound manager) and the renderer events' keys.
enum : uint32_t {
    kStreamKey = 0xffcc156f, kPriorityKey = 0xff595ffd, kGainKey = 0xffff4e79, kBufferKey = 0xff050a94,
    kChannelsKey = 0xffaab623, kBuffer2Key = 0xffa6a614, kVolumeKey = 0xff90aac8, kVolumeScaleKey = 0xff53dbf3,
    kFormatKey = 0xff099db2,
    kInstanceKey = 0x6bd63081, kPlayModeKey = 0x8bd63087, kObjectKey = 0xac5b5b4f, kFlagKey = 0x8bd63096,
};
constexpr float kVolumeScale = 1024.0f; // the image's 0xdaa930: "tvVolume" 1.0 is 0x400
constexpr uint32_t kBufferCount = 32;
constexpr uint32_t kVolumeScaleInt = 1024;

// A framework system service (the GetSystemService of the framework 0x14323f gives), counted; null without either.
void GetService(uint32_t id, uint32_t iid, void **out)
{
    if (cIGZFrameWork *const framework = RZFramework()) framework->GetSystemService(id, iid, out);
}

using EventRef = cRZAutoRefCount<cITSAudioEvent>;

// A new audio event from the director framework's class 0xcbc79579 (the slot left null when it gives none).
void NewEvent(EventRef &event)
{
    GZCOM()->GetClassObject(cVideoBroadcastReceiver::kEventClass, cITSAudioEvent::kIid, event.AsPPVoid());
}

} // namespace

cVideoBroadcastReceiver::cVideoBroadcastReceiver(uint32_t objectId, uint32_t ownerValue, uint32_t soundChannel,
                                                 uint8_t useOwnerValue, uint8_t stopToMinusOne)
    : mObjectId(objectId), mOwnerValue(ownerValue), mSoundChannel(soundChannel), mUseOwnerValue(useOwnerValue),
      mStopToMinusOne(stopToMinusOne)
{
}

cVideoBroadcastReceiver::~cVideoBroadcastReceiver() = default;

bool cVideoBroadcastReceiver::CreateRenderer()
{
    ScopedRef renderer{nullptr};
    GetService(kRendererId, kRendererIid, &renderer.mObject);
    mRenderer.Assign(static_cast<cIGZUnknown *>(renderer.mObject));
    renderer.ReleaseObject();
    return true;
}

bool cVideoBroadcastReceiver::ReleaseObjects()
{
    mRenderer.Reset();
    mStream.Reset();
    return true;
}

void cVideoBroadcastReceiver::SetObjectOwnerWord(uint32_t value)
{
    cITSGlobals *const globals = TSGlobals();
    if (!globals) return;
    ifaces::GscObjectTable *const table = globals->GetObjectTable();
    cRZAutoRefCount<cIGZUnknown> object;
    object.Assign(static_cast<cIGZUnknown *>(table->FindObject(mObjectId)));
    if (object && As<ifaces::cTSObject>(object.Get())->GetOwnerWordCount() > static_cast<int16_t>(kOwnerWord))
        As<cITSOwnerWordTarget>(object.Get())->SetOwnerWord(kOwnerWord, value);
}

bool cVideoBroadcastReceiver::OpenSound(cITSAudioSoundManager *soundManager)
{
    // The stream's format word (slot 12 asked twice, as the image does).
    cIBroadcastAudioStream *const stream = As<cIBroadcastAudioStream>(mStream.Get());
    const uint32_t format = stream->GetFormat() ? stream->GetFormat()->mFormat : 0;
    ScopedRef settings{nullptr};
    GetService(kSettingsId, kSettingsIid, &settings.mObject);
    gz::AnyFloat32 volume(1.0f);
    if (settings.mObject) {
        GZServiceString key("tvVolume");
        As<ifaces::cIGZPropertySetString>(settings.mObject)->GetPropertyValue(&key, static_cast<cIGZAny *>(&volume));
    }
    // _ftol3: truncated through 64 bits.
    const uint32_t scaled = static_cast<uint32_t>(static_cast<int64_t>(volume.mValue * kVolumeScale));
    bool result = true;
    {
        EventRef open;
        NewEvent(open);
        if (open) {
            open->SetUint32(kStreamKey, 1);
            open->SetUint32(kPriorityKey, 100);
            open->SetUint32(kGainKey, 100);
            open->SetUint32(kBufferKey, kBufferCount);
            open->SetUint32(kChannelsKey, 4);
            open->SetUint32(kBuffer2Key, kBufferCount);
            open->SetUint32(kVolumeKey, scaled);
            open->SetUint32(kVolumeScaleKey, kVolumeScaleInt);
            open->SetUint32(kFormatKey, format);
            mInstance = std::bit_cast<uint32_t>(this);
            if (!soundManager->Request22(mSoundChannel, 0, mInstance, open.Get())) {
                result = false;
            } else {
                EventRef attach;
                NewEvent(attach);
                bool refused = false;
                if (attach) {
                    attach->SetEventId(kAttachStreamEvent);
                    attach->SetUint32(kInstanceKey, mInstance);
                    attach->AsMessage()->SetIGZUnknown(mStream.Get());
                    refused = !As<cIGZSndSys>(mRenderer.Get())->DispatchEvent(attach.Get());
                }
                if (refused) {
                    soundManager->Request27(mInstance, 0);
                    result = false;
                } else {
                    EventRef play;
                    NewEvent(play);
                    if (play) {
                        play->SetEventId(kPlayEvent);
                        play->SetUint32(kInstanceKey, mInstance);
                        play->SetUint32(kPlayModeKey, 7);
                        play->SetUint32(kObjectKey, mObjectId);
                        play->SetUint32(kFlagKey, 1);
                        if (!As<cIGZSndSys>(mRenderer.Get())->DispatchEvent(play.Get())) {
                            soundManager->Request27(mInstance, 0);
                            result = false;
                        }
                    }
                }
            }
        }
    }
    settings.ReleaseObject();
    return result;
}

bool cVideoBroadcastReceiver::Start()
{
    ScopedRef soundManager{nullptr};
    GetService(kSoundManagerId, kSoundManagerIid, &soundManager.mObject);
    bool result = true;
    if (mRenderer.Get() && soundManager.mObject) {
        if (!mStream.Get()) result = false;
        else result = OpenSound(static_cast<cITSAudioSoundManager *>(soundManager.mObject));
        // Only a played sound (or one without an event object) goes on to the owner word.
        if (result) SetObjectOwnerWord(mUseOwnerValue ? (mOwnerValue & 0xffff) : 1);
    } else {
        SetObjectOwnerWord(mUseOwnerValue ? (mOwnerValue & 0xffff) : 1);
    }
    soundManager.ReleaseObject();
    return result;
}

bool cVideoBroadcastReceiver::Stop()
{
    ScopedRef soundManager{nullptr};
    GetService(kSoundManagerId, kSoundManagerIid, &soundManager.mObject);
    if (mRenderer.Get() && soundManager.mObject && mInstance) {
        EventRef stop;
        NewEvent(stop);
        if (stop) {
            stop->SetEventId(kStopEvent);
            stop->SetUint32(kInstanceKey, mInstance);
            stop->SetUint32(kFlagKey, 1);
            As<cIGZSndSys>(mRenderer.Get())->DispatchEvent(stop.Get());
        }
        mInstance = 0;
    }
    SetObjectOwnerWord(mStopToMinusOne ? 0xffffffffu : 2u);
    soundManager.ReleaseObject();
    return true;
}

// ---- the RVA hooks' entry points ----

cVideoBroadcastReceiver *__fastcall cVideoBroadcastReceiverAdapters::Construct(Self *memory, void *, uint32_t objectId,
                                                                                uint32_t ownerValue,
                                                                                uint32_t soundChannel,
                                                                                uint32_t useOwnerValue,
                                                                                uint32_t stopToMinusOne)
{
    return ::new (memory) Self(objectId, ownerValue, soundChannel, static_cast<uint8_t>(useOwnerValue),
                               static_cast<uint8_t>(stopToMinusOne));
}

void __fastcall cVideoBroadcastReceiverAdapters::Destruct(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->Self::~Self();
}

cVideoBroadcastReceiver *__fastcall cVideoBroadcastReceiverAdapters::DeletingDestructor(Self *self, void *,
                                                                                         uint32_t flags)
{
    [[msvc::forceinline_calls]] self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}

bool __fastcall cVideoBroadcastReceiverAdapters::CreateRenderer(Self *self, void *) { return self->CreateRenderer(); }
bool __fastcall cVideoBroadcastReceiverAdapters::ReleaseObjects(Self *self, void *) { return self->ReleaseObjects(); }
bool __fastcall cVideoBroadcastReceiverAdapters::Start(Self *self, void *) { return self->Start(); }
bool __fastcall cVideoBroadcastReceiverAdapters::Stop(Self *self, void *) { return self->Stop(); }

} // namespace nTSSG
