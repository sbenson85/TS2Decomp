#pragma once
// The HIT sound script's interfaces a track player implements or calls (lane 261223c). Names and slot orders are the image's
// RTTI and vtables: cIHitTrackPlayer (cHitTrackPlayer 0xe82330), cIHitMan (cHitMan's +0x1c face 0xe81954), cIHitList
// (cHitList 0xe83670), cIHitTrackDataBlock (cHitTrackDataBlock 0xe81b34), cIHitControlGroup (cHitControlGroup 0xe81a20) and
// cIHitSem (cHitSem 0xe81864, cHitSem2dDefault 0xe81888). Slot names are tentative.
#include "audio/cIHitControlGroup.h"
#include "audio/cIHitTrackDataBlock.h"
#include "gz/cIGZSnd.h"
#include "gz/cIGZSndFaces.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"

#include <cstdint>
#include <map>

struct cGZPersistResourceKey;
class cIGZPersistResource;
class cIGZString;

// A HIT list: sounds (64-bit ids) a script picks from. cHitList (gz/cHitList.h) is the one implementer.
class cIHitList : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xdb1acfb2;
    virtual bool UnidentifiedSlot3(uint32_t a) = 0;
    virtual bool Add(uint32_t idLow, uint32_t idHigh) = 0;    // 4 (0xb377b8)
    virtual bool Remove(uint32_t idLow, uint32_t idHigh) = 0; // 5 (0xb37a45)
    virtual bool Clear() = 0;                                 // 6 (0xb37a8b)
    virtual bool SetCriterion(uint32_t criterion) = 0;        // 7 (0xb308d8): how many chosen sounds Choose leaves out
    virtual uint64_t Choose() = 0;                            // 8 (0xb377f4)
    virtual int32_t GetCount() = 0;                           // 9 (0xb2f924)
    // 3, 10, 12, 13 and 15 answer false (the folded 0x18a7a0 and 0x1474b0); nothing calls them.
    virtual bool UnidentifiedSlot10(uint32_t a, uint32_t b) = 0;
    virtual bool GetAt(int32_t index, uint32_t *idLow, uint32_t *idHigh) = 0; // 11 (0xb378a4)
    virtual bool UnidentifiedSlot12(uint32_t a, uint32_t b) = 0;
    virtual bool UnidentifiedSlot13(uint32_t a, uint32_t b) = 0;
    virtual bool SetAt(int32_t index, uint32_t idLow, uint32_t idHigh) = 0;   // 14 (0xb37afa)
    virtual bool UnidentifiedSlot15(uint32_t a, uint32_t b) = 0;
    virtual bool RemoveAt(int32_t index) = 0;                                 // 16 (0xb37aa2)
};

// A sound environment model: how a track's registers become its channel's. cHitSem (misc/ClassesRound3.h) is the base of the
// two the manager has.
class cIHitSem : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xddcf3bd7;
    virtual uint32_t GetId() = 0;                                                        // 3
    virtual bool GetName(cIGZString &out) = 0;                                           // 4 (0xb2d992)
    virtual bool Update(cIGZSndRegisterSet *track, cIGZSndRegisterSet *channel) = 0;     // 5 (2D 0xb37e0f): volume and pan
    virtual bool Initialize(cIGZSndRegisterSet *track, cIGZSndRegisterSet *channel) = 0; // 6 (2D 0xb37c29): the rest
};

class cIHitTrackPlayer;

// What the game tells a script about the object its sound comes from (the name is ours: the image calls slot 3 only).
class cIHitSourceParameterProvider : public cIGZUnknown {
public:
    virtual bool GetSourceParameter(uint32_t object, uint32_t parameter, uint32_t *out) = 0; // 3
};

// The HIT manager (system service 0x1b2ce671): cHitMan (audio/cHitMan.h).
class cIHitMan : public cIGZUnknown {
public:
    static constexpr uint32_t kServiceId = 0x1b2ce671;
    static constexpr uint32_t kIid = 0xbb1bd9a8;
    using ErrorFunction = void(__cdecl *)(cIHitTrackPlayer *player, const char *text);
    using SegmentMap = std::map<uint32_t, cRZAutoRefCount<cIGZUnknown>>;

