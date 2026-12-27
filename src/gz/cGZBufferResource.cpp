#include "gz/cGZBufferResource.h"

#include "gz/cIGZCOM.h"
#include "gz/cIGZPersistDBSerialRecord.h"
#include "rz/RefPack.h"
#include "rz/StaticGetters.h"

#include <cstring>

#pragma comment(linker, "/alternatename:_ts2_cGZBufferResource_vftable=??_7cGZBufferResource@@6BcGZPersistResource@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZBufferResource_buffer_vftable=??_7cGZBufferResource@@6BcIGZBufferResource@@@")

namespace {

using Self = cGZBufferResource;
using Face = cIGZBufferResource;

constexpr uint32_t kLockBlit = 0x8010;
constexpr uint32_t kLockSurface = 0x8040;
constexpr uint32_t kLockPixels = 0x8080;

constexpr uint32_t kKindRaw = 1;
constexpr uint32_t kKindCompressed = 2;
constexpr uint32_t kStackPixelBytes = 0x10000;
constexpr uint32_t kDefault4BitPaletteBytes = 16u * sizeof(uint32_t);  // 0x40 bytes
constexpr uint32_t kDefault8BitPaletteBytes = 256u * sizeof(uint32_t); // 0x400 bytes

} // namespace

// 0x9b6670
bool __stdcall CompressBuffer(const void *src, uint32_t srcSize, void *dst, uint32_t *outSize)
{
    try {
        const int32_t flags = 1;
        auto *const dstBytes = static_cast<uint8_t *>(dst);
        const int32_t compressed =
            RefPack::Compress(static_cast<const uint8_t *>(src), static_cast<int32_t>(srcSize), dstBytes + 4, &flags);
        const uint32_t total = static_cast<uint32_t>(compressed) + 4u;
        *outSize = total;
        std::memcpy(dstBytes, &total, sizeof(total));
    } catch (...) {
        *outSize = 0;
    }
    return *outSize != 0;
}

// 0x9b6860
bool __stdcall DecompressBuffer(const void *src, uint32_t srcSize, void *dst, uint32_t dstSize, uint32_t *outSize)
{
    try {
        uint32_t consumed = srcSize;
        const int32_t capacity = dstSize > 0x7fffffffu ? 0x7fffffff : static_cast<int32_t>(dstSize);
        // ORIGINAL-BUG (0x9b6860): original ignores dstSize and passes no output limit to RefPack decode.
        // Guard via RefPack::Decompress's capacity check to prevent buffer overflow UB.
        const int32_t produced = RefPack::Decompress(static_cast<const uint8_t *>(src) + 4, &consumed,
                                                     static_cast<uint8_t *>(dst), capacity);
        *outSize = produced > 0 ? static_cast<uint32_t>(produced) : 0u;
    } catch (...) {
        *outSize = 0;
    }
    return *outSize != 0;
}

// 0x9cdec0
bool __cdecl ConvertBufferColorFormat(cIGZBuffer *buffer, uint32_t format)
{
    if (buffer->GetNativeColorType().format == format) return true;

    const uint32_t width = buffer->GetWidth();
    const uint32_t height = buffer->GetHeight();
    uint32_t transparentColor = 0;
    const bool hasTransparency = buffer->GetTransparentColor(&transparentColor);
    buffer->RemoveTransparency();

    uint8_t r = 0, g = 0, b = 0;
    if (hasTransparency) buffer->ConvertNativeValueToRGB(transparentColor, &r, &g, &b);

    cIGZBuffer *temp = nullptr;
    bool ok = false;
    void *created = nullptr;
    // Original tests only the low byte (AL) of GetClassObject's return value.
    if (static_cast<uint8_t>(GZCOM()->GetClassObject(Self::kBufferClsid, cIGZBuffer::kIid, &created)) != 0) {
        temp = static_cast<cIGZBuffer *>(created);
        const cGZColorType targetColor(format);
        if (temp->Init(width, height, targetColor.format, targetColor.bits)) {
            if (temp->Lock(kLockBlit)) {
                const cGZRect *const dstRect = temp->GetBoundsPtr();
                const cGZRect *const srcRect = buffer->GetBoundsPtr();
                temp->Blt(buffer, srcRect, dstRect, nullptr);
                temp->Unlock(kLockBlit);
            }
            buffer->Shutdown();
            const cGZColorType targetColor2(format);
            if (buffer->Init(width, height, targetColor2.format, targetColor2.bits)) {
                if (buffer->Lock(kLockBlit)) {
                    const cGZRect *const dstRect = buffer->GetBoundsPtr();
                    const cGZRect *const srcRect = temp->GetBoundsPtr();
                    buffer->Blt(temp, srcRect, dstRect, nullptr);
                    buffer->Unlock(kLockBlit);
                }
                if (hasTransparency) {
                    const uint32_t nativeColor = buffer->ConvertRGBValueToNative(r, g, b);
                    buffer->SetTransparency(nativeColor);
                }
                ok = true;
            }
        }
    }
    if (temp != nullptr) temp->Release();
    return ok;
}

