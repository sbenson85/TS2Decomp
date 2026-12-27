#pragma once
// nTSSG::cVideoBroadcastReceiver (lane 261124a, the VB cluster's second half): one TV set or radio tuned to a broadcast
// channel. The channel (cVideoBroadcastChannel::AddReceiver 0x3bcb40) makes one per receiver id it is given, keeps it
// counted in its map at +0x8c, and drives it: CreateRenderer when it is added, then Start (the channel's stream given
// through SetStream) when the channel plays, Stop and ReleaseObjects when it stops or the receiver is taken off.
//
// Start opens the stream's sound: an audio event (the framework's class 0xcbc79579) with the stream's parameters and the
// "tvVolume" setting is handed to the sound manager (service 0xcba95d2d, slot 22), the instance being the receiver
// itself (+0x10 = this); then the sound renderer (service 0x23cecba0, kept at +0xc) is told to attach the stream
// (event 0xd963193) and to play the instance on the object (event 0x6bb5418a). Both Start and Stop then write the TV
// object's owner word 11 (the object table's object of the receiver id, when it has 12 or more owner words).
//
// RTTI .?AVcVideoBroadcastReceiver@nTSSG@@ (bases cRZUnknown, cIGZUnknown), 0x24 bytes (new 0x24 in 0x3bcb40). Its
// vtable 0xdc22a4 is cRZUnknown's six slots with slot 3, the deleting destructor 0x4042f0, its own. Every other member
// is non-virtual, called directly by the channel.
#include "gz/cGZSndSys.h"
#include "gz/cIGZUnknown.h"
#include "rz/RZUnknownBase.h"
#include "ts/CountedRef.h" // fx::CountedRef (the game's cRZAutoRefCount, inlined; noexcept, as cRZUnknown's destructor)

#include <cstddef>
#include <cstdint>

class cITSAudioSoundManager;

namespace nTSSG {

struct AudioStreamFormat {
    uint32_t mUnidentified00; // +0x00 (not read by cVideoBroadcastReceiver)
    uint32_t mFormat;         // +0x04
};

// Audio stream face (iid 0x3afd825f) handed to cVideoBroadcastReceiver::SetStream.
class cIBroadcastAudioStream : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x3afd825f;

    // UNKNOWN: slots 3-11 of iid 0x3afd825f are not called by cVideoBroadcastReceiver; decoder classes 0x6d4df5bf / 0x3cec2b47 not yet decompiled.
    virtual void UnidentifiedSlot3() = 0;  // 3
    virtual void UnidentifiedSlot4() = 0;  // 4
    virtual void UnidentifiedSlot5() = 0;  // 5
    virtual void UnidentifiedSlot6() = 0;  // 6
    virtual void UnidentifiedSlot7() = 0;  // 7
    virtual void UnidentifiedSlot8() = 0;  // 8
    virtual void UnidentifiedSlot9() = 0;  // 9
    virtual void UnidentifiedSlot10() = 0; // 10
    virtual void UnidentifiedSlot11() = 0; // 11
    virtual const AudioStreamFormat *GetFormat() = 0; // 12
};

// cTSObject slot 16 view (0x53d6b0): writes an owner word when index < owner word count.
class cITSOwnerWordTarget : public cIGZUnknown {
public:
    // UNKNOWN: slots 3-15 of cTSObject are not called by cVideoBroadcastReceiver (slot 16 is 0x53d6b0).
    virtual void UnidentifiedSlot3() = 0;
    virtual void UnidentifiedSlot4() = 0;
    virtual void UnidentifiedSlot5() = 0;
    virtual void UnidentifiedSlot6() = 0;
    virtual void UnidentifiedSlot7() = 0;
    virtual void UnidentifiedSlot8() = 0;
    virtual void UnidentifiedSlot9() = 0;
    virtual void UnidentifiedSlot10() = 0;
    virtual void UnidentifiedSlot11() = 0;
    virtual void UnidentifiedSlot12() = 0;
    virtual void UnidentifiedSlot13() = 0;
    virtual void UnidentifiedSlot14() = 0;
    virtual void UnidentifiedSlot15() = 0;
    virtual void SetOwnerWord(uint32_t index, uint32_t value) = 0; // 16
};

class cVideoBroadcastReceiver : public rz::cRZUnknown {
public:
    static constexpr uint32_t kSize = 0x24;
    static constexpr uint32_t kVTable = 0xdc22a4;        // the image's table (the tests relate ours to it)
    static constexpr uint32_t kRendererId = 0x23cecba0;  // the sound renderer service (+0xc)
    static constexpr uint32_t kRendererIid = 0x106077d2;
    static constexpr uint32_t kSoundManagerId = 0xcba95d2d;
    static constexpr uint32_t kSettingsId = 0x0ac1887e;  // the settings property set ("tvVolume")
    static constexpr uint32_t kSettingsIid = 0x4bb0d269;
    static constexpr uint32_t kEventClass = 0xcbc79579;  // the framework's audio event class
    static constexpr uint32_t kAttachStreamEvent = 0xd963193;
    static constexpr uint32_t kPlayEvent = 0x6bb5418a;
    static constexpr uint32_t kStopEvent = 0x6a451908;
    static constexpr uint32_t kOwnerWord = 11;           // the TV object's owner word Start and Stop write

