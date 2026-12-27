#pragma once
// golden_fuzz's shared pieces: golden_core's harness, a fixed generator of mutations, buffers that end at a page no one may
// read, files in memory that stop working at a chosen byte, and temporary files.
#include "tests/core/harness.h"

#include "gz/cIGZFile.h"
#include "ifaces/cIGZFile.h"

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace golden {

// The areas, one per file of this folder.
Area CompressionFuzz();
Area PackageFuzz();
Area TextFuzz();
Area ScriptFuzz();
Area MediaFuzz();
Area FormatFuzz();

} // namespace golden

namespace golden::fuzz {

using Bytes = std::vector<uint8_t>;

inline Bytes BytesOf(std::string_view text) { return {text.begin(), text.end()}; }

// xorshift32: every run makes the same inputs.
class Random {
public:
    explicit Random(uint32_t seed) : mState(seed | 1) {}
    uint32_t Next()
    {
        mState ^= mState << 13;
        mState ^= mState >> 17;
        mState ^= mState << 5;
        return mState;
    }
    uint32_t Below(uint32_t limit) { return Next() % limit; }
    Bytes Noise(size_t count)
    {
        Bytes bytes(count);
        for (uint8_t &byte : bytes) byte = static_cast<uint8_t>(Next() >> 24);
        return bytes;
    }
    // `bytes` with one to `most` of them replaced.
    Bytes Damage(Bytes bytes, uint32_t most = 4)
    {
        if (bytes.empty()) return bytes;
        for (uint32_t n = 1 + Below(most); n != 0; --n)
            bytes[Below(static_cast<uint32_t>(bytes.size()))] ^= static_cast<uint8_t>(1 + Below(255));
        return bytes;
    }

private:
    uint32_t mState;
};

// Bytes placed against a page that cannot be read or written, so that going one byte past them faults at once and at the
// same place on every run.
class Guarded {
public:
    // `atStart`: the bytes begin where the unreadable memory ends (128 KB of it, the farthest a RefPack reference
    // reaches), so that going before them faults too.
    explicit Guarded(const Bytes &bytes, bool atStart = false);
    explicit Guarded(size_t size, bool atStart = false) : Guarded(Bytes(size), atStart) {}
    ~Guarded();
    Guarded(const Guarded &) = delete;
    Guarded &operator=(const Guarded &) = delete;
    uint8_t *Data() const { return mData; }
    uint32_t Size() const { return mSize; }

private:
    uint8_t *mBase = nullptr;
    uint8_t *mData = nullptr;
    uint32_t mSize = 0;
};

// A file in memory. After `budget` bytes have been moved, every read and write fails: a disk that stops answering.
class FaultFile final : public ::cIGZFile {
public:
    explicit FaultFile(Bytes bytes = {}, uint64_t budget = ~0ull) : mBytes(std::move(bytes)), mBudget(budget) {}

    Bytes mBytes;
    uint64_t mBudget;
    uint32_t mPosition = 0;
    uint32_t mRefCount = 1;
    uint32_t mRefused = 0; // reads and writes that failed

    ifaces::cIGZFile *AsStream() { return reinterpret_cast<ifaces::cIGZFile *>(static_cast<::cIGZFile *>(this)); }

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++mRefCount; }
    uint32_t Release() override { return --mRefCount; }
    bool Open(uint32_t, uint32_t, uint32_t) override { return true; }
    bool IsOpen() const override { return true; }
    bool Close() override { return true; }
    int32_t Position() const override { return static_cast<int32_t>(mPosition); }
    uint32_t Length() override { return static_cast<uint32_t>(mBytes.size()); }
    bool SetLength(uint32_t length) override { return mBytes.resize(length), true; }
    int32_t SeekToBegin() override { return SeekToPosition(0); }
    int32_t SeekToEnd() override { return SeekToPosition(static_cast<int32_t>(mBytes.size())); }
    int32_t SeekToRelativePosition(int32_t offset) override { return SeekToPosition(Position() + offset); }
    int32_t SeekToPosition(int32_t position) override
    {
        mPosition = static_cast<uint32_t>(position < 0 ? 0 : position);
        return Position();
    }
    int32_t Seek(int32_t offset, uint32_t origin) override
    {
        const int32_t from = origin == 0 ? 0 : origin == 1 ? Position() : static_cast<int32_t>(mBytes.size());
        return SeekToPosition(from + offset);
    }
    bool Read(void *dst, uint32_t length) override
    {
        const uint32_t wanted = length;
        return ReadWithCount(dst, length) && length == wanted;
    }
    bool ReadWithCount(void *dst, uint32_t &length) override
    {
        if (length > mBudget) return ++mRefused, length = 0, false;
        const uint32_t size = static_cast<uint32_t>(mBytes.size());
        length = mPosition >= size ? 0 : length < size - mPosition ? length : size - mPosition;
        if (length != 0) std::memcpy(dst, mBytes.data() + mPosition, length);
        mPosition += length;
        mBudget -= length;
        return true;
    }
    bool Write(const void *src, uint32_t length) override { return WriteWithCount(src, length); }
    bool WriteWithCount(const void *src, uint32_t &length) override
    {
        if (length > mBudget) return ++mRefused, length = 0, false;
        if (mBytes.size() < mPosition + length) mBytes.resize(mPosition + length);
        if (length != 0) std::memcpy(mBytes.data() + mPosition, src, length);
        mPosition += length;
        mBudget -= length;
        return true;
    }
    bool Flush() override { return true; }
    bool SysFlush() override { return true; }
    bool Remove() override { return false; }
    bool Rename(const cIGZString &) override { return false; }
    bool Exists() override { return true; }
    bool Copy(const cIGZString &, uint8_t) override { return false; }
    bool Copy(const ::cIGZFile *, uint8_t) override { return false; }
    void GetPath(cIGZString &) const override {}
    const cIGZString *GetPath() const override { return nullptr; }
    const char *GetPathCStr() const override { return ""; }
    void SetPath(const cIGZString &) override {}
    void SetPath(const char *) override {}
    bool GetOpenModes(uint32_t *access, uint32_t *creation, uint32_t *sharing) const override
    {
        if (access) *access = 1; // reading
        if (creation) *creation = 0;
        if (sharing) *sharing = 0;
        return true;
    }
    uintptr_t GetBuffering(int32_t *, int32_t *) const override { return 0; }
    bool SetBuffering(int32_t, int32_t) override { return true; }
};

// A file of our own in the system's temporary folder, removed at the end of the scope.
class TempFile {
public:
    explicit TempFile(const char *extension);
    ~TempFile();
    TempFile(const TempFile &) = delete;
    TempFile &operator=(const TempFile &) = delete;
    std::string Path() const { return mPath.string(); }
    Bytes Read() const;
    void Write(const Bytes &bytes) const;

private:
    std::filesystem::path mPath;
};

// How many of the temporary files of this run are still there.
size_t TempFilesLeft();

} // namespace golden::fuzz
