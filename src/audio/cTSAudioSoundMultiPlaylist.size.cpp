// cTSAudioSoundMultiPlaylist: see cTSAudioSoundMultiPlaylist.h. The game built this module for size (/O1).
#include "audio/cTSAudioSoundMultiPlaylist.h"

#include <algorithm>

cTSAudioSoundMultiPlaylist::cTSAudioSoundMultiPlaylist() = default;
cTSAudioSoundMultiPlaylist::~cTSAudioSoundMultiPlaylist() = default;

cITSAudioSoundMultiPlaylist *__cdecl cTSAudioSoundMultiPlaylist::Create() { return new cTSAudioSoundMultiPlaylist; }

bool cTSAudioSoundMultiPlaylist::QueryInterface(uint32_t riid, void **out)
{
    if (riid != cITSAudioSoundMultiPlaylist::kIid && riid != cITSAudioSoundPlaylist::kIid)
        return cRZUnknown::QueryInterface(riid, out);
    *out = static_cast<cITSAudioSoundMultiPlaylist *>(this);
    AddRef();
    return true;
}

bool cTSAudioSoundMultiPlaylist::Init()
{
    if (mInitialized) return true;
    Reset();
    if ((mFlags & (kShuffle | kShuffleOnReset)) == kShuffle) Shuffle(); // with both, the playlists have shuffled in Reset
    mInitialized = true;
    return true;
}

bool cTSAudioSoundMultiPlaylist::Shutdown()
{
    mInitialized = false;
    return true;
}

void cTSAudioSoundMultiPlaylist::SetFlags(uint32_t flags)
{
    mFlags |= flags;
    for (const auto &playlist : mPlaylists) playlist->SetFlags(flags);
}

void cTSAudioSoundMultiPlaylist::ClearFlags(uint32_t flags)
{
    mFlags &= ~flags;
    for (const auto &playlist : mPlaylists) playlist->ClearFlags(flags);
}

// The playlist that plays, null without any. DEVIATION(ub-fix): 0x23455d and 0x234605 read the end of the list as a playlist
// when the first ones came after Init or a Reset; here the first of them plays.
cITSAudioSoundPlaylist *cTSAudioSoundMultiPlaylist::CurrentPlaylist()
{
    if (mCurrent == mPlaylists.end()) mCurrent = mPlaylists.begin();
    return mPlaylists.empty() ? nullptr : mCurrent->Get();
}

bool cTSAudioSoundMultiPlaylist::Add(uint64_t id)
{
    if (!mInitialized) return false;
    cITSAudioSoundPlaylist *const playlist = CurrentPlaylist();
    return playlist && playlist->Add(id);
}

bool cTSAudioSoundMultiPlaylist::Remove(uint64_t id)
{
    return std::any_of(mPlaylists.begin(), mPlaylists.end(), [id](const auto &playlist) { return playlist->Remove(id); });
}

bool cTSAudioSoundMultiPlaylist::Clear()
{
    mPlaylists.clear();
    mCurrent = mPlaylists.begin(); // DEVIATION(ub-fix): 0x23471c leaves it at the freed node
    return true;
}

uint32_t cTSAudioSoundMultiPlaylist::GetCount()
{
    uint32_t count = 0;
    for (const auto &playlist : mPlaylists) count += playlist->GetCount();
    return count;
}

void cTSAudioSoundMultiPlaylist::Shuffle()
{
    for (const auto &playlist : mPlaylists) playlist->Shuffle();
    Reset();
}

// A playlist that has no more (0) gives way to the next; after the last, all start again.
uint64_t cTSAudioSoundMultiPlaylist::PickSoundId()
{
    if (!mInitialized || GetCount() == 0) return 0;
    cITSAudioSoundPlaylist *playlist = CurrentPlaylist();
    if (!playlist) return 0;
    for (;;) {
        if (const uint64_t id = playlist->PickSoundId()) return mLastPicked = id;
        if (++mCurrent == mPlaylists.end()) Reset();
        playlist = mCurrent->Get();
    }
}

void cTSAudioSoundMultiPlaylist::Reset()
{
    for (const auto &playlist : mPlaylists) playlist->Reset();
    mCurrent = mPlaylists.begin();
}

void cTSAudioSoundMultiPlaylist::AddPlaylist(cITSAudioSoundPlaylist *playlist)
{
    if (playlist) mPlaylists.emplace_back(playlist);
}

bool cTSAudioSoundMultiPlaylist::RemovePlaylist(cITSAudioSoundPlaylist *playlist)
{
    const auto found = std::find_if(mPlaylists.begin(), mPlaylists.end(),
                                    [playlist](const auto &held) { return held.Get() == playlist; });
    if (found == mPlaylists.end()) return false;
    if (mCurrent == found) ++mCurrent; // DEVIATION(ub-fix): 0x2346e8 leaves it at the freed node
    mPlaylists.erase(found);
    return true;
}