Self::cGZBufferResource()
{
    void *created = nullptr;
    GZCOM()->GetClassObject(kBufferClsid, cIGZBuffer::kIid, &created);
    mBuffer = static_cast<cIGZBuffer *>(created);
}

Self::~cGZBufferResource()
{
    if (mBuffer != nullptr) mBuffer->Release();
    mBuffer = nullptr;
}

bool Self::QueryInterface(uint32_t riid, void **out)
{
    if (mBuffer != nullptr && mBuffer->QueryInterface(riid, out)) return true;
    if (riid != cIGZBufferResource::kIid) return cGZPersistResource::QueryInterface(riid, out);
    if (out == nullptr) return false;
    *out = static_cast<cIGZBufferResource *>(this);
    AddRef();
    return true;
}

bool Self::SetBuffer(cIGZBuffer *buffer)
{
    if (buffer != nullptr) buffer->AddRef();
    if (mBuffer != nullptr) mBuffer->Release();
    mBuffer = buffer;
    return true;
}

bool Self::GetBuffer(cIGZBuffer **out)
{
    if (mBuffer == nullptr) return false;
    void *iface = nullptr;
    if (!mBuffer->QueryInterface(cIGZBuffer::kIid, &iface)) return false;
    *out = static_cast<cIGZBuffer *>(iface);
    return true;
}

bool Self::QueryBuffer(uint32_t riid, void **out)
{
    if (mBuffer == nullptr) return false;
    return mBuffer->QueryInterface(riid, out);
}

bool Self::Read(cIGZPersistDBSerialRecord *record, const cGZColorType *colorType)
{
    if (record == nullptr || mBuffer == nullptr) return false;
    uint32_t header[2] = {};
    if (!record->GetFieldVoid(header, 8)) return false;

    if (static_cast<uint16_t>(header[0]) == kBmpMagic) {
        record->GetFieldVoid(header, 6);
        return ReadBmp(record, colorType);
    }

    if (header[0] == kKindRaw) {
        const uint32_t dataSize = header[1];
        uint32_t width = 0, height = 0;
        int32_t format = 0;
        if (!record->GetFieldUint32(&width) || !record->GetFieldUint32(&height) || !record->GetFieldSint32(&format)) return false;

        const cGZColorType color(static_cast<uint32_t>(format));
        mBuffer->Shutdown();
        if (!mBuffer->Init(width, height, color.format, color.bits)) return false;
        if (!mBuffer->Lock(kLockSurface)) return false;

        const uint32_t bytesPerPixel = color.bits >> 3;
        const uint32_t stride = mBuffer->GetColorSurfaceStride();
        const uint32_t rowBytes = width * bytesPerPixel;
        uint8_t *bits = static_cast<uint8_t *>(mBuffer->GetColorSurfaceBits());
        uint8_t *temp = nullptr;
        uint8_t *readDst = bits;
        if (stride != rowBytes) {
            temp = new uint8_t[dataSize];
            readDst = temp;
        }
        bool ok = false;
        if (record->GetFieldVoid(readDst, dataSize)) {
            if (stride != rowBytes) {
                // ORIGINAL-BUG (0x9c3370): source and destination strides are swapped; temp advances by surface stride
                // while surface advances by packed rowBytes. When dataSize is packed (height * rowBytes), the original
                // reads past temp; clamp each row copy against dataSize to avoid heap over-read UB.
                for (uint32_t y = 0; y < height; ++y) {
                    const size_t srcOffset = static_cast<size_t>(y) * stride;
                    if (srcOffset < dataSize) {
                        const size_t avail = dataSize - srcOffset;
                        std::memcpy(bits + static_cast<size_t>(y) * rowBytes, temp + srcOffset,
                                    avail < rowBytes ? avail : rowBytes);
                    }
                }
            }
            ok = true;
        }
        delete[] temp;
        mBuffer->Unlock(kLockSurface);
        if (ok) ok = ConvertBufferColorFormat(mBuffer, color.format);
        return ok;
    }

    if (header[0] == kKindCompressed) {
        CompressedHeader compressedHeader{};
        compressedHeader.kind = header[0];
        compressedHeader.dataSize = header[1];
        if (!record->GetFieldUint32(&compressedHeader.width) || !record->GetFieldUint32(&compressedHeader.height) ||
            !record->GetFieldSint32(&compressedHeader.format)) {
            return false;
        }
        return ReadCompressed(record, &compressedHeader, colorType);
    }

    if (header[0] == kResourceType) {
        const uint32_t width = header[1];
        uint32_t height = 0;
        if (!record->GetFieldUint32(&height)) return false;
        mBuffer->Shutdown();
        if (!mBuffer->Init(width, height, colorType->format, colorType->bits)) return false;
        if (!mBuffer->Lock(kLockPixels)) return false;
        uint32_t *const pixels = new uint32_t[height * width];
        const bool ok = record->GetFieldUint32Array(pixels, height * width);
        if (ok) {
            for (uint32_t y = 0; y < height; ++y) {
                for (uint32_t x = 0; x < width; ++x) mBuffer->SetPixel(x, y, pixels[y * width + x]);
            }
        }
        delete[] pixels;
        mBuffer->Unlock(kLockPixels);
        return ok;
    }

    return false;
}

