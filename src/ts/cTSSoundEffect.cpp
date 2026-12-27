#include "ts/cTSSoundEffect.h"
#include "rz/ServiceGetters.h"

#include "audio/cTSAudioEvent.h" // cITSAudioEvent
#include "gz/cIGZCOM.h"
#include "rz/StaticGetters.h"
#include "ts/EffectsPosition.h"
#include "ts/cTSCompDescription.h"

#include <bit>
#include <new>

using fx::Add;
using fx::EffectsTransform;

namespace {

constexpr uint32_t kMessageClass = 0xcbc79579; // the director's message to the sound renderer
constexpr uint32_t kMessageIid = 0x0bc7957d;

// A message made by the director framework, null when it can't (the holder drops its reference when it goes).
struct Message {
    fx::CountedRef<cIGZUnknown> mRef;
    bool Make()
    {
        cIGZCOM *com = GZCOM();
        mRef.Reset();
        void *raw = nullptr;
        const bool ok = uint8_t(com->GetClassObject(kMessageClass, kMessageIid, &raw)) != 0;
        mRef.Adopt(static_cast<cIGZUnknown *>(raw));
        return ok;
    }
    cITSAudioEvent *Get() const { return static_cast<cITSAudioEvent *>(mRef.Get()); }
};

// Keys of the message's words.
constexpr uint32_t kKeySound = 0x0bd63077;
constexpr uint32_t kKeyHandle = 0x6bd63081;
constexpr uint32_t kKeyOwner = 0xac5b5b4f;
constexpr uint32_t kKeyMode = 0x8bd63087;
constexpr uint32_t kKeyFlag = 0x8bd63096;
constexpr uint32_t kKeyVolume = 0x0bd63084;
constexpr uint32_t kKeyPosition = 0x6bd63530;

} // namespace

cTSSoundEffect::cTSSoundEffect(const cTSSoundDescription *description)
    : mDescription(description), mRunning(false), mHandle(0), mElapsed(0), mNextRepeat(0)
{
}

cITSComponentEffect *__cdecl cTSSoundEffect::Create(const cTSSoundDescription *description)
{
    return new (std::nothrow) cTSSoundEffect(description);
}

void cTSSoundEffect::Start(uint32_t)
{
    if (mRunning) return;
    mService.Assign(static_cast<cIGZUnknown *>(GetCachedSoundProbe()));
    mElapsed = 0;
    mNextRepeat = 0;
    mHandle = std::bit_cast<uint32_t>(this);
    if (mService.Get()) {
        Message message;
        if (message.Make()) {
            message.Get()->SetEventId(0xea451903);
            message.Get()->SetUint32(kKeySound, mDescription->mSound);
            message.Get()->SetUint32(kKeyHandle, mHandle);
            message.Get()->SetUint32(kKeyOwner, 0);
            message.Get()->SetUint32(kKeyMode, 0);
            message.Get()->SetUint32(kKeyFlag, mDescription->mFlags & 1);
            if ((mDescription->mFlags >> 1) & 1) message.Get()->SetFloat(kKeyVolume, mDescription->mVolume);
            static_cast<cITSSoundEffectRenderer *>(mService.Get())->Send(message.Get());
        }
    }
    mRunning = true;
}

void cTSSoundEffect::Stop(uint32_t how)
{
    if (!mRunning) return;
    mRunning = false;
    if (!mService.Get()) return;
    Message message;
    if (message.Make()) {
        message.Get()->SetEventId(0x6a451908);
        message.Get()->SetUint32(kKeyHandle, mHandle);
        message.Get()->SetUint32(kKeyFlag, how == 1);
        static_cast<cITSSoundEffectRenderer *>(mService.Get())->Send(message.Get());
    }
    mService.Reset();
}

void cTSSoundEffect::AddToScene(void *step, void *)
{
    const float elapsed = Add(std::bit_cast<float>(step), mElapsed);
    mElapsed = elapsed;
    const float period = mDescription->mRepeatPeriod;
    if (period > 0.0f && elapsed > mNextRepeat) {
        mNextRepeat = Add(period, elapsed);
        if (mService.Get()) {
            Message message;
            if (message.Make()) {
                message.Get()->SetEventId(0xca45190f);
                message.Get()->SetUint32(kKeyHandle, mHandle);
                message.Get()->SetVector3(kKeyPosition, mPosition);
                static_cast<cITSSoundEffectRenderer *>(mService.Get())->Send(message.Get());
            }
        }
    }
    const float duration = mDescription->mDuration;
    if (duration > 0.0f && duration < mElapsed) Stop(1);
}

void cTSSoundEffect::Update(const EffectsTransform *local, const EffectsTransform *parent)
{
    fx::EffectPosition(local, parent, mPosition);
}
