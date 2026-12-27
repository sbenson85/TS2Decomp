#include "ts/cTSCompDescription.h"
#include "ts/cTSCameraEffect.h"
#include "ts/cTSDecalEffect.h"
#include "ts/cTSLightEffect.h"
#include "ts/cTSModelEffect.h"
#include "ts/cTSScreenEffect.h"
#include "ts/cTSSequenceEffect.h"
#include "ts/cTSSoundEffect.h"
#include "ts/cTSWaterEffect.h"

#include "game/original.h"
#include "gz/cIGZIStream.h"
#include "gz/cIGZOStream.h"
#include "rz/cRZString.h"

// The effect component descriptions (lane IT): the stream helpers and the description structs' serializers (reading from a
// cIGZIStream, writing to a cIGZOStream). The reads that mask a value (the flags) read into a zeroed temporary: a stream
// that fails without writing yields no flags.

namespace fxdesc {

void GetSint8(cIGZIStream *stream, uint8_t *value)
{
    stream->GetSint8(reinterpret_cast<int8_t *>(value));
}
void PutSint8(cIGZOStream *stream, uint8_t value)
{
    stream->SetSint8(static_cast<int8_t>(value));
}
void GetColor(cIGZIStream *stream, Color *c)
{
    GetFloat(stream, &c->r);
    GetFloat(stream, &c->g);
    GetFloat(stream, &c->b);
}
void PutColor(cIGZOStream *stream, const Color &c)
{
    PutFloat(stream, c.r);
    PutFloat(stream, c.g);
    PutFloat(stream, c.b);
}
void GetUint8(cIGZIStream *stream, uint8_t *value)
{
    stream->GetUint8(value);
}
void GetSint16(cIGZIStream *stream, int16_t *value)
{
    stream->GetSint16(value);
}
void GetUint16(cIGZIStream *stream, uint16_t *value)
{
    stream->GetUint16(value);
}
void GetUint32(cIGZIStream *stream, uint32_t *value)
{
    stream->GetUint32(value);
}
void GetFloat(cIGZIStream *stream, float *value)
{
    stream->GetFloat32(value);
}
void PutUint8(cIGZOStream *stream, uint8_t value)
{
    stream->SetUint8(value);
}
void PutSint16(cIGZOStream *stream, int16_t value)
{
    stream->SetSint16(value);
}
void PutUint16(cIGZOStream *stream, uint16_t value)
{
    stream->SetUint16(value);
}
void PutUint32(cIGZOStream *stream, uint32_t value)
{
    stream->SetUint32(value);
}
void PutFloat(cIGZOStream *stream, float value)
{
    stream->SetFloat32(value);
}
void GetVector2(cIGZIStream *stream, Vector2 *v)
{
    GetFloat(stream, &v->x);
    GetFloat(stream, &v->y);
}
void PutVector2(cIGZOStream *stream, const Vector2 &v)
{
    PutFloat(stream, v.x);
    PutFloat(stream, v.y);
}

void GetVector3(cIGZIStream *stream, Vector3 *v)
{
    GetFloat(stream, &v->x);
    GetFloat(stream, &v->y);
    GetFloat(stream, &v->z);
}
void PutVector3(cIGZOStream *stream, const Vector3 &v)
{
    PutFloat(stream, v.x);
    PutFloat(stream, v.y);
    PutFloat(stream, v.z);
}
void GetText(cIGZIStream *stream, std::string *text)
{
    cRZString &buffer = EffectsReadBuffer();
    stream->GetGZStr(&buffer);
    if (text != &buffer.mString) text->assign(buffer.mString.c_str(), buffer.mString.size());
}
void PutText(cIGZOStream *stream, const std::string &text)
{
    stream->SetRZCharStr(text.c_str());
}

// The flags word: read, then cut to its defined bits.
uint32_t GetFlags(cIGZIStream *stream, uint32_t mask)
{
    uint32_t value = 0;
    GetUint32(stream, &value);
    return value & mask;
}

} // namespace fxdesc

using namespace fxdesc;

// ---- brush (type 4) ----

// 0xbf89e0
void __cdecl cTSBrushDescription::Read(cIGZIStream *stream, uint32_t, cTSBrushDescription *d)
{
    GetUint32(stream, &d->mFlags);
    GetFloat(stream, &d->mRate);
    GetFloat(stream, &d->mLength);
    GetUint8(stream, &d->mApplies);
    GetUint32(stream, &d->mZoom);
    GetVector2(stream, &d->mStrength);
    GetVector2(stream, &d->mWidth);
    GetFloat(stream, &d->mLevel);
}