bool Self::Write(cIGZPersistDBSerialRecord *record, uint32_t format)
{
    if (record == nullptr || mBuffer == nullptr || !mBuffer->Lock(kLockSurface)) return false;
    bool ok = false;
    if (format == kWriteFormatCompressed) {
        ok = WriteCompressed(record);
    } else if (format == kWriteFormatBmp) {
        ok = WriteBmp(record);
    }
    mBuffer->Unlock(kLockSurface);
    return ok;
}

bool Self::ReadBmp(cIGZPersistDBSerialRecord *record, const cGZColorType *colorType)
{
    BmpInfoWithPalette bmi{};
    if (!record->GetFieldVoid(&bmi.header, sizeof(BmpInfoHeader))) return false;
    if (bmi.header.biCompression != 0) return false;
    if (bmi.header.biBitCount != 4 && bmi.header.biBitCount != 8 && bmi.header.biBitCount != 24) return false;

    mBuffer->Shutdown();
    if (!mBuffer->Init(static_cast<uint32_t>(bmi.header.biWidth), static_cast<uint32_t>(bmi.header.biHeight),
                       colorType->format, colorType->bits)) {
        return false;
    }
    if (!mBuffer->Lock(kLockPixels)) return false;

    const uint32_t rawBits = static_cast<uint32_t>(bmi.header.biBitCount) * static_cast<uint32_t>(bmi.header.biWidth);
    const uint32_t byteRow = (((rawBits - 1u) | 7u) + 1u) >> 3;
    const uint32_t paddedRow = ((byteRow - 1u) | 3u) + 1u;
    const uint32_t pixelBytes = paddedRow * static_cast<uint32_t>(bmi.header.biHeight);

    uint8_t stackPixels[kStackPixelBytes];
    uint8_t *heapPixels = nullptr;
    uint8_t *pixels = stackPixels;
    if (pixelBytes > kStackPixelBytes) {
        heapPixels = new uint8_t[pixelBytes];
        pixels = heapPixels;
    }

    bool ok = false;
    bool paletteOk = true;
    if (bmi.header.biBitCount == 4 || bmi.header.biBitCount == 8) {
        // ORIGINAL-BUG (0x9c3dd0): original trusts biClrUsed * 4 without bounding it against the 256-entry stack
        // palette buffer; reject biClrUsed > 256 to prevent stack buffer overflow UB.
        if (bmi.header.biClrUsed > kMaxPaletteEntries) {
            paletteOk = false;
        } else {
            const uint32_t defaultBytes =
                (bmi.header.biBitCount == 4) ? kDefault4BitPaletteBytes : kDefault8BitPaletteBytes;
            const uint32_t paletteBytes = bmi.header.biClrUsed != 0 ? bmi.header.biClrUsed * 4u : defaultBytes;
            paletteOk = record->GetFieldVoid(bmi.palette, paletteBytes);
        }
    }

    if (paletteOk && pixels != nullptr && record->GetFieldVoid(pixels, pixelBytes)) {
        ok = DecodeBmpPixels(&bmi, pixels);
    }

    delete[] heapPixels;
    mBuffer->Unlock(kLockPixels);
    return ok;
}

