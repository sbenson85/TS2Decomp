#pragma once
// cTSAudioSoundStitcher: a band. It takes the sounds whose names begin with its prefix, in phrases of one length, and gives
// each object that asks for one a player of its own (cTSAudioSoundStitcherInstance), which stitches the object's sounds
// together so that all players keep time. The first player that plays leads: the others follow its variants.
//
// 0x20 bytes, /O1. RVAs are 1.18.0.187; docs/subsystems/audio.md. One face, cRZUnknown (vtable 0xdadd54, 6 slots).
#include "audio/cTSAudioSoundStitcherInstance.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZRefCount.h"

#include <cstddef>
#include <cstdint>
#include <list>

class cITSAudioEvent;
class cRZString;

class cTSAudioSoundStitcher : public cRZUnknown {
public:
    static constexpr uint32_t kBandPrefix = 0x646e6162; // "band": the stitcher with it takes every sound

    cTSAudioSoundStitcher(uint32_t prefix, uint32_t playerCount); // 0x24315e
    ~cTSAudioSoundStitcher() noexcept override;                   // 0x2431ae; deleting 0x243200

    // The first four characters of a name as a word; zeros for the ones a shorter name does not have.
    static uint32_t PrefixOf(const cRZString &name);

    bool Shutdown(); // 0x24321f

    // 0x243231: a sound for an object. False when it is another stitcher's, can't be opened, or finds no player free (the
    // object is told then).
    bool StartSound(cITSAudioEvent *event);
    bool StopSound(uint32_t object); // 0x243649: the players go when no one plays any more
    void StopAllSounds();            // 0x243716
    void Update(uint32_t now);       // 0x2437a1

    using PlayerRef = cRZAutoRefCount<cTSAudioSoundStitcherInstance>;

    // Null from the constructor (0x24315e) on: no method sets it, and Shutdown (0x24321f) lets it go.
    cRZAutoRefCount<cIGZUnknown> mUnused08; // +0x08
    uint32_t mPrefix;               // +0x0c
    uint32_t mPlayerCount;          // +0x10
    bool mStarted = false;          // +0x14 the players are there
    std::list<PlayerRef> mPlayers;  // +0x18

private:
    bool CreatePlayers(uint64_t sound, uint32_t object);             // inline in 0x243231
    void RemoveFirstPlayer();                                        // inline in 0x243649 and 0x243716
    void UpdateLeader();                                             // 0x243831
    cTSAudioSoundStitcherInstance *FindPlayer(uint32_t object) const; // 0x2437fa: the one that plays for the object
    cTSAudioSoundStitcherInstance *FindIdlePlayer() const;            // 0x2437d2
};
static_assert(sizeof(cTSAudioSoundStitcher) == 0x20, "new 0x20 in cTSAudioSoundStitcherManager::Init");
static_assert(offsetof(cTSAudioSoundStitcher, mPrefix) == 0x0c);
static_assert(offsetof(cTSAudioSoundStitcher, mPlayerCount) == 0x10);
static_assert(offsetof(cTSAudioSoundStitcher, mStarted) == 0x14);
static_assert(offsetof(cTSAudioSoundStitcher, mPlayers) == 0x18);
