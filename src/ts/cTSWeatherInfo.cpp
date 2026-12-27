#include "ts/cTSWeatherInfo.h"

#include "gz/cGZMessageServer2.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "rz/RZMessageServer.h"
#include "rz/cRZMessage2Standard.h"
#include "ts/cTSLotInfo.h" // LookupLotWeatherConstant

namespace {

constexpr uint32_t kTSPersistResourceId = 0x456b8543; // cITSPersistResource
constexpr uint32_t kPersistResourceId = 0x456b8f1d;   // cIGZPersistResource
constexpr uint32_t kSerializableId = 0xe4fda3d4;
constexpr uint32_t kSelfDescribingId = 0x51f85085;

// A season's length in days before anything is added: a tuning constant of the weather controller object.
uint32_t StandardSeasonDays()
{
    constexpr int32_t kSeasonDaysConstant = 1;
    int16_t days = 0;
    LookupLotWeatherConstant(kSeasonDaysConstant, &days);
    return static_cast<uint32_t>(static_cast<int32_t>(days));
}

} // namespace

// ---- construction and destruction ----

cTSWeatherInfo::cTSWeatherInfo()
{
    ResetToDefaults();
}

cTSWeatherInfo::~cTSWeatherInfo() = default;

cTSWeatherInfo *cTSWeatherInfo::Create()
{
    return new cTSWeatherInfo;
}

// The first day of a dry summer.
void cTSWeatherInfo::ResetToDefaults()
{
    mSeason = static_cast<uint32_t>(Season::kSummer);
    mSeasonQuadrant = 0;
    mSeasonDaysStandard = StandardSeasonDays();
    mSeasonDaysAdditional = 0;
    mPrecipitationType = static_cast<uint32_t>(Precipitation::kNone);
    mPrecipitationIntensity = 0;
    mAccumulationLevel = 0;
    mAccumulationType = static_cast<uint32_t>(Precipitation::kNone);
    mTemperature = 0;
    mSkyClarity = 0;
    mPondFrozenState = 0;
}

// ---- cIGZUnknown ----

bool cTSWeatherInfo::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    switch (riid) {
    case kInterfaceId:
    case kTSPersistResourceId:
    case kPersistResourceId:
        *out = static_cast<cITSWeatherInfo *>(this);
        break;
    case kSerializableId:
        *out = static_cast<cIGZSerializable *>(this);
        break;
    case kSelfDescribingId:
        *out = static_cast<cIGZSelfDescribing *>(this);
        break;
    default:
        return cRZUnknown::QueryInterface(riid, out);
    }
    cRZUnknown::AddRef();
    return true;
}

uint32_t cTSWeatherInfo::AddRef()
{
    return cRZUnknown::AddRef();
}

uint32_t cTSWeatherInfo::Release()
{
    return cRZUnknown::Release();
}

// ---- cIGZPersistResource ----

cGZPersistResourceKey cTSWeatherInfo::GetKey()
{
    return mKey;
}

bool cTSWeatherInfo::SetKey(const cGZPersistResourceKey &key)
{
    mKey = key;
    return true;
}

uint32_t cTSWeatherInfo::GetType()
{
    return mKey.type;
}

uint32_t cTSWeatherInfo::GetGroup()
{
    return mKey.group;
}

uint32_t cTSWeatherInfo::GetInstance()
{
    return mKey.instance;
}

bool cTSWeatherInfo::SetType(uint32_t type)
{
    mKey.type = type;
    return true;
}

bool cTSWeatherInfo::SetGroup(uint32_t group)
{
    mKey.group = group;
    return true;
}

bool cTSWeatherInfo::SetInstance(uint32_t instance)
{
    mKey.instance = instance;
    return true;
}

uint32_t cTSWeatherInfo::GetRefCount()
{
    return cRZUnknown::RefCount();
}

// ---- name and unsaved changes ----

bool cTSWeatherInfo::GetName(cIGZString &out)
{
    out = mName;
    return true;
}

void cTSWeatherInfo::SetName(const cIGZString &name)
{
    if (mName.IsEqual(name, false)) return;
    mName = name;
    SetDirty(true);
}