// `colorType` is part of the original 0x9c3fa0 ABI but unused (the format comes from `header->format`).
bool Self::ReadCompressed(cIGZPersistDBSerialRecord *record, const CompressedHeader *header, const cGZColorType *)
{
    const cGZColorType color(static_cast<uint32_t>(header->format));
    mBuffer->Shutdown();
    if (!mBuffer->Init(header->width, header->height, color.format, color.bits)) return false;
    if (!mBuffer->Lock(kLockSurface)) return false;

    const uint32_t bytesPerPixel = color.bits >> 3;
    const uint32_t stride = mBuffer->GetColorSurfaceStride();
    const uint32_t rowBytes = header->width * bytesPerPixel;
    const uint32_t totalBytes = header->height * header->width * bytesPerPixel;

    uint8_t *const compressed = new uint8_t[header->dataSize];
    bool ok = false;
    if (record->GetFieldVoid(compressed, header->dataSize)) {
        uint8_t *bits = static_cast<uint8_t *>(mBuffer->GetColorSurfaceBits());
        uint8_t *unpacked = nullptr;
        uint8_t *decompDst = bits;
        if (stride != rowBytes) {
            unpacked = new uint8_t[totalBytes];
            decompDst = unpacked;
        }
        uint32_t produced = 0;
        if (DecompressBuffer(compressed, header->dataSize, decompDst, totalBytes, &produced) && produced == totalBytes) {
            if (stride != rowBytes) {
                const uint8_t *src = unpacked;
                uint8_t *dst = bits;
                for (uint32_t y = header->height; y != 0; --y) {
                    std::memcpy(dst, src, rowBytes);
                    dst += stride;
                    src += rowBytes;
                }
            }
            ok = true;
        }
        delete[] unpacked;
    }
    delete[] compressed;
    mBuffer->Unlock(kLockSurface);
    if (ok) return ConvertBufferColorFormat(mBuffer, color.format);
    return false;
}

bool Self::WriteBmp(cIGZPersistDBSerialRecord *record)
{
    if (mBuffer->GetBitsPerPixel() != 16) return false;

    const uint32_t width = mBuffer->GetWidth();
    const uint32_t height = mBuffer->GetHeight();
    const uint32_t stride = mBuffer->GetColorSurfaceStride();
    const uint32_t bmpRowBytes = ((width * 3u - 1u) | 3u) + 1u;
    const uint32_t imageBytes = bmpRowBytes * height;

    BmpFileHeader fileHeader{};
    fileHeader.bfType = kBmpMagic;
    fileHeader.bfSize = imageBytes + kBmpPixelOffset;
    fileHeader.bfReserved1 = 0;
    fileHeader.bfReserved2 = 0;
    fileHeader.bfOffBits = kBmpPixelOffset;

    BmpInfoHeader infoHeader{};
    infoHeader.biSize = sizeof(BmpInfoHeader);
    infoHeader.biWidth = static_cast<int32_t>(width);
    infoHeader.biHeight = static_cast<int32_t>(height);
    infoHeader.biPlanes = 1;
    infoHeader.biBitCount = 24;
    infoHeader.biCompression = 0;
    infoHeader.biSizeImage = imageBytes;

    uint8_t stackBuf[kStackPixelBytes];
    uint8_t *heapBuf = nullptr;
    uint8_t *dstBuf = stackBuf;
    if (imageBytes > kStackPixelBytes) {
        heapBuf = new uint8_t[imageBytes];
        dstBuf = heapBuf;
    }

    const uint8_t *srcRow = static_cast<const uint8_t *>(mBuffer->GetColorSurfaceBits());
    // Round down to an even byte count (original advances a uint16_t* row pointer by stride >> 1).
    const uint32_t srcStep = (stride >> 1) * 2u;
    const uint32_t padBytes = bmpRowBytes - width * 3u;
    for (uint32_t y = 0; y < height; ++y) {
        uint8_t *pixel = dstBuf + static_cast<size_t>(height - 1u - y) * bmpRowBytes;
        const auto *const srcPixels = reinterpret_cast<const uint16_t *>(srcRow + static_cast<size_t>(y) * srcStep);
        for (uint32_t x = 0; x < width; ++x) {
            mBuffer->ConvertNativeValueToRGB(srcPixels[x], &pixel[2], &pixel[1], &pixel[0]);
            pixel += 3;
        }
        if (padBytes != 0) std::memset(pixel, 0, padBytes);
    }

    record->SetFieldVoid(&fileHeader, sizeof(fileHeader));
    record->SetFieldVoid(&infoHeader, sizeof(infoHeader));
    record->SetFieldVoid(dstBuf, imageBytes);
    delete[] heapBuf;
    return true;
}

