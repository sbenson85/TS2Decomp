#pragma once
// nTSSG::cVideoBroadcastChannel (lane 261124e, the VB cluster's third part): one television or radio channel of the
// video-broadcast manager (src/sg/cVideoBroadcastManager.h keeps them counted by key). The manager's settings reader
// (0x2acc80) makes one per ini section, names it, gives it its show and commercial folders (resource groups), its file
// instance and its flags, and adds it when Prepare succeeds. A channel plays one movie at a time: Open picks the next
// key (shows in order, a commercial at random between them, or for a "games" channel always the one file), opens the
// resource as a file, chooses the decoder by the file's first three bytes ("MAD": the MadCow decoder, else
// DirectShow), draws it into a procedural texture named after the channel, and hands its sound to every receiver (the TV
// sets tuned to it, cVideoBroadcastReceiver) through a cVideoBroadcastSoundEmitterProxy.
//
// RTTI .?AVcVideoBroadcastChannel@nTSSG@@ (bases cRZUnknown, cIGZUnknown), 0x98 bytes (new 0x98 in 0x2acc80). Its
// vtable 0xdbea3c is cRZUnknown's six slots with slot 3, the deleting destructor 0x3bcb10, its own. Every other member
// is non-virtual, called directly by the manager and by the channel itself.
#include "gz/cGZDBSegmentDirectoryFiles.h" // cGZPersistResourceKey, DirKeyVector
#include "gz/cGZSndSys.h"                  // cIGZSndSys (the sound renderer service)
#include "gz/cIGZFile.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZVideoDecoder.h"
#include "rz/RZUnknownBase.h"
#include "sg/cVideoBroadcastReceiver.h"
#include "sg/cVideoBroadcastSoundEmitterProxy.h"
#include "sg/cProceduralTexture.h"        // nGZSceneGraph::cIProceduralTexture
#include "ts/CountedRef.h"
#include "ts/nTSSGNHoodOccupantManager.h" // SGString

#include <cstddef>
#include <cstdint>
#include <map>

namespace nTSSG {

// The video decoder a channel plays: class 0x8c361fd8, MadCow, or 0x4c574d00, DirectShow.
using ::cIGZVideoDecoder;

// The texture strategy's decoder face (cIVideoTextureUpdateStrategy, iid 0xcc6ef9a6; the strategy is new 0x34 and
// 0x404f50, the image's): slot 3 gives it the decoder whose frames it draws (null: none).
class cIVideoTextureUpdateStrategy : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xcc6ef9a6;
    virtual void SetDecoder(cIGZVideoDecoder *decoder) = 0; // 3
};

class cVideoBroadcastChannel : public rz::cRZUnknown {
public:
    static constexpr uint32_t kSize = 0x98;
    static constexpr uint32_t kVTable = 0xdbea3c;          // the image's table (the tests relate ours to it)
    static constexpr uint32_t kStreamIid = 0x3afd825f;     // the decoder's stream face the receivers are given
    static constexpr uint32_t kGamesType = 0xce8b3fc2;     // the resource type of a games channel's file
    static constexpr uint32_t kMaterialReset = 0;          // the material manager's Reset flags
    static constexpr uint32_t kRendererId = 0x23cecba0;    // the sound renderer service (+0x70)
    static constexpr uint32_t kRendererIid = 0x106077d2;
    static constexpr uint32_t kPersistId = 0x056b906e;     // the persist system service (+0x78)
    static constexpr uint32_t kPersistIid = 0x9af5e924;
    static constexpr uint32_t kSoundManagerId = 0xcba95d2d;
    static constexpr uint32_t kSoundManagerIid = 0x4ba8123a;
    static constexpr uint32_t kTextureClass = 0x6b81dfe9;  // cProceduralTexture
    static constexpr uint32_t kStrategySize = 0x34;
    static constexpr uint32_t kEventClass = 0xcbc79579;    // the framework's audio event class
    static constexpr uint32_t kCheatEvent = 0x2d41d87e;    // Open's event with testing cheats on (the channel's name)
    static constexpr float kTextureScale = 0.7f;           // the image's 0xdb13e4: the texture side from the width