// 0xbf8ba0
void __cdecl cTSBrushDescription::Write(cIGZOStream *stream, const cTSBrushDescription *d)
{
    PutUint32(stream, d->mFlags);
    PutFloat(stream, d->mRate);
    PutFloat(stream, d->mLength);
    PutUint8(stream, d->mApplies);
    PutUint32(stream, d->mZoom);
    PutVector2(stream, d->mStrength);
    PutVector2(stream, d->mWidth);
    PutFloat(stream, d->mLevel);
}

// ---- scrubber (type 5) ----

// 0xbfa0a0
void __cdecl cTSScrubberDescription::Read(cIGZIStream *stream, uint32_t, cTSScrubberDescription *d)
{
    d->mFlags = GetFlags(stream, d->kFlagBits);
    GetUint32(stream, &d->mUnidentified04);
    GetUint32(stream, &d->mUnidentified08);
    GetUint32(stream, &d->mUnidentified0C);
    GetFloat(stream, &d->mUnidentified10);
    GetFloat(stream, &d->mUnidentified14);
    GetUint32(stream, &d->mUnidentified18);
    GetUint32(stream, &d->mUnidentified1C);
    GetFloat(stream, &d->mUnidentified20);
    GetVector2(stream, &d->mUnidentified24);
    GetFloat(stream, &d->mUnidentified2C);
    GetFloat(stream, &d->mUnidentified30);
}

// 0xbfa1f0
void __cdecl cTSScrubberDescription::Write(cIGZOStream *stream, const cTSScrubberDescription *d)
{
    PutUint32(stream, d->mFlags);
    PutUint32(stream, d->mUnidentified04);
    PutUint32(stream, d->mUnidentified08);
    PutUint32(stream, d->mUnidentified0C);
    PutFloat(stream, d->mUnidentified10);
    PutFloat(stream, d->mUnidentified14);
    PutUint32(stream, d->mUnidentified18);
    PutUint32(stream, d->mUnidentified1C);
    PutFloat(stream, d->mUnidentified20);
    PutVector2(stream, d->mUnidentified24);
    PutFloat(stream, d->mUnidentified2C);
    PutFloat(stream, d->mUnidentified30);
}

// ---- sound (type 7) ----

// 0xbf2530 (slot 1): the description's effect, made by the effect's creator.
cITSComponentEffect *cTSSoundDescription::CreateEffect()
{
    return cTSSoundEffect::Create(this);
}

// 0xbf2580
void __cdecl cTSSoundDescription::Read(cIGZIStream *stream, uint32_t, cTSSoundDescription *d)
{
    d->mFlags = GetFlags(stream, d->kFlagBits);
    GetUint32(stream, &d->mSound);
    GetFloat(stream, &d->mRepeatPeriod);
    GetFloat(stream, &d->mDuration);
    GetFloat(stream, &d->mVolume);
}

// 0xbf2720
void __cdecl cTSSoundDescription::Write(cIGZOStream *stream, const cTSSoundDescription *d)
{
    PutUint32(stream, d->mFlags);
    PutUint32(stream, d->mSound);
    PutFloat(stream, d->mRepeatPeriod);
    PutFloat(stream, d->mDuration);
    PutFloat(stream, d->mVolume);
}

// ---- game (type 9) ----

// 0xbfa350
void __cdecl cTSGameDescription::Read(cIGZIStream *stream, uint32_t, cTSGameDescription *d)
{
    d->mFlags = GetFlags(stream, d->kFlagBits);
    GetUint32(stream, &d->mUnidentified04);
    GetUint32(stream, &d->mUnidentified08);
    GetFloat(stream, &d->mUnidentified0C);
}

// 0xbfa460
void __cdecl cTSGameDescription::Write(cIGZOStream *stream, const cTSGameDescription *d)
{
    PutUint32(stream, d->mFlags);
    PutUint32(stream, d->mUnidentified04);
    PutUint32(stream, d->mUnidentified08);
    PutFloat(stream, d->mUnidentified0C);
}

// ---- water (type 12) ----

