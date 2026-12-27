#pragma once
// cGZSpeexCodec (lane 261226zu): speech compressed with Speex, both ways (class 0x6d4df5bf). As cIGZSpeexCodec it encodes and
// decodes between streams and 16-bit samples; as a data source it plays a sound out of the resource database
// (cGZSndSegmentDataSourceCreator). 0xa0 bytes, /O1, vtables 0xe80520 and 0xe80568. RVAs 1.18.0.187.
//
// Only the constructor and the destructor name the vtables, and only the factory calls the constructor. No code of the game
// asks for cIGZSpeexCodec (iid 0x4d4df5aa) but the class itself: its slot names are tentative, from what the bodies do.
//
// A stream has 15 bytes in front: "SPX1", a version byte (1), the size of the samples in bytes (32 bits), the mode (32 bits) and
// the samples in a frame (16 bits). Then come the frames, each one behind a byte with its size.
//
// The codec is Speex 1.0.3 (https://www.speex.org), the version the game links; CMakeLists.txt has it as ts2speex:
//
//   Copyright (C) 2002 Jean-Marc Valin
//
//   Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following
//   conditions are met:
//   - Redistributions of source code must retain the above copyright notice, this list of conditions and the following
//     disclaimer.
//   - Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following
//     disclaimer in the documentation and/or other materials provided with the distribution.
//   - Neither the name of the Xiph.org Foundation nor the names of its contributors may be used to endorse or promote products
//     derived from this software without specific prior written permission.
//
//   THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS ``AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES,
//   INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
//   DISCLAIMED. IN NO EVENT SHALL THE FOUNDATION OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
//   EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF
//   USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
//   LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED
//   OF THE POSSIBILITY OF SUCH DAMAGE.
#include "gz/cIGZIStream.h"
#include "gz/cIGZOStream.h"
#include "gz/cIGZPersistDBSerialRecord.h"
#include "gz/cIGZSndFaces.h"
#include "gz/cRZAutoRefCount.h"

#include <cstdint>
#include <vector>

struct SpeexBits; // speex_bits.h
struct SpeexMode; // speex.h

// One sound at a time. An encoder and a decoder may both be there, and end in any order, but they share the size of a frame and
// the count of its samples (+0x78, +0x74): once a decoder is started after an encoder, don't encode until StartEncoding again,
// and between the first and the last sample of one's frame the other can't be used.
class cIGZSpeexCodec : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x4d4df5aa;
    // The sampling rate: 8, 16 and 32 kHz. The library's order (SpeexMode::modeID).
    enum Mode : int32_t { kNarrowband, kWideband, kUltraWideband };

    virtual bool Init() = 0;     // 3
    virtual bool Shutdown() = 0; // 4
    // Writes the header for `dataSize` bytes of samples. Any other mode leaves the one there was.
    virtual bool StartEncoding(cIGZOStream *out, int32_t mode, uint32_t dataSize) = 0; // 5
    // Fills up the last frame with silence and writes it.
    virtual bool StopEncoding(cIGZOStream *out) = 0;                                          // 6
    virtual bool Encode(cIGZOStream *out, const int16_t *samples, uint32_t count) = 0;        // 7
    virtual bool StartDecoding(cIGZIStream *in) = 0;                                          // 8: reads the header
    virtual bool StopDecoding() = 0;                                                          // 9
    // Decodes `*count` samples and answers there how many it got; false when the stream had fewer.
    virtual bool Decode(cIGZIStream *in, int16_t *samples, uint32_t *count) = 0;              // 10
    virtual uint32_t GetSamplesSize() = 0; // 11: in bytes, from the header
    // The encoder's settings, by the library's request numbers (SPEEX_SET_QUALITY and the others), which also decide whether
    // the value is a whole number. Slots 12 and 13 have one body, and 14 and 15 another: that they are for whole numbers and
    // fractions, and in this order, is a guess. MSVC gives a pair of overloads its slots from the last one to the first.
    virtual bool SetEncoderOption(int32_t request, float value) = 0;    // 13
    virtual bool SetEncoderOption(int32_t request, int32_t value) = 0;  // 12
    virtual bool GetEncoderOption(int32_t request, float *value) = 0;   // 15
    virtual bool GetEncoderOption(int32_t request, int32_t *value) = 0; // 14
};

class cGZSpeexCodec : public cIGZSpeexCodec, public gzsnd::cIGZSndDataSource {
public:
    static constexpr uint32_t kVTable = 0xe80520, kDataSourceVTable = 0xe80568; // the game's

    cGZSpeexCodec(); // 0xb16899
    cGZSpeexCodec(const cGZSpeexCodec &) = delete;
    cGZSpeexCodec &operator=(const cGZSpeexCodec &) = delete;

    static cGZSpeexCodec *__cdecl Create(); // 0xb1681a: the class's COM factory

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0xb16d02 (+4: 0xb16d42); 1 is the data source
    uint32_t AddRef() override { return ++mRefCount; }       // slot 1, folded 0x145260 (+4: 0x1448e9)
    uint32_t Release() override;                             // slot 2, 0xb16f22 (+4: 0xb16f37)

