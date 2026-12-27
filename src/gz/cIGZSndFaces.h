#pragma once
// The GZ sound interfaces a HIT track player implements or calls besides cIGZSnd (lane 261223c). Names and slot orders are
// the image's RTTI and vtables (cHitTrackPlayer 0xe823bc..0xe82510, cGZSndPropertyCache 0xe81238); slot names are
// tentative, from what the bodies do. No virtual destructors: the implementers' tables have none on these faces.
//
// namespace gzsnd holds the three interfaces src/audio/cTSAudioSoundInstance.h already declares under the global name with
// only the slots that class calls: an implementer needs every slot, and one name must not have two definitions.
#include "gz/cIGZAny.h"
#include "gz/cIGZUnknown.h"
#include "rz/GameAllocator.h" // GZServiceAllocator

#include <cstdint>
#include <functional>
#include <set>

class cIGZSnd;                         // gz/cIGZSnd.h
class cIGZSndCompletionFunctionObject; // audio/cTSAudioSoundManager.h
class cIGZPersistDBSerialRecord;       // gz/cIGZPersistDBSerialRecord.h
class cIGZString;

// A sound's registers: 32-bit values by id. An id up to 0xff is a HIT register number (gz/HitRegisters.h), any other one a
// property id. `quiet` leaves the owner's reaction to the change out.
class cIGZSndRegisterSet : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xfd584467;
    virtual bool SetRegister(uint32_t id, uint32_t value, bool quiet) = 0;    // 3
    virtual uint32_t GetRegister(uint32_t id) = 0;                            // 4: 0 when not set
    virtual void NotifyRegisterChanged(uint32_t id, bool quiet) = 0;          // 5
    virtual bool HasRegister(uint32_t id) = 0;                                // 6
    virtual bool SetRegisterFloat(uint32_t id, float value, bool quiet) = 0;  // 7
    virtual float GetRegisterFloat(uint32_t id) = 0;                          // 8
};

// Told when the view changed: the sound recomputes what depends on the listener.
class cIGZSndViewUpdateTarget : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xaa11a64f;
    virtual bool UpdateForView() = 0; // 3
};

// The objects a sound comes from, by id.
class cIGZSndMultipleSources : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xdd583e2d;
    using SourceIdSet = std::set<uint32_t, std::less<uint32_t>, GZServiceAllocator<uint32_t>>;
    virtual SourceIdSet GetSources() = 0;       // 3 (by value: hidden return pointer, ret 4)
    virtual bool AddSource(uint32_t id) = 0;    // 4
    virtual bool RemoveSource(uint32_t id) = 0; // 5
    virtual bool ClearSources() = 0;            // 6
    virtual bool UpdateSources() = 0;           // 7
};

// The sound's extent (cGZSndEa3d, 0xe80418): three sizes. The sound instance gives two equal radii and the same scaled by the
// sound manager's 0x21b59c.
class cIGZSndEa3d : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x6b0446eb;
    virtual void UpdateForListener() = 0;                                   // 3: works out what depends on the listener
    virtual void SetExtent(float width, float height, float scaled) = 0;    // 4
    virtual void GetExtent(float *width, float *height, float *scaled) = 0; // 5
    virtual void SetUniformExtent(float extent) = 0;                        // 6: all three
    virtual void GetExtentLength(float *length) = 0;                        // 7: of the three as a vector
};

// A filter of the game's own in the path of a playing sound. Nothing in the image implements it or adds one: what there
// is to know comes from cGZSndEa's calls (0xb162aa, 0xb166bc, 0xb16740).
//
// The streams the filter reads its input from and writes its output to are the voice's node (isnd::MixNode) and, for the
// output, where the samples go.
class cIGZSndEaFilterInputStream {
public:
    // UNKNOWN: cGZSndEaFilterInputStream's body is the folded 0x6c6a0 (`return 0`, two argument words) and nothing calls it.
    virtual uint32_t UnidentifiedSlot0(uint32_t a, uint32_t b) = 0;
    virtual ~cIGZSndEaFilterInputStream() = default;
};
class cIGZSndEaFilterOutputStream {
public:
    // UNKNOWN: cGZSndEaFilterOutputStream's body is the folded 0x6c6a0 too, and nothing calls it.
    virtual uint32_t UnidentifiedSlot0(uint32_t a, uint32_t b) = 0;
    virtual ~cIGZSndEaFilterOutputStream() = default;
};
class cIGZSndEaFilter : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x0b79c113;
    // `state` is one word of the filter's own for each channel, null before OpenChannel.
    virtual void OpenChannel(void **state) = 0;  // 3
    virtual void CloseChannel(void **state) = 0; // 4
    virtual int Process(void **state, cIGZSndEaFilterOutputStream *out, cIGZSndEaFilterInputStream *in, int frames) = 0; // 5
};

