#include "ui/ThumbnailRecordIO.h"

#include "gz/Gimex.h"
#include "gz/cGZGimexFactory.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistDBSerialRecord.h"
#include "gz/cIGZPersistResourceFactory.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cRAMWriteRecord.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"

#include <cstring>

namespace picture_record {

namespace {

constexpr uint32_t kGimexFactoryClassId = 0xa2ffb5d3;

constexpr uint32_t kJpegQuality = 75;

constexpr uint32_t kColor4444 = 7;
constexpr uint32_t kColor8888 = 9;

constexpr uint32_t kLockToRead = 0x40;
constexpr uint32_t kLockToWrite = cGZGimexFactory::kLockForPixels;

constexpr uint8_t kMarker = 0xff;         // a JPEG marker is this byte and its code
constexpr uint8_t kStartOfImage = 0xd8;
constexpr uint8_t kApplicationData = 0xe0;
constexpr char kAlphaTag[4] = {'A', 'L', 'F', 'A'};
// An application segment is the marker, this and the data.
struct cSegmentHeader {
    uint8_t mLength[2]; // big-endian: of this header and the data
    char mTag[4];
};
constexpr uint32_t kSegmentOverhead = sizeof(cSegmentHeader);
static_assert(kSegmentOverhead == 6, "cSegmentHeader: 6 bytes in the file");
constexpr uint32_t kMaxSegmentData = 0xffff - kSegmentOverhead;

constexpr uint32_t kMaxPlainBlock = 0x80;
constexpr uint32_t kMaxRunBlock = 0x81;

uint32_t BigEndian16(const uint8_t *bytes) { return uint32_t(bytes[0]) << 8 | bytes[1]; }

bool IsMarker(const uint8_t *bytes, uint8_t code) { return bytes[0] == kMarker && bytes[1] == code; }

// Calls visit(pixel) for every pixel of the locked buffer, row by row.
template <class Pixel, class Visit> void ForEachPixel(cIGZBuffer *buffer, uint32_t width, uint32_t height, Visit visit)
{
    auto *row = static_cast<uint8_t *>(buffer->GetColorSurfaceBits());
    const uint32_t stride = buffer->GetColorSurfaceStride();
    for (uint32_t y = 0; y < height; ++y, row += stride) {
        auto *const pixels = reinterpret_cast<Pixel *>(row);
        for (uint32_t x = 0; x < width; ++x) visit(pixels[x]);
    }
}

// The position just after the first application segment, where another program's own data ends. Without one, the last
// byte or the end.
uint32_t FindSegmentPosition(const std::vector<char> &file)
{
    const auto *const bytes = reinterpret_cast<const uint8_t *>(file.data());
    const uint32_t size = static_cast<uint32_t>(file.size());
    uint32_t at = 0;
    while (at < size - 1) {
        if (bytes[at++] != kMarker) continue;
        if (bytes[at++] != kApplicationData) continue;
        if (at < size - 2) at += BigEndian16(bytes + at);
        break;
    }
    return at;
}

// Puts the packed alpha into `file` at `at`, in as many segments as it needs.
void InsertAlphaSegments(std::vector<char> &file, uint32_t at, const std::vector<char> &alpha)
{
    const char *data = alpha.data();
    for (uint32_t left = static_cast<uint32_t>(alpha.size()); left != 0;) {
        const uint32_t count = left > kMaxSegmentData ? kMaxSegmentData : left;
        const uint32_t length = count + kSegmentOverhead;
        char header[8] = {static_cast<char>(kMarker), static_cast<char>(kApplicationData), static_cast<char>(length >> 8),
                          static_cast<char>(length)};
        std::memcpy(header + 4, kAlphaTag, sizeof(kAlphaTag));
        file.insert(file.begin() + at, header, header + sizeof(header));
        at += sizeof(header);
        file.insert(file.begin() + at, data, data + count);
        at += count;
        data += count;
        left -= count;
    }
}

} // namespace

bool __cdecl FindGimexFactory(void **out)
{
    cRZAutoRefCount<cIGZPersistResourceManager> resources;
    QueryServiceInto<kPersistResourceManagerService, kPersistResourceManagerIid>(resources.AsPPVoid());
    cRZAutoRefCount<cIGZPersistResourceFactory> images;
    if (resources) {
        const auto found = static_cast<uint8_t>(resources->FindFactoryByType(cGZGimexFactory::kResourceType, images.AsOut()));
        if (found != 0 && images->QueryInterface(cIGZGimexFactory::kIid, out)) return true;
    }
    return static_cast<uint8_t>(GZCOM()->GetClassObject(kGimexFactoryClassId, cIGZGimexFactory::kIid, out)) != 0;
}

void cAlphaPacker::Add(uint8_t alpha)
{
    if (alpha != mRunValue) {
        if (mRunLength > 1 || mPlainCount >= kMaxPlainBlock) FlushRun();
        if (mRunLength != 0) {
            if (mPlainCount++ == 0) mPacked.push_back(0); // the count byte
            mPacked.push_back(static_cast<char>(mRunValue));
        }
        mRunLength = 0;
        mRunValue = alpha;
    }
    ++mRunLength;
}

void cAlphaPacker::FlushRun()
{
    if (mPlainCount != 0) {
        mPacked[mPacked.size() - mPlainCount - 1] = static_cast<char>(mPlainCount - 1);
        mPlainCount = 0;
    }
    while (mRunLength > 1) {
        const uint32_t count = mRunLength > kMaxRunBlock ? kMaxRunBlock : mRunLength;
        mRunLength -= count;
        mPacked.push_back(static_cast<char>(1 - count));
        mPacked.push_back(static_cast<char>(mRunValue));
    }
}

void cAlphaPacker::Finish()
{
    FlushRun();
    if (mRunLength != 0) {
        mPacked.push_back(0); // a plain block of one
        mPacked.push_back(static_cast<char>(mRunValue));
    }
}

uint8_t cAlphaUnpacker::StartBlock()
{
    const int32_t count = static_cast<signed char>(*mNextBlock);
    mCurrent = mNextBlock + 1;
    const uint8_t first = static_cast<uint8_t>(*mCurrent);
    if (count < 0) {
        mNextBlock = mCurrent + 1;
        mRemaining = static_cast<uint32_t>(-count);
        mStep = 0;
    } else {
        mNextBlock = mCurrent + count + 1;
        mRemaining = static_cast<uint32_t>(count);
        mStep = 1;
        ++mCurrent;
    }
    return first;
}

uint8_t cAlphaUnpacker::Next()
{
    if (mRemaining == 0) return StartBlock();
    const uint8_t alpha = static_cast<uint8_t>(*mCurrent);
    --mRemaining;
    mCurrent += mStep;
    return alpha;
}

bool __cdecl ReadPicture(cIGZPersistDBSerialRecord *record, cIGZBuffer *buffer, uint32_t colorFormat)
{
    cRZAutoRefCount<cIGZGimexFactory> gimex;
    if (!FindGimexFactory(gimex.AsPPVoid())) return false;
    if (!gimex->ReadDBRecord(record, gimex::kProbe, buffer, colorFormat)) return false;

    // From here on the picture is good; a file that ends early only loses its alpha.
    uint8_t marker[2];
    record->SeekAbsolute(0);
    if (!record->GetFieldVoid(marker, sizeof(marker)) || !IsMarker(marker, kStartOfImage)) return true;

    std::vector<char> packed;
    if (!record->GetFieldVoid(marker, sizeof(marker))) return true;
    while (IsMarker(marker, kApplicationData)) {
        cSegmentHeader header;
        if (!record->GetFieldVoid(&header, sizeof(header))) return true;
        const uint32_t length = BigEndian16(header.mLength);
        if (length > kSegmentOverhead && std::memcmp(header.mTag, kAlphaTag, sizeof(kAlphaTag)) == 0) {
            const uint32_t count = length - kSegmentOverhead;
            const size_t held = packed.size();
            packed.resize(held + count);
            if (!record->GetFieldVoid(packed.data() + held, count)) return true;
        } else {
            record->SeekRelative(static_cast<int32_t>(length - kSegmentOverhead));
        }
        if (!record->GetFieldVoid(marker, sizeof(marker))) return true;
    }

    // WritePicture always stores the alpha of the whole picture, so `packed` is not checked against the size.
    if (!buffer->Lock(kLockToWrite)) return true;
    const uint32_t format = buffer->GetNativeColorType().format;
    const uint32_t width = buffer->GetWidth();
    const uint32_t height = buffer->GetHeight();
    cAlphaUnpacker alpha(packed.data());
    if (format == kColor4444) {
        ForEachPixel<uint16_t>(buffer, width, height, [&](uint16_t &pixel) {
            pixel = static_cast<uint16_t>((alpha.Next() & 0xf0) << 8 | (pixel & 0x0fff));
        });
    } else if (format == kColor8888) {
        ForEachPixel<uint32_t>(buffer, width, height, [&](uint32_t &pixel) {
            pixel = uint32_t(alpha.Next()) << 24 | (pixel & 0x00ffffff);
        });
    }
    buffer->Unlock(kLockToWrite);
    return true;
}

bool __cdecl WritePicture(cIGZPersistDBSerialRecord *record, cIGZBuffer *buffer)
{
    cRZAutoRefCount<cIGZGimexFactory> gimex;
    if (!FindGimexFactory(gimex.AsPPVoid())) return false;

    const cRZAutoRefCount<cRAMWriteRecord> file(new cRAMWriteRecord(&record->AsPersistDBRecord()->GetKey()));
    auto *const fileRecord = static_cast<cIGZPersistDBSerialRecord *>(file.Get());
    if (!gimex->WriteDBRecord(fileRecord, gimex::kFormatLibJpeg, buffer, kJpegQuality)) return false;
    std::vector<char> &bytes = file->mData;
    const uint32_t segmentAt = FindSegmentPosition(bytes);

    cAlphaPacker alpha;
    if (buffer->Lock(kLockToRead)) {
        const uint32_t format = buffer->GetNativeColorType().format;
        const uint32_t width = buffer->GetWidth();
        const uint32_t height = buffer->GetHeight();
        if (format == kColor4444) {
            ForEachPixel<const uint16_t>(buffer, width, height, [&](uint16_t pixel) {
                alpha.Add(static_cast<uint8_t>((pixel >> 12) * 0x11)); // 0xf is 0xff
            });
        } else if (format == kColor8888) {
            ForEachPixel<const uint32_t>(buffer, width, height,
                                         [&](uint32_t pixel) { alpha.Add(static_cast<uint8_t>(pixel >> 24)); });
        }
        alpha.Finish();
        buffer->Unlock(kLockToRead);
    }
    if (segmentAt < bytes.size()) InsertAlphaSegments(bytes, segmentAt, alpha.mPacked);
    return record->SetFieldVoid(bytes.data(), static_cast<uint32_t>(bytes.size()));
}

} // namespace picture_record