    virtual bool Init() = 0;                                                      // 3
    virtual bool Shutdown() = 0;                                                  // 4
    virtual void UpdateSoundsForView() = 0;                                       // 5 (0xb2e906): every sound the system updates
    virtual bool Reset() = 0;                                                     // 6 (0xb2e176): ClearDucking
    // 7 answers true and 8 hands out a flag nothing sets; nothing calls either.
    virtual bool UnidentifiedSlot7() = 0;
    virtual bool UnidentifiedSlot8() = 0;
    virtual bool AddTrackFile(const cIGZString *path) = 0;                        // 9 (0xb2de2f): a script file, unless loaded already
    virtual bool AddTrackResource(const cGZPersistResourceKey *key) = 0;          // 10 (0xb2de27): the same from a resource
    virtual bool RemoveTrackFile(const cIGZString *path) = 0;                     // 11 (0xb2e73c)
    virtual bool AddTrackData(cIHitTrackDataBlock *block) = 0;                    // 12 (0xb2e33d): counted, and first in the list
    virtual bool RemoveTrackData(cIHitTrackDataBlock *block) = 0;                 // 13 (0xb2e46e)
    virtual bool FindTrack(uint32_t id, cIHitTrackDataBlock **block, int32_t *offset) = 0; // 14 (0xb2daa2): not counted
    virtual const uint8_t *GetTrackAddress(uint32_t id) = 0;                               // 15 (0xb2e6f2): null when unknown
    virtual bool CreateTrackPlayer(uint32_t riid, void **out) = 0;                         // 16 (0xb2d56f, ours: cHitTrackPlayer.h)
    virtual bool GetHitList(uint32_t idLow, uint32_t idHigh, uint32_t riid, void **out) = 0; // 17 (0xb2d8e0): counted
    // 18 (0xb2d42c): the caller's until RemoveChannel; a is not read
    virtual bool CreateChannel(uint32_t a, cIGZSnd **out) = 0;
    virtual void RemoveChannel(cIGZSnd *channel) = 0;                             // 19 (0xb2d83e)
    virtual bool AddEnvironmentModel(cIHitSem *model) = 0;                        // 20 (0xb2e2ee): counted, by its id
    virtual bool RemoveEnvironmentModel(uint32_t id) = 0;                         // 21 (0xb2e448)
    virtual bool RemoveEnvironmentModels() = 0;                                   // 22 (0xb2e3fe): all of them
    virtual cIHitSem *GetEnvironmentModel(uint32_t id) = 0;                       // 23 (0xb2d9e9): not counted, or null
    virtual bool QueryEnvironmentModel(uint32_t id, uint32_t riid, void **out) = 0; // 24 (0xb2da08)
    virtual uint32_t GetEnvironmentModelCount() = 0;                              // 25
    virtual cIHitSem *GetEnvironmentModelAt(uint32_t index) = 0;                  // 26 (0xb2da33): not counted
    virtual uint32_t Random(int32_t high, int32_t low) = 0;                       // 27 (0xb2e2d6)
    virtual uint32_t Callback(uint32_t a, uint32_t b) = 0;                        // 28
    virtual void SetErrorFunction(ErrorFunction function) = 0;                    // 29
    virtual void ReportError(cIHitTrackPlayer *player, const char *text) = 0;     // 30 (0xb2db0f): the registered function's
    virtual bool SetGlobal(uint32_t id, uint32_t value) = 0;                      // 31 (0xb2e598)
    virtual uint32_t GetGlobal(uint32_t id) = 0;                                  // 32 (0xb2d9bc): 0 when not set
    virtual bool GetSourceParameter(uint32_t object, uint32_t parameter, uint32_t *out) = 0; // 33 (0xb2da9a): the provider's answer
    virtual bool SetSourceParameterProvider(cIHitSourceParameterProvider *provider) = 0;     // 34 (0xb2e32c): counted
    virtual cIHitSourceParameterProvider *GetSourceParameterProvider() = 0;                  // 35: not counted
    virtual cIHitControlGroup *GetControlGroup(int32_t id) = 0;                   // 36 (0xb2d488): made when it is new
    // 37 (0xb2d365) hands the number to the group's slot 3, whose set nothing reads
    virtual bool AddToControlGroup(int32_t group, int32_t number) = 0;
    virtual void SetSequenceGroupTrack(uint32_t group, cIGZSnd *track) = 0;       // 38 (0xb2e5c6): counted
    virtual bool GetSequenceGroupTrack(uint32_t group, cIGZSnd **track) = 0;      // 39 (0xb2da5f): not counted; null when none
    virtual void Duck(cIGZSnd *track, uint32_t priority) = 0;                     // 40 (0xb2d5e3): 0 ends it
    virtual uint32_t GetDuckPriority(cIGZSnd *track) = 0;                         // 41 (0xb2d662)
    virtual uint32_t GetHighestDuckPriority() = 0;                                // 42 (0xb2d58f)
    virtual void ClearDucking() = 0;                                              // 43 (0xb2d5c0)
    virtual void SetSegment(uint32_t group, cIGZUnknown *segment) = 0;            // 44 (0xb2d2f8): counted, one per group
    virtual bool QuerySegment(uint32_t group, uint32_t riid, void **out) = 0;     // 45 (0xb2d810): false when none
    virtual void RemoveSegment(uint32_t group) = 0;                               // 46 (0xb2e409)
    virtual uint32_t GetSegmentGroup(cIGZUnknown *segment) = 0;                   // 47 (0xb2d8a7): 0 when none
    virtual SegmentMap *GetSegments() = 0;                                        // 48
    virtual bool AddTypeGroup(uint32_t type, uint32_t group) = 0;                 // 49 (0xb2d3b0): once in the type's list
};