// 0xbf6c30 (slot 1): the description's effect, made by the effect's creator.
cITSComponentEffect *cTSWaterDescription::CreateEffect()
{
    return cTSWaterEffect::Create(this);
}

// 0xbf6ef0
void __cdecl cTSWaterDescription::Read(cIGZIStream *stream, uint32_t, cTSWaterDescription *d)
{
    d->mFlags = GetFlags(stream, d->kFlagBits);
    if (d->mFlags & 1) {
        GetUint8(stream, &d->mCols);
        GetUint8(stream, &d->mRows);
        GetSint16(stream, &d->mMode);
        for (float &p : d->mParams) GetFloat(stream, &p);
        return;
    }
    GetFloat(stream, &d->mSplashSize);
    GetFloat(stream, &d->mSplashStrength);
    GetFloat(stream, &d->mSplashInterval);
}

// 0xbf71a0
void __cdecl cTSWaterDescription::Write(cIGZOStream *stream, const cTSWaterDescription *d)
{
    PutUint32(stream, d->mFlags);
    if (d->mFlags & 1) {
        PutUint8(stream, d->mCols);
        PutUint8(stream, d->mRows);
        PutSint16(stream, d->mMode);
        for (float p : d->mParams) PutFloat(stream, p);
        return;
    }
    PutFloat(stream, d->mSplashSize);
    PutFloat(stream, d->mSplashStrength);
    PutFloat(stream, d->mSplashInterval);
}

// ---- sequence (type 6) ----

// 0xbf3fe0 (slot 1)
cITSComponentEffect *cTSSequenceDescription::CreateEffect()
{
    return cTSSequenceEffect::Create(this);
}

// 0xbf3930
void __cdecl cTSSequenceEntry::Read(cIGZIStream *stream, cTSSequenceEntry *e)
{
    GetVector2(stream, &e->mPosition);
    GetText(stream, &e->mName);
}

// 0xbf3a10
void __cdecl cTSSequenceEntry::Write(cIGZOStream *stream, const cTSSequenceEntry *e)
{
    PutVector2(stream, e->mPosition);
    PutText(stream, e->mName);
}

// 0xbf42b0. The count's temporary starts as 0 here; the original's is a stack word the caller left (a read that fails
// without writing the count is undefined there).
void __cdecl cTSSequenceDescription::Read(cIGZIStream *stream, uint32_t, cTSSequenceDescription *d)
{
    uint32_t count = 0;
    GetUint32(stream, &count);
    d->mEntries.resize(count);
    for (uint32_t i = 0; i < count; ++i) cTSSequenceEntry::Read(stream, &d->mEntries[i]);
    d->mFlags = GetFlags(stream, d->kFlagBits);
}

// 0xbf4550
void __cdecl cTSSequenceDescription::Write(cIGZOStream *stream, const cTSSequenceDescription *d)
{
    const uint32_t count = uint32_t(d->mEntries.size());
    PutUint32(stream, count);
    for (uint32_t i = 0; i < count; ++i) cTSSequenceEntry::Write(stream, &d->mEntries[i]);
    PutUint32(stream, d->mFlags);
}

// ---- model (type 10) ----

// 0xbf2d40 (slot 1)
cITSComponentEffect *cTSModelDescription::CreateEffect()
{
    return cTSModelEffect::Create(this);
}

// 0xbf2f50
void __cdecl cTSModelDescription::Read(cIGZIStream *stream, uint32_t, cTSModelDescription *d)
{
    GetText(stream, &d->mName);
    GetFloat(stream, &d->mSize);
    GetVector3(stream, &d->mColor);
    GetFloat(stream, &d->mAlpha);
}

// 0xbf3260
void __cdecl cTSModelDescription::Write(cIGZOStream *stream, const cTSModelDescription *d)
{
    PutText(stream, d->mName);
    PutFloat(stream, d->mSize);
    PutVector3(stream, d->mColor);
    PutFloat(stream, d->mAlpha);
}

// ---- camera (type 8, lane IW) ----

// 0xbf5700 (slot 1)
cITSComponentEffect *cTSCameraDescription::CreateEffect()
{
    return cTSCameraEffect::Create(this);
}

