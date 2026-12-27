#pragma once
// The GZ sound object's interfaces: cIGZSnd (iid 0x206077d2, 37 slots), the data-source holder (0x09d002d2) and the
// elapsed-time face (0xec3a1141). Implemented by the EA sound object cGZSndEa (gz/cGZSndEa.h, vtable 0xe800e4), HIT's
// channels, control groups and track player (cHitChannel, cHitControlGroup, cHitTrackPlayer) and the video-broadcast proxy
// (sg/cVideoBroadcastSoundEmitterProxy.h). The names say what cGZSndEa's bodies do; the RVAs are its.
//
// No virtual destructor: the implementers put their deleting destructor after slot 36 (cGZSndEa's and the proxy's slot 37).
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cIGZString;

class cIGZSnd : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x206077d2;

    // Volumes and pans go from 0 to 0x400 (pan 0x200 is the centre), pitches are sample rates in Hz.
    //
    // UNKNOWN: slots 5, 10, 11, 29 and 30 do nothing that names them in cGZSndEa (cHitChannel's 5 starts it): cGZSndEa's
    // 5 answers false, 11 answers 0, 29 and 30 answer true, and 10 is a second Stop. The other UnidentifiedSlot<N> are known
    // from cGZSndEa and only not renamed yet: 26 gets the pitch, 28 the sample rate of the data, 31 / 32 get and set the
    // priority (cHitTrackPlayer's use), 33 / 34 copy the name in and out, 35 / 36 take a file by its name as data source.
    virtual bool Init() = 0;                                              // 3 (0xb142c5)
    virtual bool Shutdown() = 0;                                          // 4 (0xb14a8d: stops, unloads, lets go)
    virtual bool UnidentifiedSlot5(uint32_t a, uint32_t b, uint32_t c, uint32_t d) = 0; // 5
    // 6 (0xb145c4). When the sound plays already: mode 0 and 2 leave it alone, 1 starts it again, any other one plays on.
    virtual bool Play(uint32_t volume, uint32_t looping, uint32_t mode) = 0;
    virtual bool IsPlaying() = 0;                                         // 7 (0xb14392)
    virtual bool Stop() = 0;                                              // 8 (0xb14b10)
    virtual bool Finish() = 0;                                            // 9 (0xb143d2: stops and tells the completion function)
    virtual bool UnidentifiedSlot10() = 0;                                // 10 (folded 0x15e580)
    virtual uint32_t UnidentifiedSlot11() = 0;                            // 11
    virtual uint32_t GetId() = 0;                                         // 12 (the sound system finds sounds by it)
    virtual void SetId(uint32_t id) = 0;                                  // 13
    virtual bool Load() = 0;                                              // 14 (0xb1445e: from the data source)
    virtual bool Unload() = 0;                                            // 15 (0xb14b32)
    virtual bool IsLoaded() = 0;                                          // 16
    virtual bool Pause(uint32_t unused) = 0;                              // 17 (0xb14580)
    virtual bool Resume() = 0;                                            // 18 (0xb14b90)
    virtual bool IsPaused() = 0;                                          // 19
    virtual uint32_t GetVolume() = 0;                                     // 20 (0xb14284)
    virtual bool SetVolume(uint32_t volume) = 0;                          // 21 (0xb14a5f)
    // 22 (0xb14169): `to` -1 fades to silence and stops there.
    virtual bool FadeTo(uint32_t from, uint32_t to, uint32_t ms, uint32_t unused) = 0;
    virtual bool IsFading() = 0;                                          // 23 (0xb14337)
    virtual uint32_t GetPan() = 0;                                        // 24
    virtual bool SetPan(uint32_t pan) = 0;                                // 25 (0xb148ca)
    virtual uint32_t UnidentifiedSlot26() = 0;                            // 26
    virtual bool SetPitch(uint32_t pitch) = 0;                            // 27 (0xb14888)
    virtual uint32_t UnidentifiedSlot28() = 0;                            // 28
    virtual bool UnidentifiedSlot29(uint32_t a, uint32_t b) = 0;          // 29
    virtual bool UnidentifiedSlot30(uint32_t a, uint32_t b) = 0;          // 30
    virtual uint32_t UnidentifiedSlot31() = 0;                            // 31
    virtual void UnidentifiedSlot32(uint32_t priority) = 0;               // 32
    virtual bool UnidentifiedSlot33(uint32_t name) = 0;                   // 33 (0xb148b6: a cIGZString's address)
    virtual bool UnidentifiedSlot34(int32_t *out) = 0;                    // 34 (0xb14266: a cIGZString)
    virtual bool UnidentifiedSlot35(const char *name, uint32_t unused, uint32_t kind) = 0; // 35 (0xb14a16)
    virtual bool UnidentifiedSlot36(cIGZString *file, uint32_t kind) = 0; // 36 (0xb148f8)
};

// The sound's data source (iid 0x09d002d2): slot 3 sets it (counted), slot 4 answers it (not counted). The source is a
// gzsnd::cIGZSndDataSource (gz/cIGZSndFaces.h). Kind 1 streams it while it plays, 2 loads it whole unless it is long.
class cIGZSndDataSourceHolder : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x09d002d2;
    virtual bool SetDataSource(cIGZUnknown *source, uint32_t kind) = 0; // 3
    virtual cIGZUnknown *GetDataSource() = 0;                             // 4
};

// The playing position (iid 0xec3a1141): slot 3 writes it through `elapsed`.
class cIGZSndGetElapsedTime : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xec3a1141;
    virtual bool GetElapsedTime(uint32_t *elapsed) = 0; // 3
};