    bool Init() override { return true; }     // slot 3, folded 0x144910
    bool Shutdown() override { return true; } // slot 4, folded 0x144910
    bool StartEncoding(cIGZOStream *out, int32_t mode, uint32_t dataSize) override; // slot 5, 0xb16a69
    bool StopEncoding(cIGZOStream *out) override;                                   // slot 6, 0xb16af9
    bool Encode(cIGZOStream *out, const int16_t *samples, uint32_t count) override; // slot 7, 0xb16f80
    bool StartDecoding(cIGZIStream *in) override;                                   // slot 8, 0xb169e5
    bool StopDecoding() override;                                                   // slot 9, 0xb16a3b
    bool Decode(cIGZIStream *in, int16_t *samples, uint32_t *count) override;       // slot 10, 0xb16d4a
    uint32_t GetSamplesSize() override { return mSamplesSize; }                     // slot 11, folded 0x1dff70
    bool SetEncoderOption(int32_t request, float value) override;    // slot 13, 0xb16f55
    bool SetEncoderOption(int32_t request, int32_t value) override;  // slot 12, 0xb16f55
    bool GetEncoderOption(int32_t request, float *value) override;   // slot 15, 0xb16be2
    bool GetEncoderOption(int32_t request, int32_t *value) override; // slot 14, 0xb16be2
    virtual ~cGZSpeexCodec();                                        // slot 16, 0xb16965 (0xb16921)

    // cIGZSndDataSource
    void SetStream(cIGZPersistDBSerialRecord *stream) override { mRecord = stream; } // slot 3, 0xb16f78
    bool SetFileName(const char *) override { return false; }                        // slot 4, folded 0x18a7a0
    bool GetFileName(cIGZString *) override { return false; }                        // slot 5, folded 0x18a7a0
    bool Open() override;                                                            // slot 6, 0xb16c0b
    bool Close() override;                                                           // slot 7, 0xb16987
    bool IsOpen() override { return mIsOpen; }                                       // slot 8, folded 0x61e010
    uint32_t GetDataSize() override;                                                 // slot 9, 0xb16bcd: 0 until it is open
    uint32_t Read(void *out, uint32_t size) override;                                // slot 10, 0xb16eeb
    bool Rewind() override { return Open(); }                                        // slot 11, folded 0x1a9f00
    const gzsnd::SndDataFormat *GetFormat() override { return &mFormat; }            // slot 12, 0xb16c04
    bool IsSupported() override;                                                     // slot 13, 0xb169b0
    bool SetSupported(bool supported) override;                                      // slot 14, 0xb16f3f
    uint32_t GetPosition() override { return 0; }                                    // slot 15, folded 0x6c6b0
    bool SetPosition(uint32_t) override { return false; }                            // slot 16, folded 0x18a7a0

    // The processor's vector instructions: 2 with SSE, 1 with only 3DNow!, 0 with neither. The constructor looks every time.
    static uint32_t FindSimdLevel(); // 0xb16b36

private:
    void SelectMode(int32_t mode);
    void DestroyEncoder();
    void DestroyDecoder();
    bool WriteHeader(cIGZOStream *out); // 0xb17080
    bool ReadHeader(cIGZIStream *in);   // 0xb16e42
    bool WriteFrame(cIGZOStream *out);  // 0xb16fd9
    bool ReadFrame(cIGZIStream *in);    // 0xb16db9
    SpeexBits *Bits() { return reinterpret_cast<SpeexBits *>(mBits); }

    // Nothing in the game reads the level (0x10fad10; 0xb16bc3 stores it).
    static inline uint32_t sSimdLevel = 0;

    uint32_t mRefCount = 0;                      // +0x08
    alignas(4) uint8_t mBits[0x24] = {};         // +0x0c: the library's SpeexBits, which only the .cpp sees
    SpeexMode *mMode;                            // +0x30
    void *mEncoder = nullptr;                    // +0x34
    bool mIsEncoding = false;                    // +0x38
    uint32_t mEncodedSize = 0;                   // +0x3c: of the frames so far; nothing reads it
    std::vector<char> mFrameBytes;               // +0x40: an encoded frame
    void *mDecoder = nullptr;                    // +0x4c
    bool mIsDecoding = false;                    // +0x50
    uint32_t mNextSample = 0;                    // +0x54: in mDecodedFrame
    uint32_t mSamplesSize = 0;                   // +0x58
    std::vector<float> mFrameToEncode;           // +0x5c
    std::vector<int16_t> mDecodedFrame;          // +0x68
    int32_t mSampleCount = 0;                    // +0x74: how many the frame to encode has, or are left of the decoded one
    int32_t mFrameSize = 0;                      // +0x78: in samples
    cRZAutoRefCount<cIGZPersistDBSerialRecord> mRecord; // +0x7c
    cRZAutoRefCount<cIGZIStream> mStream;               // +0x80: the record's
    bool mIsOpen = false;                               // +0x84
    gzsnd::SndDataFormat mFormat{};                     // +0x88
    bool mIsSupported = false;                          // +0x9c
    bool mIsSupportKnown = false;                       // +0x9d

    static void CheckLayout();
};
static_assert(sizeof(cGZSpeexCodec) == 0xa0);
