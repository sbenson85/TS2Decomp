// cFreshCellPlayer (lane 261223r): see audio/cFreshCellPlayer.h.
#include "audio/cFreshCellPlayer.h"

#include "audio/AudioInterfaces.h" // cIGZSndUpdateTarget
#include "audio/cFreshPlayer.h"
#include "gz/HitRegisters.h"
#include "gz/cGZSndMgr.h"
#include "gz/cGZSndSys.h"
#include "gz/cHitTrackPlayerServices.h" // the sound system and the sound manager
#include "gz/cIGZSnd.h"
#include "gz/cIGZSndFaces.h"
#include "misc/HexParse.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZFileName.h"
#include "rz/cRZIniFile.h" // rzini::SplitOff
#include "rz/cRZStringSub.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <iterator>

namespace {

constexpr int32_t kFullVolume = 0x400;
constexpr uint32_t kSoundUpdatePeriod = 250; // ms
constexpr uint32_t kSoundIdDigits = 8;

// The pitch ratio of 0 to 12 semitones (the image's table at 0x1074b40).
constexpr double kSemitoneRatios[] = {1.0,
                                      1.059463094359,
                                      1.122462048309,
                                      1.189207115003,
                                      1.259921049895,
                                      1.33483985417,
                                      1.414213562373,
                                      1.498307076877,
                                      1.587401051968,
                                      1.681792830507,
                                      1.781797436281,
                                      1.887748625363,
                                      2.0};
// DEVIATION(ub-fix): 0xb0f5d7 / 0xb0f5e8 and 0xb0f6e7 read past the table when a wide range takes DrawSemitones over an octave.
double SemitoneRatio(int32_t semitones)
{
    return kSemitoneRatios[std::min(std::abs(semitones), static_cast<int32_t>(std::size(kSemitoneRatios)) - 1)];
}

bool IsSideForced() { return ts2_rva_10fab78; }
bool IsEveryPositionRandom() { return ts2_rva_10fab79; }
uint32_t ForcedSide() { return static_cast<uint32_t>(ts2_rva_10fab7c); }
int32_t &StartedCellCount() { return ts2_rva_10fab80; }

// The id in a name HasSoundId says yes to: the last eight characters before the extension.
uint32_t SoundIdOf(const cRZString &name)
{
    cRZString rest(name), stem;
    rzini::SplitOff(rest, ".", stem);
    const std::string &text = stem.mString;
    const cRZString id(text.size() > kSoundIdDigits ? text.c_str() + text.size() - kSoundIdDigits : text.c_str());
    return hexparse::ParseHex32(id.ToChar());
}

int32_t Product(int32_t a, int32_t b) { return static_cast<int32_t>(static_cast<uint32_t>(a) * static_cast<uint32_t>(b)); }

} // namespace

// ---- construction ----

cFreshCellPlayer::cFreshCellPlayer() : cFreshCellPlayer(nullptr) {}
cFreshCellPlayer::cFreshCellPlayer(cFreshPlayer *player) : mPlayer(player) {}

cFreshCellPlayer::~cFreshCellPlayer()
{
    mExternalSystem = nullptr;
    if (mSound) mSound->Release();
}

cIGZUnknown *__cdecl cFreshCellPlayer::Create() { return new cFreshCellPlayer; }

// ---- cIGZUnknown ----

bool cFreshCellPlayer::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cFreshCellPlayer::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

// ---- settings ----

bool cFreshCellPlayer::SetCell(cFreshCell *cell)
{
    mCell = cell;
    return true;
}

bool cFreshCellPlayer::SetRelative(bool relative)
{
    mRelative = relative;
    return true;
}

bool cFreshCellPlayer::SetPosition(int32_t x, int32_t y, int32_t z)
{
    mX = x;
    mY = y;
    mZ = z;
    mHasPosition = true;
    return true;
}

bool cFreshCellPlayer::SetDistances(uint32_t minimum, uint32_t maximum)
{
    mMinDistance = minimum;
    mMaxDistance = maximum;
    return true;
}