uint8_t cTSWeatherInfo::IsDirty()
{
    return mDirty;
}

void cTSWeatherInfo::SetDirty(uint32_t dirty)
{
    mDirty = static_cast<uint8_t>(dirty);
}

// ---- the weather ----

void cTSWeatherInfo::CopyFrom(cITSWeatherInfo *source, uint8_t notify)
{
    SetSeason(source->GetSeason(), notify);
    SetSeasonQuadrant(source->GetSeasonQuadrant(), notify);
    SetSeasonDaysStandard(source->GetSeasonDaysStandard(), notify);
    SetSeasonDaysAdditional(source->GetSeasonDaysAdditional(), notify);
    SetPrecipitationType(source->GetPrecipitationType(), notify);
    SetPrecipitationIntensity(source->GetPrecipitationIntensity(), notify);
    SetAccumulationLevel(source->GetAccumulationLevel(), notify);
    SetAccumulationType(source->GetAccumulationType(), notify);
    SetTemperature(source->GetTemperature());
    SetSkyClarity(source->GetSkyClarity(), notify);
    SetPondFrozenState(source->GetPondFrozenState(), notify);
    SetDaytime(source->GetDaytime());
}

// Every announced setter: nothing when the value is the one it has.
void cTSWeatherInfo::Change(uint32_t &field, uint32_t value, uint8_t notify, ChangeMessage message)
{
    const uint32_t old = field;
    if (old == value) return;
    field = value;
    mDirty = 1;
    if (notify) SendChangeMessage(message, value, old, 0, 0);
}

uint32_t cTSWeatherInfo::GetSeason()
{
    return mSeason;
}

void cTSWeatherInfo::SetSeason(uint32_t season, uint8_t notify)
{
    Change(mSeason, season, notify, kSeasonChanged);
}

uint32_t cTSWeatherInfo::GetSeasonQuadrant()
{
    return mSeasonQuadrant;
}

void cTSWeatherInfo::SetSeasonQuadrant(uint32_t quadrant, uint8_t notify)
{
    Change(mSeasonQuadrant, quadrant, notify, kSeasonQuadrantChanged);
}

uint32_t cTSWeatherInfo::GetSeasonDaysStandard()
{
    return mSeasonDaysStandard;
}

void cTSWeatherInfo::SetSeasonDaysStandard(uint32_t days, uint8_t notify)
{
    Change(mSeasonDaysStandard, days, notify, kSeasonDaysStandardChanged);
}

uint32_t cTSWeatherInfo::GetSeasonDaysAdditional()
{
    return mSeasonDaysAdditional;
}

void cTSWeatherInfo::SetSeasonDaysAdditional(uint32_t days, uint8_t notify)
{
    Change(mSeasonDaysAdditional, days, notify, kSeasonDaysAdditionalChanged);
}

uint32_t cTSWeatherInfo::GetPrecipitationType()
{
    return mPrecipitationType;
}

void cTSWeatherInfo::SetPrecipitationType(uint32_t type, uint8_t notify)
{
    Change(mPrecipitationType, type, notify, kPrecipitationTypeChanged);
}

uint32_t cTSWeatherInfo::GetPrecipitationIntensity()
{
    return mPrecipitationIntensity;
}

void cTSWeatherInfo::SetPrecipitationIntensity(uint32_t intensity, uint8_t notify)
{
    Change(mPrecipitationIntensity, intensity, notify, kPrecipitationIntensityChanged);
}

uint32_t cTSWeatherInfo::GetAccumulationLevel()
{
    return mAccumulationLevel;
}

void cTSWeatherInfo::SetAccumulationLevel(uint32_t level, uint8_t notify)
{
    Change(mAccumulationLevel, level, notify, kAccumulationLevelChanged);
}

uint32_t cTSWeatherInfo::GetAccumulationType()
{
    return mAccumulationType;
}

void cTSWeatherInfo::SetAccumulationType(uint32_t type, uint8_t notify)
{
    Change(mAccumulationType, type, notify, kAccumulationTypeChanged);
}

