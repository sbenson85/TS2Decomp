#pragma once
// cHitMan (RTTI name), the HIT sound script manager: system service 0x1b2ce671, COM class 0x7b1bd993 (registered by
// cHitManCOMDirector). It keeps the loaded script files, the sound environment models, the control groups' volumes, the scripts'
// globals and what the tracks share: sequence groups, segments, duck priorities. 0x120 bytes, /O1. RVAs 1.18.0.187. Lane 261223zf
// (two slots: 261223o).
//
// Faces (RTTI order): +0 rz::cRZSystemService (vtable 0xe818e8, 19 slots: the service's 13, then the class's own), +4 its
// cRZUnknownMT (0xe81938, 6 slots), +0x1c cIHitMan (0xe81954, 50 slots).
//
// Made only by Create (0xb2a343, hooked), so every manager carries our vtables. Slot 16 of cIHitMan is cHitTrackPlayer's
// (cHitTrackPlayer::CreateTrackPlayer).
#include "audio/cHitSemDefaults.h"
#include "audio/cIHitControlGroup.h"
#include "audio/cIHitTrackDataBlock.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cIHit.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/RZSystemServiceBase.h"
#include "rz/cRZCriticalSection.h"
#include "rz/cRZRandom.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <list>
#include <map>

class cHitPropertySetTrackResource;
class cIGZFile;
class cIGZSndSys;
class cRZString;

class cHitMan : public rz::cRZSystemService, public cIHitMan {
public:
    static constexpr uint32_t kVTable = 0xe818e8;
    static constexpr uint32_t kUnknownVTable = 0xe81938; // +4
    static constexpr uint32_t kHitManVTable = 0xe81954;  // +0x1c
    static constexpr uint32_t kHitListType = 0x7b1acfcd;     // the record type of a list
    static constexpr uint32_t kTrackPlayerType = 0xa3cd96cf;
    // The definition every track falls back to, under this key in the resource cache.
    static constexpr cGZPersistResourceKey kDefaultTrackKey{0x0b8d821a, 0xfc45caf7, 0xab903a1b, 0xadd06a4c};

    cHitMan();           // 0xb2cdc7
    ~cHitMan() noexcept override; // 0xb2cfe0; deleting 0xb2d1f6, by the +4 thunk 0xb2d1cf
    static cHitMan *__cdecl Create(); // 0xb2a343

    // ---- cIGZUnknown (every face) ----
    bool QueryInterface(uint32_t riid, void **out) override;                       // 0xb2e1bb, thunks 0xb2e216 and 0xb2e21e
    uint32_t AddRef() override { return cRZSystemService::AddRef(); }              // folded 0x1b9640
    uint32_t Release() override { return cRZSystemService::Release(); }            // folded 0x1b967a

    // ---- cIGZSystemService (Init and Shutdown are also cIHitMan's 3 and 4) ----
    int32_t GetServicePriority() override { return 0x7a11f; } // 5, 0xb2da94: whatever the constructor was given
    bool Init() override;                                     // 8, 0xb2db22
    bool Shutdown() override;                                 // 9, 0xb2e5ec

    // ---- the class's own (+0) ----
    // 13, 0xb2d6cb: the three numbers of eight hexadecimal digits a resource's file name holds, as the first words of its key.
    virtual bool ParseResourceKey(const cRZString &name, cGZPersistResourceKey *key);
    virtual bool LoadTrackResource(const cGZPersistResourceKey *key); // 14, 0xb2e07c: the record read as a script file
    virtual bool LoadTrackData(cIGZFile *file);                       // 15, 0xb2df5c: a new block, which the manager keeps; true
    // 16 and 17 (0xb2d344, 0xb2e42c): the list of the tracks to finish at Shutdown; it holds one at most, the last one set.
    // Nothing but the tests calls the two (src/, tests/ and standalone/ searched by slot name).
    virtual bool SetCurrentTrack(cIGZSnd *track);
    virtual bool ClearCurrentTrack(cIGZSnd *track); // whichever track is given
    virtual std::list<cIGZSnd *> *GetCurrentTracks() { return mCurrentTracks; } // 18, folded 0x1457d0