void cFreshCellPlayer::SetExternalSoundSystem(fresh::cIExternalSoundSystem *system, void *owner)
{
    mExternalSystem = system;
    mExternalOwner = owner;
}

bool cFreshCellPlayer::SetVolume(int32_t volume)
{
    mVolume = volume;
    if (!mSound) return true;
    ComputeSoundVolume();
    return mSound->SetVolume(static_cast<uint32_t>(mSoundVolume));
}

// ---- playing ----

bool cFreshCellPlayer::Play()
{
    if (!GetCachedSoundSystem() || IsBlocked() || IsActive()) return false;
    mStopRequested = false;
    if (mExternalSystem) return PlayExternal(mCell);
    if (!MakeSound()) return false;
    ++StartedCellCount();

    cRZAutoRefCount<cIGZSndRegisterSet> registers;
    if (mSound->QueryInterface(cIGZSndRegisterSet::kIid, registers.AsPPVoid()))
        registers->SetRegister(hit::kRegPlayIn3D, 1, false);

    cRZAutoRefCount<gzsnd::cIGZSnd3D> place;
    mSound->QueryInterface(gzsnd::cIGZSnd3D::kIid, place.AsPPVoid());
    place->UnidentifiedSlot15(mRelative);
    place->SetMinDistance(static_cast<float>(mMinDistance));
    place->SetMaxDistance(static_cast<float>(mMaxDistance));
    if (mHasPosition) place->SetPosition(static_cast<float>(mX), static_cast<float>(mY), static_cast<float>(mZ));

    // The volume is still the one of the last time here; the new one is set below.
    if (mCell->mFadeInTime == 0) {
        mSound->Play(static_cast<uint32_t>(mSoundVolume), mCell->mLooping, 1);
    } else {
        mSound->Play(0, mCell->mLooping, 1);
        // ORIGINAL-BUG: 0xb0f4f0 fades in over the cell's fade-out time.
        FadeSound(0, mSoundVolume, mCell->mFadeOutTime);
    }
    mState = kPlaying;

    cRZAutoRefCount<cIGZSndUpdateTarget> target;
    if (mSound->QueryInterface(cIGZSndUpdateTarget::kIid, target.AsPPVoid()))
        GetCachedSoundSystem()->AddUpdateTarget(target.Get(), kSoundUpdatePeriod);

    DrawVolume();
    ComputeSoundVolume();
    mSound->SetVolume(static_cast<uint32_t>(mSoundVolume));
    if (mCell->mLooping) mLoopBeatsLeft = mCell->mLoopBeats;

    int32_t semitones;
    if (DrawSemitones(semitones)) {
        const double pitch = static_cast<int32_t>(mSound->UnidentifiedSlot26()); // the pitch SetPitch sets
        const double changed = semitones >= 0 ? pitch * SemitoneRatio(semitones) : pitch / SemitoneRatio(semitones);
        mSound->SetPitch(static_cast<uint32_t>(static_cast<int32_t>(changed)));
    }
    return true;
}

// The cell's sound, by the id in its name or by the name itself.
bool cFreshCellPlayer::MakeSound()
{
    // ORIGINAL-BUG: 0xb0f365 / 0xb0f3b6 write over the sound a finished fade-out left here (Update), without releasing it.
    void *sound = mSound;
    bool isMade;
    if (HasSoundId(mCell->mName)) {
        mCell->mSoundId = SoundIdOf(mCell->mName);
        isMade = GetCachedSoundManager()->CreateObject(mCell->mSoundId, 0, 0, cIGZSnd::kIid, &sound);
    } else {
        cRZFileName path(mCell->mName);
        cRZString name(*path.GetName());
        isMade = GetCachedSoundManager()->CreateObjectByName(&name, 0, 0, cIGZSnd::kIid, &sound);
    }
    mSound = static_cast<cIGZSnd *>(sound);
    return isMade && mSound;
}