int32_t cTSWeatherInfo::GetTemperature()
{
    return mTemperature;
}

void cTSWeatherInfo::SetTemperature(int32_t temperature)
{
    if (mTemperature == temperature) return;
    mTemperature = temperature;
    mDirty = 1;
}

uint32_t cTSWeatherInfo::GetSkyClarity()
{
    return mSkyClarity;
}

void cTSWeatherInfo::SetSkyClarity(uint32_t clarity, uint8_t notify)
{
    Change(mSkyClarity, clarity, notify, kSkyClarityChanged);
}

uint32_t cTSWeatherInfo::GetPondFrozenState()
{
    return mPondFrozenState;
}

void cTSWeatherInfo::SetPondFrozenState(uint32_t state, uint8_t notify)
{
    Change(mPondFrozenState, state, notify, kPondFrozenStateChanged);
}

uint8_t cTSWeatherInfo::GetDaytime()
{
    return mDaytime;
}

// Not saved, so nothing to mark as unsaved.
void cTSWeatherInfo::SetDaytime(uint32_t daytime)
{
    mDaytime = static_cast<uint8_t>(daytime);
}

void cTSWeatherInfo::SendChangeMessage(uint32_t type, uint32_t value, uint32_t oldValue, uint32_t data3, uint32_t data4)
{
    cRZMessage2Standard *message = new cRZMessage2Standard;
    message->AddRef();
    message->SetType(type);
    message->SetData1(value);
    message->SetData2(oldValue);
    message->SetData3(data3);
    message->SetData4(data4);
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessageSend(message);
    message->Release();
}

// ---- cIGZSerializable ----

bool cTSWeatherInfo::Write(ifaces::cIGZOStream *stream)
{
    stream->SetUint32(kVersion);
    stream->SetGZStr(&mName);
    stream->SetSint32(static_cast<int32_t>(mSeason));
    stream->SetSint32(static_cast<int32_t>(mSeasonQuadrant));
    stream->SetSint32(static_cast<int32_t>(mSeasonDaysStandard));
    stream->SetSint32(static_cast<int32_t>(mSeasonDaysAdditional));
    stream->SetSint32(static_cast<int32_t>(mPrecipitationType));
    stream->SetSint32(static_cast<int32_t>(mPrecipitationIntensity));
    stream->SetSint32(static_cast<int32_t>(mAccumulationLevel));
    stream->SetSint32(static_cast<int32_t>(mAccumulationType));
    stream->SetSint32(mTemperature);
    stream->SetSint32(static_cast<int32_t>(mSkyClarity));
    stream->SetSint32(static_cast<int32_t>(mPondFrozenState));
    return stream->GetError() == 0;
}

bool cTSWeatherInfo::Read(ifaces::cIGZIStream *stream)
{
    uint32_t version = 0;
    stream->GetUint32(&version);
    if (version == 0) {
        ResetToDefaults();
    } else {
        // A value the stream cannot supply keeps the one it had.
        const auto read = [stream](uint32_t &field) {
            int32_t value = static_cast<int32_t>(field);
            stream->GetSint32(&value);
            field = static_cast<uint32_t>(value);
        };
        if (version >= 3) stream->GetGZStr(&mName);
        read(mSeason);
        read(mSeasonQuadrant);
        read(mSeasonDaysStandard);
        read(mSeasonDaysAdditional);
        read(mPrecipitationType);
        read(mPrecipitationIntensity);
        read(mAccumulationLevel);
        read(mAccumulationType);
        stream->GetSint32(&mTemperature);
        read(mSkyClarity);
        mPondFrozenState = 0;
        if (version >= 2) read(mPondFrozenState);
    }
    mDirty = 0;
    mDaytime = 0;
    return stream->GetError() == 0;
}

uint32_t cTSWeatherInfo::GetGZCLSID()
{
    return kClassId;
}

// ---- cIGZSelfDescribing ----

bool cTSWeatherInfo::Describe(void *target)
{
    return GetName(*static_cast<cIGZString *>(target));
}

bool cTSWeatherInfo::DescribeMore(void *)
{
    return false;
}