// 0xbf6150
void __cdecl cTSCameraDescription::Read(cIGZIStream *stream, uint32_t, cTSCameraDescription *d)
{
    d->mFlags = GetFlags(stream, d->kFlagBits);
    GetFloat(stream, &d->mLife);
    GetFloat(stream, &d->mFade);
    d->mAmplitude.Read(stream);
    d->mFrequency.Read(stream);
    GetFloat(stream, &d->mShakeAspect);
    uint8_t table = 0;
    GetUint8(stream, &table);
    d->mTable = table;
    d->mHeading.Read(stream);
    d->mPitch.Read(stream);
    d->mRoll.Read(stream);
    d->mOrbit.Read(stream);
    d->mFov.Read(stream);
    d->mNearClip.Read(stream);
    d->mFarClip.Read(stream);
    GetSint8(stream, &d->mZoom);
    GetSint8(stream, &d->mRotate);
    GetFloat(stream, &d->mAttachRadius);
    GetText(stream, &d->mSelect);
}

// 0xbf65f0
void __cdecl cTSCameraDescription::Write(cIGZOStream *stream, const cTSCameraDescription *d)
{
    PutUint32(stream, d->mFlags);
    PutFloat(stream, d->mLife);
    PutFloat(stream, d->mFade);
    d->mAmplitude.Write(stream);
    d->mFrequency.Write(stream);
    PutFloat(stream, d->mShakeAspect);
    PutUint8(stream, static_cast<uint8_t>(d->mTable));
    d->mHeading.Write(stream);
    d->mPitch.Write(stream);
    d->mRoll.Write(stream);
    d->mOrbit.Write(stream);
    d->mFov.Write(stream);
    d->mNearClip.Write(stream);
    d->mFarClip.Write(stream);
    PutSint8(stream, d->mZoom);
    PutSint8(stream, d->mRotate);
    PutFloat(stream, d->mAttachRadius);
    PutText(stream, d->mSelect);
}

// ---- screen (type 11, lane IW) ----

// 0xbf7bf0 (slot 1)
cITSComponentEffect *cTSScreenDescription::CreateEffect()
{
    return cTSScreenEffect::Create(this);
}

// 0xbf8190. The flags and the count share one temporary: a count read that fails leaves the flags word (unmasked). That
// temporary starts as 0 here; the original's is an unset stack word (a flags read that fails is undefined there).
void __cdecl cTSScreenDescription::Read(cIGZIStream *stream, uint32_t, cTSScreenDescription *d)
{
    uint8_t mode = 0;
    GetUint8(stream, &mode);
    d->mMode = mode;
    uint32_t word = 0;
    GetUint32(stream, &word);
    d->mFlags = word & 3;
    GetUint32(stream, &word);
    const uint32_t count = word;
    d->mColors.resize(count);
    for (uint32_t i = 0; i < count; ++i) GetColor(stream, &d->mColors[i]);
    d->mStrength.Read(stream);
    GetFloat(stream, &d->mLength);
    GetFloat(stream, &d->mDelay);
    GetText(stream, &d->mTexture);
}

// 0xbf8550
void __cdecl cTSScreenDescription::Write(cIGZOStream *stream, const cTSScreenDescription *d)
{
    PutUint8(stream, static_cast<uint8_t>(d->mMode));
    PutUint32(stream, d->mFlags);
    const uint32_t count = static_cast<uint32_t>(d->mColors.size());
    PutUint32(stream, count);
    for (uint32_t i = 0; i < count; ++i) PutColor(stream, d->mColors[i]);
    d->mStrength.Write(stream);
    PutFloat(stream, d->mLength);
    PutFloat(stream, d->mDelay);
    PutText(stream, d->mTexture);
}

// ---- light (type 13, lane IW) ----

// 0xbf9140 (slot 1)
cITSComponentEffect *cTSLightDescription::CreateEffect()
{
    return cTSLightEffect::Create(this);
}

// 0xbf9280. The count's temporary starts as 0 here; the original's is the stack word its caller's ecx left (a count read
// that fails is undefined there).
void __cdecl cTSLightDescription::Read(cIGZIStream *stream, uint32_t, cTSLightDescription *d)
{
    d->mFlags = GetFlags(stream, d->kFlagBits);
    uint32_t count = 0;
    GetUint32(stream, &count);
    d->mColors.resize(count);
    for (uint32_t i = 0; i < count; ++i) GetColor(stream, &d->mColors[i]);
    d->mUnidentified18.Read(stream);
    d->mUnidentified28.Read(stream);
    GetFloat(stream, &d->mUnidentified38);
}

