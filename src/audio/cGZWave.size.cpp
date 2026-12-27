// The data source for a .wav file: see cGZWave.h.
#include "audio/cGZWave.h"

#include "audio/SoundFileImports.h"

#include <algorithm>
#include <cstddef>
#include <cstring>

namespace {

constexpr IatSlot kIatMmioAscend = &ts2_rva_d9a624, kIatMmioDescend = &ts2_rva_d9a628, kIatMmioAdvance = &ts2_rva_d9a62c;
constexpr IatSlot kIatMmioSetInfo = &ts2_rva_d9a630, kIatMmioGetInfo = &ts2_rva_d9a634, kIatMmioSeek = &ts2_rva_d9a638;
constexpr IatSlot kIatMmioClose = &ts2_rva_d9a640, kIatMmioOpenA = &ts2_rva_d9a644, kIatMmioRead = &ts2_rva_d9a650;

constexpr LONG kFormatSize = offsetof(gzsnd::SndDataFormat, mExtraSize);

// Goes into the chunk, the next with the id that `chunk` has when it is one in `parent`.
bool Descend(HMMIO file, MMCKINFO *chunk, const MMCKINFO *parent)
{
    const UINT flags = parent ? MMIO_FINDCHUNK : 0;
    return ImportSlot<decltype(&::mmioDescend), kIatMmioDescend>()(file, chunk, parent, flags) == MMSYSERR_NOERROR;
}

} // namespace

void cGZWave::CheckLayout()
{
    static_assert(offsetof(cGZWave, mFileName) == 0x04);
    static_assert(offsetof(cGZWave, mRiff) == 0x28);
    static_assert(offsetof(cGZWave, mData) == 0x3c);
    static_assert(offsetof(cGZWave, mFormat) == 0x50);
    static_assert(offsetof(cGZWave, mError) == 0x64);
    static_assert(offsetof(cGZWave, mLockedData) == 0x6c);
}

cGZWave::cGZWave() = default;

cGZWave *__cdecl cGZWave::Create() { return new cGZWave; }

bool cGZWave::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cGZWave::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

bool cGZWave::SetFileName(const char *name)
{
    mFileName.mString = name;
    return true;
}

bool cGZWave::GetFileName(cIGZString *out)
{
    out->Copy(mFileName);
    return true;
}

// Goes back to the start of the RIFF chunk's content.
bool cGZWave::SeekToChunks()
{
    const LONG start = static_cast<LONG>(mRiff.dwDataOffset + sizeof(FOURCC));
    return ImportSlot<decltype(&::mmioSeek), kIatMmioSeek>()(mFile, start, SEEK_SET) != -1;
}

cGZWave::Error cGZWave::OpenChunks()
{
    if (!Descend(mFile, &mRiff, nullptr)) return kChunkMissing;
    if (mRiff.fccType != mmioFOURCC('W', 'A', 'V', 'E') || mRiff.ckid != FOURCC_RIFF) return kNotWave;

    MMCKINFO formatChunk{};
    formatChunk.ckid = mmioFOURCC('f', 'm', 't', ' ');
    if (!Descend(mFile, &formatChunk, &mRiff)) return kChunkMissing;
    if (formatChunk.cksize < static_cast<DWORD>(kFormatSize)) return kNotWave;

    gzsnd::SndDataFormat format{};
    if (ImportSlot<decltype(&::mmioRead), kIatMmioRead>()(mFile, reinterpret_cast<HPSTR>(&format), kFormatSize) != kFormatSize)
        return kReadFailed;
    if (format.mFormatTag != WAVE_FORMAT_PCM) return kNotWave;
    mFormat = format;

    if (ImportSlot<decltype(&::mmioAscend), kIatMmioAscend>()(mFile, &formatChunk, 0) != MMSYSERR_NOERROR) return kChunkMissing;
    if (!SeekToChunks()) return kChunkMissing;
    mData.ckid = mmioFOURCC('d', 'a', 't', 'a');
    return Descend(mFile, &mData, &mRiff) ? mError : kChunkMissing;
}

// ORIGINAL-BUG: a file that isn't a .wav file stays open (0xb28252), so a second call answers true.
// ORIGINAL-BUG: only Close clears an error (0xb27a8d): after a file that isn't there this fails with a good one, which it opens.
bool cGZWave::Open()
{
    if (IsOpen()) return true;
    char *const name = const_cast<char *>(mFileName.mString.c_str());
    mFile = ImportSlot<decltype(&::mmioOpenA), kIatMmioOpenA>()(name, nullptr, MMIO_ALLOCBUF);
    mError = mFile ? OpenChunks() : kReadFailed;
    return mError == kNoError;
}

bool cGZWave::Close()
{
    if (IsLocked()) Unlock();
    mError = kNoError;
    if (!mFile) return false;
    ImportSlot<decltype(&::mmioClose), kIatMmioClose>()(mFile, 0);
    mFile = nullptr;
    return true;
}

// Copies from the library's own buffer, which it fills again when that has been read.
// DEVIATION(ub-fix): 0xb28435 never comes back from a file that is shorter than its header says.
uint32_t cGZWave::Read(void *out, uint32_t size)
{
    if (mData.cksize == 0) return 0;
    MMIOINFO info{};
    if (ImportSlot<decltype(&::mmioGetInfo), kIatMmioGetInfo>()(mFile, &info, 0) != MMSYSERR_NOERROR) return 0;

    size = static_cast<uint32_t>(std::min(static_cast<int32_t>(size), static_cast<int32_t>(mData.cksize)));
    mData.cksize -= size;
    uint32_t done = 0;
    while (done < size) {
        if (info.pchNext == info.pchEndRead) {
            const MMRESULT advanced = ImportSlot<decltype(&::mmioAdvance), kIatMmioAdvance>()(mFile, &info, MMIO_READ);
            if (advanced != MMSYSERR_NOERROR || info.pchNext == info.pchEndRead) return done;
        }
        const uint32_t part = std::min(static_cast<uint32_t>(info.pchEndRead - info.pchNext), size - done);
        std::memcpy(static_cast<uint8_t *>(out) + done, info.pchNext, part);
        info.pchNext += part;
        done += part;
    }
    ImportSlot<decltype(&::mmioSetInfo), kIatMmioSetInfo>()(mFile, &info, 0);
    return done;
}

bool cGZWave::Rewind()
{
    if (SeekToChunks() && Descend(mFile, &mData, &mRiff)) return true;
    mError = kChunkMissing;
    return false;
}

// Meant to give the rest of the samples.
// ORIGINAL-BUG: 0xb280c0 compares what was read with what is left after that, not before: whenever there are samples they are
// deleted again, and the answer is their size without them.
// DEVIATION(ub-fix): 0xb280c7 keeps the pointer to the deleted memory, for Unlock to delete again; ours isn't locked then.
// DEVIATION(leak-fix): 0xb28096 loses the memory of a source that is locked already.
bool cGZWave::Lock(void **data, uint32_t *size)
{
    mLockedData.reset(new uint8_t[mData.cksize]);
    const uint32_t done = Read(mLockedData.get(), mData.cksize);
    if (size) *size = done;
    if (done != mData.cksize) mLockedData.reset();
    *data = mLockedData.get();
    return true;
}

bool cGZWave::Unlock()
{
    mLockedData.reset();
    return true;
}