bool cFreshCellPlayer::PlayExternal(cFreshCell *cell)
{
    ++StartedCellCount();
    mState = kPlaying;
    DrawVolume();
    ComputeSoundVolume();
    if (mCell->mLooping) mLoopBeatsLeft = mCell->mLoopBeats;

    // ORIGINAL-BUG: 0xb0f6f8 takes the ratio of a lowered pitch as it is, so the sound goes up instead of down.
    int32_t semitones;
    const double ratio = DrawSemitones(semitones) ? SemitoneRatio(semitones) : 1.0;

    uint64_t id = HasSoundId(cell->mName) ? SoundIdOf(cell->mName) : 0;
    if (id == 0) {
        cRZFileName path(cell->mName);
        const char *const name = path.GetNameSplit()->ToChar();
        const uint32_t high = StringKeyParser::Crc32(name, true);
        const uint32_t low = StringKeyParser::Crc24(name, false) | 0xff000000;
        id = (static_cast<uint64_t>(high) << 32) | low;
    }

    if (!mExternalSystem->StartSound(mExternalOwner, cell->mName.ToChar(), id, cell, mRelative, cell->mLooping,
                                     static_cast<float>(cell->mFadeInTime)))
        return false;
    mExternalSystem->SetSoundPosition(mExternalOwner, cell, static_cast<float>(mX), static_cast<float>(mY),
                                      static_cast<float>(mZ));
    mExternalSystem->SetSoundDistances(mExternalOwner, cell, static_cast<float>(mMinDistance),
                                       static_cast<float>(mMaxDistance));
    mExternalSystem->SetSoundVolume(mExternalOwner, cell, static_cast<float>(mSoundVolume) / kFullVolume);
    mExternalSystem->SetSoundPitch(mExternalOwner, cell, static_cast<float>(ratio));
    return true;
}

bool cFreshCellPlayer::Stop()
{
    if (mExternalSystem) return StopExternal(mCell);
    if (mSound) {
        SoundSystemRef system;
        if (system.Get()) {
            cRZAutoRefCount<cIGZSndUpdateTarget> target;
            if (mSound->QueryInterface(cIGZSndUpdateTarget::kIid, target.AsPPVoid())) system->RemoveUpdateTarget(target.Get());
        }
    }
    if (mState == kPlaying) {
        if (mCell->mFadeOutTime == 0) {
            ReleaseSound();
        } else {
            mState = kFadingOut;
            if (mSound) FadeSound(static_cast<int32_t>(mSound->GetVolume()), 0, mCell->mFadeOutTime);
        }
    } else if (mState != kFadingOut) {
        mState = kIdle;
    }
    return true;
}

bool cFreshCellPlayer::StopExternal(cFreshCell *cell)
{
    if (mState == kPlaying) {
        mExternalSystem->StopSound(mExternalOwner, cell, static_cast<float>(cell->mFadeOutTime));
        // ORIGINAL-BUG: without a fade-out (0xb0fa3c) the player stays "playing"; Update puts that right, for a cell that
        // does not loop.
        if (cell->mFadeOutTime != 0) mState = kFadingOut;
    } else if (mState != kFadingOut) {
        mState = kIdle;
    }
    return true;
}

bool cFreshCellPlayer::ReleaseSound()
{
    cIGZSnd *const sound = mSound;
    mSound = nullptr;
    if (sound) sound->Release();
    mState = kIdle;
    mStopRequested = false;
    return true;
}

void cFreshCellPlayer::Update()
{
    if (mState == kPlaying) {
        if (mCell->mLooping) {
            --mLoopBeatsLeft;
            if (mStopRequested) {
                if (mLoopBeatsLeft != 0) ReleaseSound();
            } else if (mLoopBeatsLeft == 0) {
                mLoopBeatsLeft = mCell->mLoopBeats;
            }
            return;
        }
        if (IsExternalSoundOver()) {
            LetExternalSoundGo();
        } else {
            if (!mSound || mSound->IsPlaying()) return;
            Stop();
        }
    } else if (mState == kFadingOut) {
        if (IsExternalSoundOver()) {
            LetExternalSoundGo();
        } else {
            if (!mSound || mSound->GetVolume() != 0) return;
            ReleaseSound();
        }
    } else {
        return;
    }
    mState = kIdle;
}

