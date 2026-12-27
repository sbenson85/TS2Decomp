#pragma once
// The golden suite's harness (standalone/tests/golden_audio.cpp): each case prints one [PASS] or [FAIL] line, with what
// differed on the lines before it, so that a changed golden value can be read off the output.
#include "audio/cTSAudioResourceMemory.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace golden {

inline int gFailed, gPassed, gChecksFailed;

inline void Fail(const char *what, unsigned long long got, unsigned long long expected)
{
    ++gChecksFailed;
    std::printf("    %s: got 0x%llx, expected 0x%llx\n", what, got, expected);
}

inline void Check(bool ok, const char *what)
{
    if (ok) return;
    ++gChecksFailed;
    std::printf("    failed: %s\n", what);
}

template <class A, class B> void Equal(const char *what, A got, B expected)
{
    if (static_cast<unsigned long long>(got) != static_cast<unsigned long long>(expected))
        Fail(what, static_cast<unsigned long long>(got), static_cast<unsigned long long>(expected));
}

inline void Text(const char *what, const char *got, const char *expected)
{
    if (std::strcmp(got, expected) == 0) return;
    ++gChecksFailed;
    std::printf("    %s: got \"%s\", expected \"%s\"\n", what, got, expected);
}

inline void Run(const char *name, void (*test)())
{
    gChecksFailed = 0;
    test();
    std::printf("[%s] %s\n", gChecksFailed ? "FAIL" : "PASS", name);
    ++(gChecksFailed ? gFailed : gPassed);
    std::fflush(stdout);
}

// FNV-1a.
inline uint64_t Digest(const void *data, size_t size, uint64_t hash = 0xcbf29ce484222325ull)
{
    const auto *bytes = static_cast<const uint8_t *>(data);
    for (size_t i = 0; i < size; ++i) hash = (hash ^ bytes[i]) * 0x100000001b3ull;
    return hash;
}
template <class T> uint64_t Digest(const std::vector<T> &values) { return Digest(values.data(), values.size() * sizeof(T)); }

inline uint32_t Bits(float value)
{
    uint32_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}

// A record in memory, to read a sound or a text from, or to write it to. The test holds one reference.
class Tape : public cTSAudioResourceMemorySerialRecord {
public:
    explicit Tape(std::vector<uint8_t> bytes = {}) : cTSAudioResourceMemorySerialRecord(nullptr), mBytes(std::move(bytes))
    {
        AddRef();
    }
    bool GetFieldVoid(void *out, uint32_t size) override
    {
        if (size > mBytes.size() - mAt) return false;
        if (size) std::memcpy(out, mBytes.data() + mAt, size);
        mAt += size;
        return true;
    }
    bool SetFieldVoid(const void *data, uint32_t size) override
    {
        const auto *bytes = static_cast<const uint8_t *>(data);
        mBytes.insert(mBytes.end(), bytes, bytes + size);
        return true;
    }
    uint32_t GetSize() override { return static_cast<uint32_t>(mBytes.size()); }
    uint32_t GetPosition() override { return static_cast<uint32_t>(mAt); }
    bool SeekAbsolute(uint32_t position) override
    {
        if (position > mBytes.size()) return false;
        mAt = position;
        return true;
    }
    bool Close() override
    {
        ++mClosed;
        return true;
    }
    cIGZIStream *In()
    {
        void *stream = nullptr;
        QueryInterface(0x051b11bd, &stream); // cIGZIStream
        Release();
        return static_cast<cIGZIStream *>(stream);
    }
    cIGZOStream *Out() { return GetOStream(0); }

    std::vector<uint8_t> mBytes;
    size_t mAt = 0;
    int mClosed = 0;
};

} // namespace golden