bool Self::WriteCompressed(cIGZPersistDBSerialRecord *record)
{
    const uint32_t width = mBuffer->GetWidth();
    const uint32_t height = mBuffer->GetHeight();
    const uint32_t bpp = mBuffer->GetBytesPerPixel();
    const uint32_t stride = mBuffer->GetColorSurfaceStride();
    const uint8_t *const bits = static_cast<const uint8_t *>(mBuffer->GetColorSurfaceBits());
    const uint32_t totalBytes = bpp * height * width;
    const uint32_t format = mBuffer->GetNativeColorType().format;
    const uint32_t rowBytes = bpp * width;

    uint8_t *packed = nullptr;
    const uint8_t *srcData = bits;
    if (stride != rowBytes) {
        packed = new uint8_t[totalBytes];
        srcData = packed;
        const uint8_t *srcRow = bits;
        uint8_t *dstRow = packed;
        for (uint32_t y = height; y != 0; --y) {
            std::memcpy(dstRow, srcRow, rowBytes);
            srcRow += stride;
            dstRow += rowBytes;
        }
    }

    const uint32_t compCapacity = (totalBytes * 15u) / 10u + 0x400u;
    uint8_t *const compressed = new uint8_t[compCapacity];
    uint32_t compSize = totalBytes;
    const bool ok = CompressBuffer(srcData, totalBytes, compressed, &compSize) &&
                    record->SetFieldUint32(kKindCompressed) && record->SetFieldUint32(compSize) &&
                    record->SetFieldUint32(width) && record->SetFieldUint32(height) &&
                    record->SetFieldSint32(static_cast<int32_t>(format)) && record->SetFieldVoid(compressed, compSize);

    delete[] packed;
    delete[] compressed;
    return ok;
}