bool cFreshCellPlayer::IsExternalSoundOver()
{
    return mExternalSystem && !mExternalSystem->IsSoundPlaying(mExternalOwner, mCell);
}

void cFreshCellPlayer::LetExternalSoundGo()
{
    mExternalSystem->StopSound(mExternalOwner, mCell, static_cast<float>(mCell->mFadeOutTime));
}

// cIGZSnd's slot 22: from one volume to another.
void cFreshCellPlayer::FadeSound(int32_t from, int32_t to, int32_t ms)
{
    mSound->FadeTo(static_cast<uint32_t>(from), static_cast<uint32_t>(to), static_cast<uint32_t>(ms), 1);
}

void cFreshCellPlayer::PlaceByCell()
{
    if (!mCell) return;
    if (IsEveryPositionRandom()) mCell->mRandomPosition = true;

    // -1 to 1 along each axis; at the centre, a random side.
    constexpr double kHalf = cFreshCell::kCentre;
    double x = (mCell->mPositionX - cFreshCell::kCentre) / kHalf;
    double z = (mCell->mPositionZ - cFreshCell::kCentre) / kHalf;
    const bool drawsX = mCell->mRandomPosition && mCell->mPositionX == cFreshCell::kCentre;
    const bool drawsZ = mCell->mRandomPosition && mCell->mPositionZ == cFreshCell::kCentre;
    if (drawsX && drawsZ) {
        uint32_t side = DrawRandom() & 3;
        if (IsSideForced()) side = ForcedSide();
        constexpr double kSides[][2] = {{0, 1}, {0, -1}, {-1, 0}, {1, 0}};
        if (side < 4) {
            x = kSides[side][0];
            z = kSides[side][1];
        }
    } else if (drawsX) {
        x = (DrawRandom() & 1) ? 1.0 : -1.0;
    } else if (drawsZ) {
        z = (DrawRandom() & 1) ? 1.0 : -1.0;
    }

    constexpr double kDistance = 100.0;
    cRZAutoRefCount<gzsnd::cIGZSnd3D> place;
    mSound->QueryInterface(gzsnd::cIGZSnd3D::kIid, place.AsPPVoid());
    place->SetPosition(static_cast<float>(x * kDistance), 0.0f, static_cast<float>(z * kDistance));
}

// ---- helpers ----

bool cFreshCellPlayer::HasSoundId(const cIGZString &name) const
{
    uint32_t digits = 0;
    const char *const text = name.ToChar();
    const uint32_t length = name.Strlen();
    for (uint32_t i = 0; i < length; ++i) {
        digits = std::strchr("0123456789abcdefABCDEF", text[i]) ? digits + 1 : 0;
        if (digits == kSoundIdDigits) return true;
    }
    return false;
}

uint32_t cFreshCellPlayer::DrawRandom() { return mPlayer->mRandom->RandomUint32Uniform(); }

void cFreshCellPlayer::ComputeSoundVolume()
{
    constexpr int32_t kFullSquared = kFullVolume * kFullVolume;
    const int32_t own = Product(mCell->mVolume, mRandomVolume);
    const int32_t played = Product(mPlayer->mVolume, own) / kFullSquared;
    mSoundVolume = Product(Product(mPlayer->mScore->mVolume, mVolume), played) / kFullSquared;
}

void cFreshCellPlayer::DrawVolume()
{
    mRandomVolume = kFullVolume;
    if (mCell->mRandomVolume) mRandomVolume -= std::abs(static_cast<int32_t>(DrawRandom())) % (kFullVolume / 4);
}

// A random pitch change in the cell's range; false when it has none.
bool cFreshCellPlayer::DrawSemitones(int32_t &semitones)
{
    const int32_t lowest = mCell->mMinSemitones, highest = mCell->mMaxSemitones;
    if ((lowest == 0 && highest == 0) || lowest > highest) return false;
    // ORIGINAL-BUG: 0xb0f5b9 / 0xb0f6da take the draw as signed, so half the time the change is as far below `lowest`.
    semitones = lowest + static_cast<int32_t>(DrawRandom()) % (highest - lowest + 1);
    return true;
}