    // 0x3bc860: count 0 (cRZUnknown), not prepared, an empty name, every word 0, no receivers (the map's head made).
    cVideoBroadcastChannel();
    // 0x3bc9c0: the members in reverse (the receivers, the seven counted objects from +0x88 down, the two key lists, the
    // name). Slot 3, 0x3bcb10: the deleting destructor (sized delete 0x98 with flag 1).
    ~cVideoBroadcastChannel() override;
    cVideoBroadcastChannel(const cVideoBroadcastChannel &) = delete;
    cVideoBroadcastChannel &operator=(const cVideoBroadcastChannel &) = delete;

    // ---- the settings (0x2acc80) ----
    void SetKey(uint32_t key) { mKey = key; }                          // the image's folded 0x2108e0 (+0x2c)
    void SetName(const cIGZString &name);                              // 0x3bdc00: the name's slot 17 (Copy)
    void SetSequential(uint8_t playOnce) { mPlayOnce = playOnce; }     // 0x3bdbf0 (+0x31; also hooked)
    void SetFileInstance(uint32_t instance) { mFileInstance = instance; } // folded shared_vf_3bdc80 (+0x34)
    void SetShowGroups(uint32_t group, uint32_t alt) { mShowGroup = group; mShowGroupAlt = alt; }
    void SetCommercialGroup(uint32_t group) { mCommercialGroup = group; } // folded shared_vf_3bdbd0 (+0x40)
    void SetCommercialGroupAlt(uint32_t alt) { mCommercialGroupAlt = alt; }
    void SetCommercialInterval(uint32_t n) { mCommercialInterval = n; } // folded shared_vf_3bdbc0 (+0x64)
    void SetDontRestart(uint8_t dontRestart) { mDontRestart = dontRestart; } // folded 0x3bdbe0 (+0x94)
    // The bytes as stored (the setters keep whatever byte they are given; the callers test it for zero).
    uint8_t HasEnded() const { return mPlayOnce; }                     // folded 0x3bd8f0: byte +0x31
    uint8_t IsStopping() const { return mDontRestart; }                // folded 0x3bd900: byte +0x94

    // 0x3bd610: once (byte +8): the sound renderer service kept (+0x70, counted, null when there is none); the persist
    // system service kept (+0x78) and the key lists built; false (nothing kept but the renderer) without the persist
    // system.
    bool Prepare();
    // 0x3bd720: the persist system's slot 35 fills the show list with the show group's keys and the commercial list
    // with the commercial group's; each alternative group's keys, when it has any, swapped over the list's first ones
    // (std::swap_ranges over the list's length).
    void BuildLists();

    // ---- the receivers ----
    // 0x3bcb40: true at once for a receiver already tuned. Else a new receiver (the id, mState, mKey, mPlayOnce,
    // mDontRestart), counted while used; false when its renderer cannot be made. Else kept in the map; the channel opened
    // when it is not playing; with a movie, the receiver given the stream face and started (false when it refuses, else
    // the emitter's target updated and true); false without a movie.
    bool AddReceiver(uint32_t id);
    bool HasReceiver(uint32_t id);       // 0x3bd5d0
    // 0x3bd9d0: false for an unknown id. Else the receiver (counted while used) taken out of the map, stopped and its
    // objects released; the channel stopped when no receiver is left; true.
    bool RemoveReceiver(uint32_t id);
    void StopReceivers();                // 0x3be060: every receiver's Stop (each counted while used)

    // ---- playing ----
    // 0x3bdcc0: false with no receivers, no next key, no stream, no decoder or no texture; a decoder that refuses to play
    // takes its key off the lists (RemoveKey). With testing cheats on, the sound renderer is told the channel's name. True
    // when playing.
    bool Open();
    // 0x3bdad0: the receivers stopped, the channel stopped and opened again, every receiver given the stream face and
    // started (with a movie), the emitter's target updated; true.
    bool Start();
    // 0x3bdf70: the strategy's decoder cleared, the decoder stopped, shut down and let go, the emitter shut down and let
    // go, the stream closed and let go, not playing; true.
    bool Stop();
    // 0x3bdc90: the texture released (ReleaseTexture), not prepared, the sound renderer let go; true.
    bool Close();
    bool IsPlaying();                    // 0x3bd8d0: the decoder's IsPlaying (false without one)
    void Advance();                      // 0x3be0f0: the texture redrawn (slot 12), when there is one

