// cFreshCell (lane 261223r): see audio/cFreshCell.h.
#include "audio/cFreshCell.h"

cFreshCell::cFreshCell() {}
cFreshCell::~cFreshCell() {}

cIGZUnknown *__cdecl cFreshCell::Create() { return new cFreshCell; }

bool cFreshCell::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cFreshCell::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

bool cFreshCell::SetSoundId(uint32_t id)
{
    mSoundId = id;
    return true;
}

bool cFreshCell::SetName(const cIGZString &name)
{
    mName = name;
    return true;
}

bool cFreshCell::SetUnidentified2c(bool value)
{
    mUnidentified2c = value;
    return true;
}

bool cFreshCell::SetVolume(int32_t volume)
{
    mVolume = volume;
    return true;
}

bool cFreshCell::SetPositionX(int32_t x)
{
    mPositionX = x;
    return true;
}

bool cFreshCell::SetPositionZ(int32_t z)
{
    mPositionZ = z;
    return true;
}

bool cFreshCell::SetRandomVolume(bool random)
{
    mRandomVolume = random;
    return true;
}

bool cFreshCell::SetRandomPosition(bool random)
{
    mRandomPosition = random;
    return true;
}

bool cFreshCell::SetFadeInTime(int32_t ms)
{
    mFadeInTime = ms;
    return true;
}

bool cFreshCell::SetFadeOutTime(int32_t ms)
{
    mFadeOutTime = ms;
    return true;
}

bool cFreshCell::SetUnidentified48(int32_t value)
{
    mUnidentified48 = value;
    return true;
}

bool cFreshCell::SetChance(int32_t chance)
{
    mChance = chance;
    return true;
}

bool cFreshCell::SetUnidentified50(bool value)
{
    mUnidentified50 = value;
    return true;
}

bool cFreshCell::SetLoopBeats(int32_t beats)
{
    mLoopBeats = beats;
    return true;
}

bool cFreshCell::SetUnidentified58(int32_t value)
{
    mUnidentified58 = value;
    return true;
}

bool cFreshCell::SetLooping(bool looping)
{
    mLooping = looping;
    return true;
}

bool cFreshCell::SetMinSemitones(int32_t semitones)
{
    mMinSemitones = semitones;
    return true;
}

bool cFreshCell::SetMaxSemitones(int32_t semitones)
{
    mMaxSemitones = semitones;
    return true;
}

bool cFreshCell::SetGroup(int32_t group)
{
    mGroup = group;
    return true;
}

bool cFreshCell::SetUnidentified6c(bool value)
{
    mUnidentified6c = value;
    return true;
}
