#pragma once
// How a picture (a thumbnail or an album photo) is stored in a database record: a JPEG file that also carries the
// picture's alpha channel, which JPEG has no room for. The alpha bytes, row by row from the top, are run-length packed and
// kept in the file's application segments (marker FF E0) under the tag "ALFA", so any other program just sees a JPEG.
// RVAs are 1.18.0.187.
#include <cstddef>
#include <cstdint>
#include <vector>

class cIGZBuffer;
class cIGZPersistDBSerialRecord;

namespace picture_record {

// 0xb71780: the image reader and writer (a counted cIGZGimexFactory) into `out`. The factory registered for image
// resources when it answers the interface, else a new one from the framework.
bool __cdecl FindGimexFactory(void **out);

// 0xb70db0: reads the record's picture into `buffer` in `colorFormat` (7: 4444, 9: 8888), then its alpha when the record
// has some. False only when the picture itself cannot be read.
bool __cdecl ReadPicture(cIGZPersistDBSerialRecord *record, cIGZBuffer *buffer, uint32_t colorFormat);

// 0xb71120: writes `buffer` to the record as a JPEG with its alpha.
bool __cdecl WritePicture(cIGZPersistDBSerialRecord *record, cIGZBuffer *buffer);

// The packed form is a sequence of blocks. A count byte n >= 0 is followed by n + 1 plain bytes; n < 0 by one byte that
// is repeated 1 - n times.
class cAlphaPacker {
public:
    void Add(uint8_t alpha);
    void Finish();   // 0xb70a90: the last block; call it once, after the last Add
    void FlushRun(); // 0xb70af0: closes the open plain block, then writes the current run unless it is a single byte

    std::vector<char> mPacked;   // +0x00
    uint32_t mPlainCount = 0;    // +0x0c: bytes in the open plain block (its count byte is filled in when it closes)
    uint32_t mRunLength = 0;     // +0x10: how often mRunValue has been added and not written yet
    uint8_t mRunValue = 0;       // +0x14
};
static_assert(sizeof(cAlphaPacker) == 0x18, "cAlphaPacker: 0x18 bytes");
static_assert(offsetof(cAlphaPacker, mPlainCount) == 0xc && offsetof(cAlphaPacker, mRunValue) == 0x14,
              "cAlphaPacker layout");

class cAlphaUnpacker {
public:
    explicit cAlphaUnpacker(const char *packed) : mNextBlock(packed) {}

    // The next alpha byte. There is no end check: the packed data must hold as many bytes as are asked for.
    uint8_t Next();
    uint8_t StartBlock(); // 0xb70bf0: reads the next count byte and answers the block's first alpha byte

    const char *mCurrent = nullptr; // +0x0
    const char *mNextBlock;         // +0x4
    uint32_t mRemaining = 0;        // +0x8: alpha bytes left in the block
    uint32_t mStep = 0;             // +0xc: 1 in a plain block, 0 in a repeated one
};
static_assert(sizeof(cAlphaUnpacker) == 0x10, "cAlphaUnpacker: 0x10 bytes");

} // namespace picture_record