    // +0x00 cRZUnknown (vtable, count at +4). +0x09-0x0b, +0x32-0x33 and +0x95-0x97 are alignment padding (neither
    // constructor writes +0x32/+0x33; the tests mask them).
    uint8_t mPrepared = 0;                          // +0x08 Prepare done
    SGString mName;                                 // +0x0c the channel's name (its texture's and material's)
    uint32_t mKey = 0;                              // +0x2c the receivers' sound channel; the cheat event's value
    uint8_t mPlaying = 0;                           // +0x30
    uint8_t mPlayOnce = 0;                          // +0x31 "IsGames": always the one file (state 1)
    uint32_t mFileInstance = 0;                     // +0x34 "File": a games channel's instance
    uint32_t mShowGroup = 0;                        // +0x38 "Folder"'s group
    uint32_t mShowGroupAlt = 0;                     // +0x3c its alternative (the settings reader's ~group)
    uint32_t mCommercialGroup = 0;                  // +0x40 "CommercialFolder"'s group
    uint32_t mCommercialGroupAlt = 0;               // +0x44
    uint32_t mShowIndex = 0;                        // +0x48 the next show
    DirKeyVector mShows;                            // +0x4c
    DirKeyVector mCommercials;                      // +0x58
    uint32_t mCommercialInterval = 0;               // +0x64 "CommercialInterval" (kept, not read by the channel)
    int32_t mState = 0;                             // +0x68 PickNextKey's state (0 show, 1 games file, 2 commercial)
    uint32_t mLastCommercial = 0;                   // +0x6c the last commercial's index
    fx::CountedRef<cIGZSndSys> mSoundRenderer;      // +0x70 the sound system service (DispatchEvent posts the cheat event)
    fx::CountedRef<cIGZVideoDecoder> mMovie;        // +0x74
    fx::CountedRef<cIGZUnknown> mPersist;           // +0x78 the persist system (cITSPersistSystem)
    fx::CountedRef<cVideoBroadcastSoundEmitterProxy> mEmitter; // +0x7c
    fx::CountedRef<nGZSceneGraph::cIProceduralTexture> mTexture; // +0x80 the procedural texture
    fx::CountedRef<cIGZUnknown> mStrategy;          // +0x84 its update strategy
    fx::CountedRef<cIGZFile> mStream;               // +0x88 the open resource
    std::map<uint32_t, fx::CountedRef<cVideoBroadcastReceiver>> mReceivers; // +0x8c by receiver id
    uint8_t mDontRestart = 0;                       // +0x94 "DontRestart"