// A player that runs a HIT script (iid 0xbb1be367): cHitTrackPlayer.
class cIHitTrackPlayer : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xbb1be367;
    virtual cIGZSnd *AsSnd() = 0;                                               // 3
    virtual gzsnd::cIGZSnd3D *AsSnd3D() = 0;                                    // 4
    virtual cIGZSndMultipleSources *GetMultipleSourcesInterface() = 0;          // 5
    virtual cIGZSndRegisterSet *GetRegisterSet() = 0;                           // 6
    virtual bool SetPropertySet(cIGZUnknown *definition) = 0;                   // 7: the track's cIGZPropertySetUint32
    virtual bool QueryPropertySet(uint32_t riid, void **out) = 0;               // 8
    virtual bool SetHitList(cIHitList *list) = 0;                               // 9: the one a start begins with
    virtual bool QueryHitList(uint32_t riid, void **out) = 0;                   // 10
    virtual float GetLength() = 0;                                              // 11
    virtual bool ClearRuntimeRegisters() = 0;                                   // 12
    virtual void Update(uint32_t ticks) = 0;                                    // 13: Advance
    // 14, 21, 22 and 27 answer false (folded bodies); nothing calls them.
    virtual bool UnidentifiedSlot14(uint32_t a, uint32_t b, uint32_t c, uint32_t d) = 0; // 14
    virtual bool Start() = 0;                                                   // 15
    virtual void SetFailed() = 0;                                               // 16
    virtual bool HasFailed() = 0;                                               // 17
    virtual bool SingleStep() = 0;                                              // 18: one instruction, then paused
    virtual bool GetProgramCounter(const uint8_t **out) = 0;                    // 19
    virtual ~cIHitTrackPlayer() = default;                                      // 20
    virtual bool UnidentifiedSlot21(uint32_t a, uint32_t b, uint32_t c) = 0;    // 21
    virtual bool UnidentifiedSlot22(uint32_t a, uint32_t b, uint32_t c) = 0;    // 22
    virtual uint32_t GetRefCount() = 0;                                         // 23
    virtual void Advance(uint32_t ticks) = 0;                                   // 24
    // 25 asks whether the track plays, drops the answer and returns false (0xb35aec); nothing calls it.
    virtual bool UnidentifiedSlot25(uint32_t a, uint32_t b) = 0;                // 25
    virtual bool SetTrack(uint32_t id) = 0;                                     // 26: the script to run
    virtual bool UnidentifiedSlot27(uint32_t a, uint32_t b) = 0;                // 27
    virtual bool FinishChannel() = 0;                                           // 28
    virtual bool SetFxType(uint32_t type) = 0;                                  // 29
    virtual bool SetFxLevel(uint32_t level) = 0;                                // 30
    virtual bool SetPitchRegister(uint32_t pitch) = 0;                          // 31
    virtual bool OnRegisterChanged(uint32_t property) = 0;                      // 32
    virtual uint32_t QueryRegister(uint32_t id) = 0;                            // 33: the register set's GetRegister
};