// 0x9c44d0
bool Self::DecodeBmpPixels(const BmpInfoWithPalette *bitmapInfo, const uint8_t *pixels)
{
    const uint16_t srcBits = bitmapInfo->header.biBitCount;
    const int32_t width = bitmapInfo->header.biWidth;
    const int32_t height = bitmapInfo->header.biHeight;

    if (srcBits == 4) {
        if (mBuffer->GetBitsPerPixel() != 16) return false;
        uint16_t palette[16];
        const auto *palBytes = reinterpret_cast<const uint8_t *>(bitmapInfo->palette);
        for (int i = 0; i < 16; ++i) {
            palette[i] = static_cast<uint16_t>(mBuffer->ConvertRGBValueToNative(palBytes[2], palBytes[1], palBytes[0]));
            palBytes += 4;
        }
        const uint32_t byteRow = (((static_cast<uint32_t>(width) * 4u - 1u) | 7u) + 1u) >> 3;
        const uint32_t pad = ((byteRow - 1u) | 3u) - byteRow + 1u;
        const uint32_t rowStep = (mBuffer->GetColorSurfaceStride() >> 1) * 2u;
        auto *dstRow = static_cast<uint8_t *>(mBuffer->GetColorSurfaceBits());
        if (height != 0) {
            dstRow += static_cast<int32_t>(height - 1) * static_cast<int32_t>(rowStep);
            const uint8_t *src = pixels;
            for (int32_t y = height; y != 0; --y) {
                auto *dst = reinterpret_cast<uint16_t *>(dstRow);
                for (int32_t x = 0; x < width; x += 2) {
                    const uint8_t byte = *src++;
                    dst[x] = palette[byte >> 4];
                    dst[x + 1] = palette[byte & 0xf];
                }
                src += pad;
                dstRow -= rowStep;
            }
        }
        return true;
    }

    if (srcBits == 8) {
        const uint32_t dstBpp = mBuffer->GetBitsPerPixel();
        if (dstBpp == 8) {
            const uint32_t pad = ((static_cast<uint32_t>(width) - 1u) | 3u) - static_cast<uint32_t>(width) + 1u;
            const uint32_t stride = mBuffer->GetColorSurfaceStride();
            auto *dstRow = static_cast<uint8_t *>(mBuffer->GetColorSurfaceBits());
            if (height != 0) {
                dstRow += static_cast<int32_t>(height - 1) * static_cast<int32_t>(stride);
                const uint8_t *src = pixels;
                for (int32_t y = height; y != 0; --y) {
                    for (int32_t x = 0; x < width; ++x) dstRow[x] = *src++;
                    src += pad;
                    dstRow -= stride;
                }
            }
            return true;
        }
        if (dstBpp == 16) {
            uint16_t palette[256];
            const auto *palBytes = reinterpret_cast<const uint8_t *>(bitmapInfo->palette);
            for (int i = 0; i < 256; ++i) {
                palette[i] = static_cast<uint16_t>(mBuffer->ConvertRGBValueToNative(palBytes[2], palBytes[1], palBytes[0]));
                palBytes += 4;
            }
            const uint32_t pad = ((static_cast<uint32_t>(width) - 1u) | 3u) - static_cast<uint32_t>(width) + 1u;
            const uint32_t rowStep = (mBuffer->GetColorSurfaceStride() >> 1) * 2u;
            auto *dstRow = static_cast<uint8_t *>(mBuffer->GetColorSurfaceBits());
            if (height != 0) {
                dstRow += static_cast<int32_t>(height - 1) * static_cast<int32_t>(rowStep);
                const uint8_t *src = pixels;
                for (int32_t y = height; y != 0; --y) {
                    auto *dst = reinterpret_cast<uint16_t *>(dstRow);
                    for (int32_t x = 0; x < width; ++x) dst[x] = palette[*src++];
                    src += pad;
                    dstRow -= rowStep;
                }
            }
            return true;
        }
        return false;
    }

    if (srcBits == 24) {
        const uint32_t dstBpp = mBuffer->GetBitsPerPixel();
        if (dstBpp == 16) {
            const uint32_t rawRow = static_cast<uint32_t>(width) * 3u;
            const uint32_t pad = ((rawRow - 1u) | 3u) - rawRow + 1u;
            const uint32_t rowStep = (mBuffer->GetColorSurfaceStride() >> 1) * 2u;
            auto *dstRow = static_cast<uint8_t *>(mBuffer->GetColorSurfaceBits());
            if (height != 0) {
                dstRow += static_cast<int32_t>(height - 1) * static_cast<int32_t>(rowStep);
                const uint8_t *src = pixels;
                for (int32_t y = height; y != 0; --y) {
                    auto *dst = reinterpret_cast<uint16_t *>(dstRow);
                    for (int32_t x = 0; x < width; ++x) {
                        const uint8_t b = src[0];
                        const uint8_t g = src[1];
                        const uint8_t r = src[2];
                        src += 3;
                        dst[x] = static_cast<uint16_t>(mBuffer->ConvertRGBValueToNative(r, g, b));
                    }
                    src += pad;
                    dstRow -= rowStep;
                }
            }
            return true;
        }
        if (dstBpp == 24) {
            // ORIGINAL-BUG (0x9c45bd): 24-bit BMP into 24-bit surface ignores `pixels` and fills with solid white.
            const uint32_t stride = mBuffer->GetColorSurfaceStride();
            auto *dstRow = static_cast<uint8_t *>(mBuffer->GetColorSurfaceBits());
            if (height > 0) {
                dstRow += static_cast<int32_t>(height - 1) * static_cast<int32_t>(stride);
                for (int32_t y = height; y != 0; --y) {
                    uint8_t *dst = dstRow;
                    for (int32_t x = 0; x < width; ++x) {
                        dst[0] = 0xff;
                        dst[1] = 0xff;
                        dst[2] = 0xff;
                        dst += 3;
                    }
                    dstRow -= stride;
                }
            }
            return true;
        }
        if (dstBpp == 32) {
            // ORIGINAL-BUG (0x9c452b): 24-bit BMP into 32-bit surface divides stride by 4 and steps byte pointers by
            // that dword count starting at offset `step * height`, copying 32-bit words with 0xff000000 OR'd in.
            // At H = 1 (or large padded stride), `rowOffset + 4 * width` exceeds the source pixel buffer
            // (`ceil4(3 * width) * height`) and/or the surface (`stride * height`); clip per-pixel reads/writes to
            // those bounds to avoid heap OOB UB while matching the original on all in-bounds rows (H >= 2).
            const uint32_t stride = mBuffer->GetColorSurfaceStride();
            const uint32_t step = stride / 4u;
            auto *const bits = static_cast<uint8_t *>(mBuffer->GetColorSurfaceBits());
            if (height > 0 && width > 0) {
                const uint32_t rawRow = static_cast<uint32_t>(width) * 3u;
                const uint32_t paddedRow = ((rawRow - 1u) | 3u) + 1u;
                const size_t pixelBytes = static_cast<size_t>(paddedRow) * static_cast<size_t>(height);
                const size_t surfaceBytes = static_cast<size_t>(stride) * static_cast<size_t>(height);
                const size_t maxOffset = pixelBytes < surfaceBytes ? pixelBytes : surfaceBytes;
                size_t rowOffset = static_cast<size_t>(step) * static_cast<size_t>(height);
                for (int32_t y = height; y != 0; --y) {
                    for (int32_t x = 0; x < width; ++x) {
                        const size_t off = rowOffset + static_cast<size_t>(x) * 4u;
                        if (off + sizeof(uint32_t) > maxOffset) break;
                        uint32_t px = 0;
                        std::memcpy(&px, pixels + off, sizeof(px));
                        px |= 0xff000000u;
                        std::memcpy(bits + off, &px, sizeof(px));
                    }
                    rowOffset -= step;
                }
            }
            return true;
        }
        return false;
    }

    return false;
}