    // 0x404210 (ret 0x14): count 0 (cRZUnknown), no stream or renderer, not playing; the receiver id, the owner word's
    // value, the sound manager's channel argument and the two flags as given (the channel's AddReceiver passes its own
    // +0x68, +0x2c, byte +0x31 and byte +0x94).
    cVideoBroadcastReceiver(uint32_t objectId, uint32_t ownerValue, uint32_t soundChannel, uint8_t useOwnerValue,
                            uint8_t stopToMinusOne);
    // 0x404280: the renderer released, then the stream (members in reverse). Slot 3, 0x4042f0: the deleting destructor
    // (sized delete 0x24 with flag 1).
    ~cVideoBroadcastReceiver() override;
    cVideoBroadcastReceiver(const cVideoBroadcastReceiver &) = delete;
    cVideoBroadcastReceiver &operator=(const cVideoBroadcastReceiver &) = delete;

    // 0x404310: the renderer service (0x23cecba0, iid 0x106077d2) from the framework's GetSystemService, kept at +0xc
    // (counted when new, the old one released; null when there is no framework or service); true.
    bool CreateRenderer();
    // The image's folded 0x4043a0 (shared_vf_4043a0, inlined here: never hooked): the stream kept at +8, counted.
    void SetStream(cIGZUnknown *stream) { mStream.Assign(stream); }
    // 0x4043d0: the renderer, then the stream, each nulled and then released; true.
    bool ReleaseObjects();
    // 0x404400 (1143 B): with a renderer and the sound manager, the stream's sound opened (false without a stream, when
    // the manager refuses it or the renderer refuses an event; a refused event first stops the instance through the
    // manager's slot 27); then (also without a renderer or manager, or without an event object) the owner word set to
    // the given value (useOwnerValue) or 1, and true.
    bool Start();
    // 0x404880: when playing (with a renderer and the sound manager), the renderer told to stop the instance (event
    // 0x6a451908) and the instance cleared; then the owner word set to -1 (stopToMinusOne) or 2; true.
    bool Stop();

    // +0x00 cRZUnknown (vtable, count at +4)
    fx::CountedRef<cIGZUnknown> mStream;    // +0x08 the channel's stream (its 0x3afd825f face): slot 12 its format
    fx::CountedRef<cIGZUnknown> mRenderer;  // +0x0c the sound renderer (slot 8 dispatches an event)
    uint32_t mInstance = 0;                 // +0x10 the sound instance: this receiver while playing, else 0
    uint32_t mObjectId;                     // +0x14 the receiver id (the object table's id of the TV object)
    uint32_t mOwnerValue;                   // +0x18 Start's owner word value (its low 16 bits)
    uint32_t mSoundChannel;                 // +0x1c the sound manager's first argument
    uint8_t mUseOwnerValue;                 // +0x20 the byte as given (the channel's bool)
    uint8_t mStopToMinusOne;                // +0x21 the byte as given
    uint8_t mPadding22[2];

private:
    // Start's and Stop's shared tail: the object of mObjectId (the globals' object table, slot 29), counted while used;
    // when its owner word count (slot 21) is 12 or more, owner word 11 set (slot 16) to `value`.
    void SetObjectOwnerWord(uint32_t value);
    // Start's sound: false when it fails as described there; true when it plays or no event object was given.
    bool OpenSound(cITSAudioSoundManager *soundManager);
};
static_assert(sizeof(cVideoBroadcastReceiver) == cVideoBroadcastReceiver::kSize, "new 0x24 in 0x3bcb40");
static_assert(offsetof(cVideoBroadcastReceiver, mStream) == 0x08);
static_assert(offsetof(cVideoBroadcastReceiver, mRenderer) == 0x0c);
static_assert(offsetof(cVideoBroadcastReceiver, mInstance) == 0x10);
static_assert(offsetof(cVideoBroadcastReceiver, mObjectId) == 0x14);
static_assert(offsetof(cVideoBroadcastReceiver, mUseOwnerValue) == 0x20);
static_assert(offsetof(cVideoBroadcastReceiver, mStopToMinusOne) == 0x21);

// The RVA hooks' entry points (src/hook/tables/VideoBroadcast.cpp).
struct cVideoBroadcastReceiverAdapters {
    using Self = cVideoBroadcastReceiver;
    static Self *__fastcall Construct(Self *memory, void *, uint32_t objectId, uint32_t ownerValue, uint32_t soundChannel,
                                      uint32_t useOwnerValue, uint32_t stopToMinusOne); // 0x404210
    static void __fastcall Destruct(Self *self, void *);                                // 0x404280
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);     // 0x4042f0
    static bool __fastcall CreateRenderer(Self *self, void *);                          // 0x404310
    static bool __fastcall ReleaseObjects(Self *self, void *);                          // 0x4043d0
    static bool __fastcall Start(Self *self, void *);                                   // 0x404400
    static bool __fastcall Stop(Self *self, void *);                                    // 0x404880
};

} // namespace nTSSG