    // ---- cIHitMan (+0x1c) ----
    void UpdateSoundsForView() override;                                          // 5, 0xb2e906
    bool Reset() override;                                                        // 6, 0xb2e176
    bool UnidentifiedSlot7() override { return true; }                            // 7 (folded 0x144910)
    bool UnidentifiedSlot8() override { return mUnidentified21; }                 // 8 (folded 0x24b3e0)
    bool AddTrackFile(const cIGZString *path) override;                           // 9, 0xb2de2f
    bool AddTrackResource(const cGZPersistResourceKey *key) override;             // 10, 0xb2de27
    bool RemoveTrackFile(const cIGZString *path) override;                        // 11, 0xb2e73c
    bool AddTrackData(cIHitTrackDataBlock *block) override;                       // 12, 0xb2e33d
    bool RemoveTrackData(cIHitTrackDataBlock *block) override;                    // 13, 0xb2e46e
    bool FindTrack(uint32_t id, cIHitTrackDataBlock **block, int32_t *offset) override; // 14, 0xb2daa2
    const uint8_t *GetTrackAddress(uint32_t id) override;                         // 15, 0xb2e6f2
    bool CreateTrackPlayer(uint32_t riid, void **out) override;                   // 16, 0xb2d56f
    bool GetHitList(uint32_t idLow, uint32_t idHigh, uint32_t riid, void **out) override; // 17, 0xb2d8e0
    bool CreateChannel(uint32_t a, cIGZSnd **out) override;                       // 18, 0xb2d42c
    void RemoveChannel(cIGZSnd *channel) override;                                // 19, 0xb2d83e
    bool AddEnvironmentModel(cIHitSem *model) override;                           // 20, 0xb2e2ee
    bool RemoveEnvironmentModel(uint32_t id) override;                            // 21, 0xb2e448
    bool RemoveEnvironmentModels() override;                                      // 22, 0xb2e3fe
    cIHitSem *GetEnvironmentModel(uint32_t id) override;                          // 23, 0xb2d9e9
    bool QueryEnvironmentModel(uint32_t id, uint32_t riid, void **out) override;  // 24, 0xb2da08
    uint32_t GetEnvironmentModelCount() override { return static_cast<uint32_t>(mEnvironmentModels.size()); } // 25 (folded)
    cIHitSem *GetEnvironmentModelAt(uint32_t index) override;                     // 26, 0xb2da33: index below the count
    uint32_t Random(int32_t high, int32_t low) override;                          // 27, 0xb2e2d6
    uint32_t Callback(uint32_t, uint32_t) override { return 0; }                  // 28 (folded 0x6c6a0)
    void SetErrorFunction(ErrorFunction function) override { mErrorFunction = function; } // 29 (folded 0x239740)
    void ReportError(cIHitTrackPlayer *player, const char *text) override;        // 30, 0xb2db0f
    bool SetGlobal(uint32_t id, uint32_t value) override;                         // 31, 0xb2e598
    uint32_t GetGlobal(uint32_t id) override;                                     // 32, 0xb2d9bc
    bool GetSourceParameter(uint32_t object, uint32_t parameter, uint32_t *out) override; // 33, 0xb2da9a: there must be a provider
    bool SetSourceParameterProvider(cIHitSourceParameterProvider *provider) override;     // 34, 0xb2e32c
    cIHitSourceParameterProvider *GetSourceParameterProvider() override { return mSourceParameterProvider.Get(); } // 35 (folded)
    cIHitControlGroup *GetControlGroup(int32_t id) override;                      // 36, 0xb2d488
    bool AddToControlGroup(int32_t group, int32_t number) override;               // 37, 0xb2d365
    void SetSequenceGroupTrack(uint32_t group, cIGZSnd *track) override;          // 38, 0xb2e5c6
    bool GetSequenceGroupTrack(uint32_t group, cIGZSnd **track) override;         // 39, 0xb2da5f
    void Duck(cIGZSnd *track, uint32_t priority) override;                        // 40, 0xb2d5e3
    uint32_t GetDuckPriority(cIGZSnd *track) override;                            // 41, 0xb2d662
    uint32_t GetHighestDuckPriority() override;                                   // 42, 0xb2d58f
    void ClearDucking() override;                                                 // 43, 0xb2d5c0
    void SetSegment(uint32_t group, cIGZUnknown *segment) override;               // 44, 0xb2d2f8
    bool QuerySegment(uint32_t group, uint32_t riid, void **out) override;        // 45, 0xb2d810
    void RemoveSegment(uint32_t group) override;                                  // 46, 0xb2e409
    uint32_t GetSegmentGroup(cIGZUnknown *segment) override;                      // 47, 0xb2d8a7
    SegmentMap *GetSegments() override { return &mSegments; }                     // 48 (folded 0x418be0)
    bool AddTypeGroup(uint32_t type, uint32_t group) override;                    // 49, 0xb2d3b0

private:
    using TrackData = cRZAutoRefCount<cIHitTrackDataBlock>;