// 0xbf95a0
void __cdecl cTSLightDescription::Write(cIGZOStream *stream, const cTSLightDescription *d)
{
    PutUint32(stream, d->mFlags);
    const uint32_t count = static_cast<uint32_t>(d->mColors.size());
    PutUint32(stream, count);
    for (uint32_t i = 0; i < count; ++i) PutColor(stream, d->mColors[i]);
    d->mUnidentified18.Write(stream);
    d->mUnidentified28.Write(stream);
    PutFloat(stream, d->mUnidentified38);
}

// ---- decal (type 3, lane IW) ----

// 0xbec240 (slot 1)
cITSComponentEffect *cTSDecalDescription::CreateEffect()
{
    return cTSDecalEffect::Create(this);
}

// 0xbec8e0. The count's temporary starts as 0 here; the original's is a reused stack slot (a count read that fails is
// undefined there).
void __cdecl cTSDecalDescription::Read(cIGZIStream *stream, uint32_t, cTSDecalDescription *d)
{
    d->mFlags = GetFlags(stream, d->kFlagBits);
    GetText(stream, &d->mTexture);
    GetUint8(stream, &d->mDraw);
    GetUint8(stream, &d->mLifeMode);
    GetFloat(stream, &d->mLife);
    d->mRotate.Read(stream);
    d->mSize.Read(stream);
    d->mAlpha.Read(stream);
    uint32_t count = 0;
    GetUint32(stream, &count);
    d->mColors.resize(count);
    for (uint32_t i = 0; i < count; ++i) GetColor(stream, &d->mColors[i]);
    d->mAspect.Read(stream);
    GetFloat(stream, &d->mAlphaVary);
    GetFloat(stream, &d->mSizeVary);
    GetFloat(stream, &d->mRotateVary);
    GetFloat(stream, &d->mRepeat);
    GetVector2(stream, &d->mOffset);
}

// 0xbecd10
void __cdecl cTSDecalDescription::Write(cIGZOStream *stream, const cTSDecalDescription *d)
{
    PutUint32(stream, d->mFlags);
    PutText(stream, d->mTexture);
    PutUint8(stream, d->mDraw);
    PutUint8(stream, d->mLifeMode);
    PutFloat(stream, d->mLife);
    d->mRotate.Write(stream);
    d->mSize.Write(stream);
    d->mAlpha.Write(stream);
    const uint32_t count = static_cast<uint32_t>(d->mColors.size());
    PutUint32(stream, count);
    for (uint32_t i = 0; i < count; ++i) PutColor(stream, d->mColors[i]);
    d->mAspect.Write(stream);
    PutFloat(stream, d->mAlphaVary);
    PutFloat(stream, d->mSizeVary);
    PutFloat(stream, d->mRotateVary);
    PutFloat(stream, d->mRepeat);
    PutVector2(stream, d->mOffset);
}

// The factories (0xbf8af0 brush, 0xbfa140 scrubber, 0xbf25d0 sound, 0xbfa3a0 game, 0xbf6f90 water, 0xbf4370 sequence,
// 0xbf3050 model).
template <class D, int32_t kType> cITSComponentDescription *__cdecl cTSCompDescriptionBaseT<D, kType>::Create()
{
    return new (std::nothrow) cTSCompDescriptionBaseT;
}

// The instances (their vtables and the members the hooks name).
template class cTSCompDescriptionBaseT<cTSBrushDescription, 4>;
template class cTSCompDescriptionBaseT<cTSScrubberDescription, 5>;
template class cTSCompDescriptionBaseT<cTSSoundDescription, 7>;
template class cTSCompDescriptionBaseT<cTSGameDescription, 9>;
template class cTSCompDescriptionBaseT<cTSWaterDescription, 12>;
template class cTSCompDescriptionBaseT<cTSSequenceDescription, 6>;
template class cTSCompDescriptionBaseT<cTSModelDescription, 10>;
template class cTSCompDescriptionBaseT<cTSCameraDescription, 8>;   // factory 0xbf6530
template class cTSCompDescriptionBaseT<cTSScreenDescription, 11>;  // factory 0xbf8360
template class cTSCompDescriptionBaseT<cTSLightDescription, 13>;   // factory 0xbf9370
template class cTSCompDescriptionBaseT<cTSDecalDescription, 3>;    // factory 0xbecb10