    // ---- the bodies Open and the receivers' calls share ----
    // 0x3bcd60: the next key to play into `out`; false when the lists are empty (a games channel never is).
    bool PickNextKey(cGZPersistResourceKey *out);
    // 0x3bcfa0: the texture for `decoder` (false without either, without its size or the texture manager, or when no
    // texture can be made): side the power of two from 64 to 4096 just above 0.7 of the width; the material of the
    // channel's name reset; a new procedural texture and strategy, the strategy given the decoder, the texture added to
    // the texture manager under `name`.
    bool CreateTexture(const char *name, cIGZVideoDecoder *decoder);
    // 0x3bd1a0: the material of the channel's name reset, the strategy, then the texture let go.
    void ReleaseTexture();
    // 0x3bd200: the sound manager's emitter (slot 40) of the first receiver's instance into `out`; false without
    // receivers or the manager.
    bool SoundOfFirstReceiver(void **out);
    // 0x3bd2b0: the resource `key` opened as a file (counted into `out`): a directory segment's file by its path, else a
    // record opened for reading and wrapped as a file. False without the persist system or a segment for the key.
    bool OpenStream(const cGZPersistResourceKey *key, void **out);
    // 0x3bd920: `key` taken off the show list (its first equal key), else off the commercial list.
    void RemoveKey(const cGZPersistResourceKey *key);
    // 0x3bdc10: with an emitter, its target set to the first receiver's sound (null when there is none).
    void ApplyEmitter();
    // The channel's name, read through its string's slot 5 (as the image does).
    const char *Name() const;
    // The material of Name() reset (the material manager's slot 25), when there is a material manager.
    void ResetMaterial() const;
};
static_assert(sizeof(cVideoBroadcastChannel) == cVideoBroadcastChannel::kSize, "new 0x98 in 0x2acc80");
static_assert(offsetof(cVideoBroadcastChannel, mPrepared) == 0x08);
static_assert(offsetof(cVideoBroadcastChannel, mName) == 0x0c);
static_assert(offsetof(cVideoBroadcastChannel, mKey) == 0x2c);
static_assert(offsetof(cVideoBroadcastChannel, mPlaying) == 0x30);
static_assert(offsetof(cVideoBroadcastChannel, mPlayOnce) == 0x31);
static_assert(offsetof(cVideoBroadcastChannel, mFileInstance) == 0x34);
static_assert(offsetof(cVideoBroadcastChannel, mCommercialGroupAlt) == 0x44);
static_assert(offsetof(cVideoBroadcastChannel, mShows) == 0x4c);
static_assert(offsetof(cVideoBroadcastChannel, mCommercials) == 0x58);
static_assert(offsetof(cVideoBroadcastChannel, mCommercialInterval) == 0x64);
static_assert(offsetof(cVideoBroadcastChannel, mState) == 0x68);
static_assert(offsetof(cVideoBroadcastChannel, mSoundRenderer) == 0x70);
static_assert(offsetof(cVideoBroadcastChannel, mStream) == 0x88);
static_assert(offsetof(cVideoBroadcastChannel, mReceivers) == 0x8c);
static_assert(offsetof(cVideoBroadcastChannel, mDontRestart) == 0x94);

// The RVA hooks' entry points (src/hook/tables/VideoBroadcast.cpp).
struct cVideoBroadcastChannelAdapters {
    using Self = cVideoBroadcastChannel;
    static Self *__fastcall Construct(Self *memory, void *);                          // 0x3bc860
    static void __fastcall Destruct(Self *self, void *);                              // 0x3bc9c0
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);   // 0x3bcb10
    static bool __fastcall AddReceiver(Self *self, void *, uint32_t id);              // 0x3bcb40
    static bool __fastcall PickNextKey(Self *self, void *, cGZPersistResourceKey *out);      // 0x3bcd60
    static bool __fastcall CreateTexture(Self *self, void *, const char *name, cIGZVideoDecoder *decoder); // 0x3bcfa0
    static void __fastcall ReleaseTexture(Self *self, void *);                        // 0x3bd1a0
    static bool __fastcall SoundOfFirstReceiver(Self *self, void *, void **out); // 0x3bd200
    static bool __fastcall OpenStream(Self *self, void *, const cGZPersistResourceKey *key, void **out); // 0x3bd2b0
    static bool __fastcall HasReceiver(Self *self, void *, uint32_t id);              // 0x3bd5d0
    static bool __fastcall Prepare(Self *self, void *);                               // 0x3bd610
    static void __fastcall BuildLists(Self *self, void *);                            // 0x3bd720
    static bool __fastcall IsPlaying(Self *self, void *);                             // 0x3bd8d0
    static void __fastcall RemoveKey(Self *self, void *, const cGZPersistResourceKey *key);  // 0x3bd920
    static bool __fastcall RemoveReceiver(Self *self, void *, uint32_t id);           // 0x3bd9d0
    static bool __fastcall Start(Self *self, void *);                                 // 0x3bdad0
    static void __fastcall SetSequential(Self *self, void *, uint32_t playOnce);      // 0x3bdbf0
    static void __fastcall SetName(Self *self, void *, const cIGZString *name);       // 0x3bdc00
    static void __fastcall ApplyEmitter(Self *self, void *);                          // 0x3bdc10
    static bool __fastcall Close(Self *self, void *);                                 // 0x3bdc90
    static bool __fastcall Open(Self *self, void *);                                  // 0x3bdcc0
    static bool __fastcall Stop(Self *self, void *);                                  // 0x3bdf70
    static void __fastcall StopReceivers(Self *self, void *);                         // 0x3be060
    static void __fastcall Advance(Self *self, void *);                               // 0x3be0f0
};

} // namespace nTSSG