// The sound's effect sends (cGZSndEa, 0xe801d4: 12 slots).
class cIGZSndEaEffects : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x4b79c1a9;
    virtual bool SetDryLevel(float level) = 0;     // 3
    virtual bool SetWetLevel(float level) = 0;     // 4
    virtual bool SetLowPass(uint32_t cutoff) = 0;  // 5: 0xffff lets everything through
    virtual bool SetHighPass(uint32_t cutoff) = 0; // 6: 0 lets everything through
    // The playback rate: cGZSndEa keeps the value and gives the sound library 4096 divided by it, held to 0x800..0x2000
    // (0xb16533, 0xb16657).
    virtual bool UnidentifiedSlot7(float value) = 0; // 7
    // Filters, by their place in the voice's path; the mixer's own places (kDecoderOrder and the like) are refused.
    virtual bool AddFilterOfClass(uint32_t classId, uint32_t order) = 0;          // 8
    virtual bool AddFilter(cIGZUnknown *filter, uint32_t order) = 0;              // 9: one at each place
    virtual bool RemoveFilter(uint32_t order) = 0;                                // 10
    virtual bool GetFilter(uint32_t order, uint32_t iid, void **out) = 0;         // 11
};

// The streamed sound's settings (cGZSndEa, 0xe8021c: 5 slots).
class cIGZSndStreamed : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x0c60e969;
    // The size (3) and the number (4) of the stream's buffers, which cGZSndEa keeps (0x1cdbb8, 0xb147e2) for when it
    // opens the stream. cTSAudioSoundInstance::Play (0x230282) gives both from the definition: 0xcef267ba and, as a
    // float, 0x8edd153b.
    virtual void UnidentifiedSlot3(uint32_t value) = 0; // 3
    virtual void UnidentifiedSlot4(float value) = 0;    // 4
};

// The sound engine's property cache (iid 0x5d4c6b90): global values by key, and values by object. cGZSndPropertyCache
// (audio/cGZSndPropertyCache.h) is the one implementer. The "Value" slots tell the sound system's event handlers.
class cIGZSndPropertyCache : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x5d4c6b90;
    virtual bool AddObject(uint32_t object) = 0;                                             // 3 (0xb26df3)
    virtual bool RemoveObject(uint32_t object) = 0;                                          // 4 (0xb27068)
    virtual bool HasObject(uint32_t object) = 0;                                             // 5 (0xb26f05)
    virtual bool SetObjectValue(uint32_t object, uint32_t key, uint32_t value) = 0;          // 6 (0xb271a1)
    virtual bool SetObjectProperty(uint32_t object, uint32_t key, cIGZAny *value) = 0;       // 7 (0xb2713f)
    virtual bool GetObjectProperty(uint32_t object, uint32_t key, cIGZAny *out) = 0;         // 8 (0xb26e92)
    virtual bool HasObjectProperty(uint32_t object, uint32_t key) = 0;                       // 9 (0xb26f33)
    virtual bool RemoveObjectValue(uint32_t object, uint32_t key) = 0;                       // 10 (0xb270b6)
    virtual bool SetGlobalValue(uint32_t key, uint32_t value) = 0;                           // 11 (0xb2711d)
    virtual bool SetGlobalProperty(uint32_t key, cIGZAny *value) = 0;                        // 12 (0xb270e9)
    virtual bool GetGlobalValue(uint32_t key, cIGZAny *out) = 0;                             // 13 (0xb26e7d)
    virtual bool HasGlobalProperty(uint32_t key) = 0;                                        // 14 (0xb26ef4)
    virtual bool RemoveGlobalValue(uint32_t key) = 0;                                        // 15 (0xb2703c)
};

