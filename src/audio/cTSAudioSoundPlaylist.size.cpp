// cTSAudioSoundPlaylist (lane 261224b, src/audio/cTSAudioSoundPlaylist.h).
#include "audio/cTSAudioSoundPlaylist.h"

#include <algorithm>
#include <iterator>
#include <new>

cITSAudioSoundPlaylist *__cdecl cTSAudioSoundPlaylist::Create()
{
    return new cTSAudioSoundPlaylist;
}

cTSAudioSoundPlaylist::cTSAudioSoundPlaylist() { mRandom.ConstructAt(0xffffffffu, 0x234198); }

cTSAudioSoundPlaylist::~cTSAudioSoundPlaylist() = default;

bool cTSAudioSoundPlaylist::QueryInterface(uint32_t riid, void **out)
{
    if (riid != cITSAudioSoundPlaylist::kIid) return cRZUnknown::QueryInterface(riid, out);
    *out = static_cast<cITSAudioSoundPlaylist *>(this);
    AddRef();
    return true;
}

uint32_t cTSAudioSoundPlaylist::AddRef() { return cRZUnknown::AddRef(); }
// The last one destroys it: 0x2341c8, 0x2341a8 (the list).
uint32_t cTSAudioSoundPlaylist::Release() { return cRZUnknown::Release(); }

bool cTSAudioSoundPlaylist::Init()
{
    if (mInitialized) return true;
    Reset();
    if ((mFlags & (kShuffle | kShuffleOnReset)) == kShuffle) Shuffle(); // with both, Reset has shuffled
    mInitialized = true;
    return true;
}

bool cTSAudioSoundPlaylist::Shutdown()
{
    mInitialized = false;
    return true;
}

void cTSAudioSoundPlaylist::SetFlags(uint32_t flags) { mFlags |= flags; }
void cTSAudioSoundPlaylist::ClearFlags(uint32_t flags) { mFlags &= ~flags; }

bool cTSAudioSoundPlaylist::Add(uint64_t id)
{
    mSoundIds.push_back(id);
    return true;
}

// A sound that is not there sends the playlist back to its start (the original does so too).
bool cTSAudioSoundPlaylist::Remove(uint64_t id)
{
    const auto found = std::find(mSoundIds.begin(), mSoundIds.end(), id);
    if (found == mSoundIds.end()) {
        mCurrent = mSoundIds.begin();
        return false;
    }
    // DEVIATION(ub-fix): <0x2343b8> the original leaves the current one pointing at the freed node when the sound removed
    // is the next to play; the one after it plays instead.
    if (mCurrent == found) ++mCurrent;
    mSoundIds.erase(found);
    return true;
}

bool cTSAudioSoundPlaylist::Clear()
{
    mSoundIds.clear();
    mCurrent = mSoundIds.begin();
    return true;
}

// Draws one of the sounds not drawn yet (they are at the front) and puts it at the end, until all are drawn; then the sound
// picked last goes behind the others, so it is not heard twice in a row.
void cTSAudioSoundPlaylist::Shuffle()
{
    for (uint32_t left = GetCount(); left != 0; --left) {
        const auto drawn = std::next(mSoundIds.begin(), mRandom.RandomUint32Uniform(left - 1));
        const uint64_t id = *drawn;
        mSoundIds.erase(drawn);
        mSoundIds.push_back(id);
    }
    for (uint32_t left = GetCount(); left != 0 && mSoundIds.front() == mLastPicked; --left) {
        mSoundIds.pop_front();
        mSoundIds.push_back(mLastPicked);
    }
    mCurrent = mSoundIds.begin();
}

uint64_t cTSAudioSoundPlaylist::PickSoundId()
{
    if (!mInitialized || GetCount() == 0) return 0;
    if (mCurrent == mSoundIds.end()) {
        if (!(mFlags & kLoop)) return 0;
        Reset();
    }
    mLastPicked = *mCurrent;
    ++mCurrent;
    return mLastPicked;
}

void cTSAudioSoundPlaylist::Reset()
{
    if (mFlags & kShuffleOnReset) Shuffle();
    mCurrent = mSoundIds.begin();
}

// ---- the hooks' entry points ----

namespace {
cTSAudioSoundPlaylist *Self(cITSAudioSoundPlaylist *face) { return static_cast<cTSAudioSoundPlaylist *>(face); }
} // namespace

cTSAudioSoundPlaylist *__fastcall cTSAudioSoundPlaylistAdapters::Construct(void *memory)
{
    return ::new (memory) cTSAudioSoundPlaylist;
}
void __fastcall cTSAudioSoundPlaylistAdapters::Destruct(cTSAudioSoundPlaylist *self)
{
    self->cTSAudioSoundPlaylist::~cTSAudioSoundPlaylist();
}
bool __fastcall cTSAudioSoundPlaylistAdapters::QueryInterface(cTSAudioSoundPlaylist *self, void *, uint32_t riid, void **out)
{
    return self->cTSAudioSoundPlaylist::QueryInterface(riid, out);
}
void __fastcall cTSAudioSoundPlaylistAdapters::SetFlags(Face *face, void *, uint32_t flags)
{
    Self(face)->cTSAudioSoundPlaylist::SetFlags(flags);
}
void __fastcall cTSAudioSoundPlaylistAdapters::ClearFlags(Face *face, void *, uint32_t flags)
{
    Self(face)->cTSAudioSoundPlaylist::ClearFlags(flags);
}
bool __fastcall cTSAudioSoundPlaylistAdapters::Add(Face *face, void *, uint64_t id)
{
    return Self(face)->cTSAudioSoundPlaylist::Add(id);
}
bool __fastcall cTSAudioSoundPlaylistAdapters::Remove(Face *face, void *, uint64_t id)
{
    return Self(face)->cTSAudioSoundPlaylist::Remove(id);
}
bool __fastcall cTSAudioSoundPlaylistAdapters::Clear(Face *face) { return Self(face)->cTSAudioSoundPlaylist::Clear(); }
void __fastcall cTSAudioSoundPlaylistAdapters::Shuffle(Face *face) { Self(face)->cTSAudioSoundPlaylist::Shuffle(); }
uint64_t __fastcall cTSAudioSoundPlaylistAdapters::PickSoundId(Face *face)
{
    return Self(face)->cTSAudioSoundPlaylist::PickSoundId();
}
void __fastcall cTSAudioSoundPlaylistAdapters::Reset(Face *face) { Self(face)->cTSAudioSoundPlaylist::Reset(); }