    void CreateGlobals();
    void CreateDefaultTrack();
    void CreateDefaultChannel();
    void RemoveTrackDataAndBytes(std::list<TrackData>::iterator at);

    bool mInitialized = false;     // +0x20
    bool mUnidentified21 = false;  // +0x21: what slot 8 answers (nothing calls it); no method sets it
    cRZCriticalSection mLock;      // +0x24: never taken by the class
    cIGZSndSys *mSoundSystem = nullptr; // +0x2c: not counted. DEVIATION(init): 0xb2cdc7 leaves it as the memory had it until Init
    std::list<cIGZSnd *> *mCurrentTracks = nullptr; // +0x30: from Init to Shutdown
    uint32_t mUnused34 = 0;        // +0x34: zeroed by the constructor; no method uses it
    // +0x38: made at 0xb2cdc7; no method fills or reads it. Its values are 32 bytes that need no destructor
    std::map<uint32_t, std::array<uint32_t, 8>> mUnused38;
    // Each of the three as the resource cache holds it, then as a property set.
    cRZAutoRefCount<cIGZPersistResource> mGlobalsResource;        // +0x40
    cRZAutoRefCount<cIGZPropertySetUint32> mGlobals;              // +0x44: SetGlobal's
    cRZAutoRefCount<cIGZPersistResource> mDefaultTrackResource;   // +0x48
    cRZAutoRefCount<cIGZPropertySetUint32> mDefaultTrack;         // +0x4c
    cRZAutoRefCount<cIGZPersistResource> mDefaultChannelResource; // +0x50
    cRZAutoRefCount<cIGZPropertySetUint32> mDefaultChannel;       // +0x54
    cRZAutoRefCount<cIHitSourceParameterProvider> mSourceParameterProvider;     // +0x58
    std::map<cIGZSnd *, int32_t> mDuckPriorities;                 // +0x5c
    std::list<cIGZSnd *> mChannels;                               // +0x64: counted until RemoveChannel
    std::map<uint32_t, cRZAutoRefCount<cIHitSem>> mEnvironmentModels; // +0x6c
    std::list<TrackData> mTrackData;                              // +0x74: the newest file first
    int32_t mTrackDataUsers = 0;                                  // +0x7c: how many calls are in mTrackData; never tested
    std::map<uint32_t, cRZAutoRefCount<cIGZSnd>> mSequenceGroups; // +0x80
    cRZRandom mRandom;                                            // +0x88
    // +0x94: the rest of the game's 0x18-byte generator type (audio/cFreshPlacementGrid.h). DEVIATION(init): 0xb2cdc7 leaves
    // the three as the memory had them
    uint32_t mUnused94[3] = {};
    ErrorFunction mErrorFunction;                                 // +0xa0
    std::map<int32_t, uint32_t> mUnusedA4;                        // +0xa4: made at 0xb2cdc7; no method fills or reads it
    std::map<int32_t, cIHitControlGroup *> mControlGroups;        // +0xac: by id, counted
    SegmentMap mSegments;                                         // +0xb4: by group
    std::map<uint32_t, std::list<uint32_t> *> mTypeGroups;        // +0xbc: the groups to look for a resource type in
    cHitSem2dDefault mSem2d;                                      // +0xc4
    cHitSem3dDefault mSem3d;                                      // +0xf0
    uint32_t mUnused11c = 0; // no method uses it. DEVIATION(init): 0xb2cdc7 leaves it as the memory had it

    static void CheckLayout();
};
static_assert(sizeof(cHitMan) == 0x120, "new 0x120 in Create");

// 0x9c5993 (__cdecl): the data directory (the file system service's), into `out`.
void __cdecl GetDataDirectory(cRZString &out);

// 0xb2d697: what UpdateSoundsForView hands to cIGZSndSys::ForEachUpdateTarget. Always true (go on).
bool __cdecl UpdateSoundForView(cIGZUnknown *target, uint32_t, void *);

// 0xb2daf4: what a script error does until SetErrorFunction: the track ends as failed; the text is not looked at.
void __cdecl FailTrack(cIHitTrackPlayer *player, const char *text);