// ---- RVA hook adapters ----

using Adapters = cGZBufferResourceAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::QueryInterface(riid, out);
}

Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}

bool __fastcall Adapters::GetBuffer(Face *face, void *, cIGZBuffer **out)
{
    [[msvc::forceinline_calls]] return static_cast<Self &>(*face).Self::GetBuffer(out);
}

bool __fastcall Adapters::Read(Face *face, void *, cIGZPersistDBSerialRecord *record, const cGZColorType *colorType)
{
    [[msvc::forceinline_calls]] return static_cast<Self &>(*face).Self::Read(record, colorType);
}

bool __fastcall Adapters::Write(Face *face, void *, cIGZPersistDBSerialRecord *record, uint32_t format)
{
    [[msvc::forceinline_calls]] return static_cast<Self &>(*face).Self::Write(record, format);
}

bool __fastcall Adapters::ReadBmp(Self *self, void *, cIGZPersistDBSerialRecord *record, const cGZColorType *colorType)
{
    [[msvc::forceinline_calls]] return self->Self::ReadBmp(record, colorType);
}

bool __fastcall Adapters::ReadCompressed(Self *self, void *, cIGZPersistDBSerialRecord *record,
                                         const Self::CompressedHeader *header, const cGZColorType *colorType)
{
    [[msvc::forceinline_calls]] return self->Self::ReadCompressed(record, header, colorType);
}

bool __fastcall Adapters::WriteBmp(Self *self, void *, cIGZPersistDBSerialRecord *record)
{
    [[msvc::forceinline_calls]] return self->Self::WriteBmp(record);
}

bool __fastcall Adapters::WriteCompressed(Self *self, void *, cIGZPersistDBSerialRecord *record)
{
    [[msvc::forceinline_calls]] return self->Self::WriteCompressed(record);
}

bool __fastcall Adapters::DecodeBmpPixels(Self *self, void *, const Self::BmpInfoWithPalette *bitmapInfo,
                                          const uint8_t *pixels)
{
    [[msvc::forceinline_calls]] return self->Self::DecodeBmpPixels(bitmapInfo, pixels);
}