namespace gzsnd {

// A sound's place (iid 0x306077d2). Slots 6 / 7 get and set the velocity, 8 / 9 the position and the velocity at once,
// 10 does nothing, and 15 / 16 set and tell whether the place is relative to the listener's head (cHitChannel's bodies,
// by the HIT registers they use). The track player answers each with a folded constant body.
class cIGZSnd3D : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x306077d2;
    virtual cIGZSnd *AsSnd() = 0;                                                                 // 3
    virtual void GetPosition(float *x, float *y, float *z) = 0;                                           // 4
    virtual bool SetPosition(float x, float y, float z) = 0;                                              // 5
    virtual void UnidentifiedSlot6(float *a, float *b, float *c) = 0;                                     // 6
    virtual bool UnidentifiedSlot7(float a, float b, float c) = 0;                                        // 7
    virtual void UnidentifiedSlot8(float *a, float *b, float *c, float *d, float *e, float *f) = 0;       // 8
    virtual bool UnidentifiedSlot9(float a, float b, float c, float d, float e, float f) = 0;             // 9
    virtual void UnidentifiedSlot10(float *a) = 0;                                                        // 10
    virtual void GetMinDistance(float *distance) = 0;                                                     // 11
    virtual bool SetMinDistance(float distance) = 0;                                                      // 12
    virtual void GetMaxDistance(float *distance) = 0;                                                     // 13
    virtual bool SetMaxDistance(float distance) = 0;                                                      // 14
    virtual bool UnidentifiedSlot15(uint32_t a) = 0;                                                      // 15
    virtual bool UnidentifiedSlot16() = 0;                                                                // 16
};

// Tells a function object when the sound is done (iid 0xe9d00a9a).
class cIGZSndCompletionNotification : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xe9d00a9a;
    virtual bool SetCompletionFunction(cIGZSndCompletionFunctionObject *function) = 0; // 3: counted
    virtual bool ClearCompletionFunction() = 0;                                        // 4
    // 5: cHitTrackPlayer and cGZSndEa both answer the folded 0x6c6b0 (0); nothing calls it.
    virtual uint32_t UnidentifiedSlot5() = 0;
};

// The data a sound plays (iid 0x3afd825f), read from a stream. The format is laid out as a WAVEFORMATEX.
struct SndDataFormat {
    uint16_t mFormatTag;
    uint16_t mChannels;
    uint32_t mSamplesPerSecond;
    uint32_t mBytesPerSecond;
    uint16_t mBlockAlign;
    uint16_t mBitsPerSample;
    uint32_t mExtraSize; // WAVEFORMATEX's cbSize and the padding after it
};
static_assert(sizeof(SndDataFormat) == 0x14);

class cIGZSndDataSource : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x3afd825f;
    virtual void SetStream(cIGZPersistDBSerialRecord *stream) = 0; // 3: counted; null lets it go
    // Only the sources that read files (cGZWave, cWaveXA, cHitMp3DecoderDataSource) have a name; the others answer false.
    virtual bool SetFileName(const char *name) = 0; // 4
    virtual bool GetFileName(cIGZString *out) = 0;  // 5
    virtual bool Open() = 0;                        // 6: reads the headers
    virtual bool Close() = 0;                       // 7: closes the stream and lets it go
    virtual bool IsOpen() = 0;                      // 8
    virtual uint32_t GetDataSize() = 0;             // 9: bytes of samples
    virtual uint32_t Read(void *out, uint32_t size) = 0; // 10: the bytes read
    virtual bool Rewind() = 0;                      // 11
    virtual const SndDataFormat *GetFormat() = 0;   // 12
    virtual bool IsSupported() = 0;                 // 13: whether the stream has this source's format
    virtual bool SetSupported(bool supported) = 0;  // 14
    virtual uint32_t GetPosition() = 0;             // 15: in the samples, in bytes
    virtual bool SetPosition(uint32_t position) = 0; // 16
};

} // namespace gzsnd
