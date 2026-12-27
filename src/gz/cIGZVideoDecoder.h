#pragma once
// The framework's movie decoder interface (RTTI cIGZVideoDecoder, iid 0x0c362f5f): what the loading screen's movie player
// (0x5c089b, 0x5c0d83) and a television channel (sg/cVideoBroadcastChannel.h) play a file with. RVAs 1.18.0.187.
//
// 18 slots. Signatures from the two original implementers, cGZMadCowPlayer (vtable 0xe9d8d4) and cGZVideoDecoderDshow
// (0xe9da04): stack arguments from each body's `ret N`, results from what it leaves in al. Names are ours.
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cIGZBuffer;
class cIGZFile;
class cIGZSnd;

class cIGZVideoDecoder : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x0c362f5f;
    static constexpr uint32_t kMadCowClass = 0x8c361fd8;
    static constexpr uint32_t kDirectShowClass = 0x4c574d00;
    static constexpr uint32_t kMadCowWindowClass = 0x8c466cf9;
    static constexpr uint32_t kDirectShowWindowClass = 0x6c574f25;

    virtual bool Init() = 0;     // 3
    virtual bool Shutdown() = 0; // 4
    // 5: adds a file to those to play (both callers pass mode 2). No result: 0xc5cad0 and 0xc5f120 leave the file's
    // Release in eax.
    virtual void Open(cIGZFile *file, uint32_t mode) = 0;
    virtual bool SetSound(cIGZSnd *sound) = 0; // 6: the sound the decoder plays into
    virtual bool Play() = 0;                   // 7
    virtual bool Stop() = 0;                   // 8
    virtual bool IsPlaying() = 0;              // 9: false once the movie is over
    // 10: both store the byte (MadCow +0xf8, DirectShow +0xbc). MadCow's IsPlaying 0xc5c6d0 asks the sound instead of the
    // frame count when it is set, and its Play 0xc5cfb0 clears it when the framework gives no 0x23cecba0 service: the
    // decoder plays its sound or not (tentative).
    virtual void SetSoundEnabled(bool enabled) = 0;
    // 11: the size frames are drawn at. MadCow's +0xdc/+0xe0, read by its frame buffer set-up 0xc5beb0; the window
    // variants' SetArea (0xc5a2f0, 0xc5a330) gives the window's width and height.
    virtual void SetDisplaySize(uint32_t width, uint32_t height) = 0;
    virtual bool GetSize(uint32_t *width, uint32_t *height) = 0; // 12: the movie's frame size
    // 13: DirectShow (0xc5f330) keeps 1000 / rate, a frame's milliseconds (0 for rate 0); MadCow takes no notice.
    virtual bool SetFrameRate(uint32_t framesPerSecond) = 0;
    virtual bool GetFrame(cIGZBuffer **frame) = 0; // 14: the current frame, counted; false, `frame` untouched, when over
    virtual bool DrawFrame(cIGZBuffer *target) = 0; // 15: draws the current frame into `target`
    virtual ~cIGZVideoDecoder() = default;          // 16: the deleting destructor (ret 4)
    // MadCow (0xc5cc70, ret 0xc) keeps the three words in a heap ordered by the first, which only its Stop (0xc5d1c0)
    // empties; DirectShow's is an empty `ret 0xc` (0x377e0). Nothing calls it.
    virtual void UnidentifiedSlot17(uint32_t order, uint32_t b, uint32_t c) = 0; // 17
};
