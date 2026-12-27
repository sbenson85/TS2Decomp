#pragma once
// Scripted stream fakes for differential tests of Read / Write members (lane 261219p: cEdithObjectFunction,
// cEdithObjectFunctionTable, cTSBehaviorConstants).
//
// Both sides are handed the same kind of fake and compared by what they log: every Set* call logs its tag and value, every
// Get* call logs its tag and writes the next word of the script (so a read that takes a different number or width of values
// shows). GetError answers the drawn word. A slot the classes never use logs 0xdead and answers zero, so a call into it is
// a difference. The fakes are real C++ classes over the interfaces (src/ifaces/ generated into build/generated/ifaces/):
// the callee reaches them through their compiler-emitted vtables, with no assumption about slot numbers.
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"

#include <cstdint>
#include <cstring>
#include <vector>

namespace streamfx {

enum : uint32_t {
    tagSetUint8 = 0x5100,
    tagSetSint16,
    tagSetSint32,
    tagSetVoid,
    tagGetSint16,
    tagGetSint32,
    tagGetVoid,
    tagSkip,
    tagError,
    tagOther = 0xdead,
};

class OutStream final : public ifaces::cIGZOStream {
public:
    std::vector<uint32_t> log;
    uint8_t errorAnswer = 0;

    bool QueryInterface(uint32_t, void *) override { return Other(); }
    uint32_t AddRef() override { return Other(); }
    uint32_t Release() override { return Other(); }
    void Flush() override { Other(); }
    uint8_t SetSint8(int8_t) override { return Other(); }
    uint8_t SetUint8(uint8_t value) override { return Log(tagSetUint8, value); }
    uint8_t SetSint16(int16_t value) override { return Log(tagSetSint16, uint16_t(value)); }
    uint8_t SetUint16(uint16_t) override { return Other(); }
    uint8_t SetSint32(int32_t value) override { return Log(tagSetSint32, uint32_t(value)); }
    uint8_t SetUint32(uint32_t) override { return Other(); }
    uint8_t SetSint64(int64_t) override { return Other(); }
    uint8_t SetUint64(uint64_t) override { return Other(); }
    uint8_t SetFloat32(float) override { return Other(); }
    uint8_t SetFloat64(double) override { return Other(); }
    uint8_t SetRZCharStr(const char *) override { return Other(); }
    uint8_t SetGZStr(void *) override { return Other(); }
    uint32_t SetGZSerializable(void *) override { return Other(); }
    uint32_t SetVoid(const void *data, uint32_t size) override
    {
        log.push_back(tagSetVoid);
        log.push_back(size);
        const auto *bytes = static_cast<const uint8_t *>(data);
        for (uint32_t i = 0; i < size && i < 0x100; ++i) log.push_back(bytes[i]);
        return 1;
    }
    uint8_t GetError() override
    {
        log.push_back(tagError);
        return errorAnswer;
    }
    void *SetMetadata(void *) override { return reinterpret_cast<void *>(Other()); }
    void *GetMetadata() override { return reinterpret_cast<void *>(Other()); }
    void *DeletingDestructor(uint32_t) override { return reinterpret_cast<void *>(Other()); }
    bool SetByteOrder(uint32_t) override { return Other(); }
    bool Reset() override { return Other(); }

private:
    uint8_t Log(uint32_t tag, uint32_t value)
    {
        log.push_back(tag);
        log.push_back(value);
        return 1;
    }
    uint32_t Other()
    {
        log.push_back(tagOther);
        return 0;
    }
};

class InStream final : public ifaces::cIGZIStream {
public:
    std::vector<uint32_t> log;
    std::vector<uint32_t> script; // the words handed out in order (0 past the end)
    size_t next = 0;
    uint8_t errorAnswer = 0;

    uint32_t Word() { return next < script.size() ? script[next++] : (++next, 0u); }

    bool QueryInterface(uint32_t, void *) override { return Other(); }
    uint32_t AddRef() override { return Other(); }
    uint32_t Release() override { return Other(); }
    uint32_t Skip(uint32_t count) override
    {
        log.push_back(tagSkip);
        log.push_back(count);
        return count;
    }
    bool GetSint8(void *) override { return Other(); }
    uint8_t GetUint8(uint8_t *) override { return Other(); }
    uint8_t GetSint16(int16_t *out) override
    {
        const uint32_t w = Word();
        *out = int16_t(w);
        log.push_back(tagGetSint16);
        return 1;
    }
    uint8_t GetUint16(uint16_t *) override { return Other(); }
    uint8_t GetSint32(int32_t *out) override
    {
        const uint32_t w = Word();
        *out = int32_t(w);
        log.push_back(tagGetSint32);
        return 1;
    }
    uint8_t GetUint32(uint32_t *) override { return Other(); }
    bool GetSint64(void *) override { return Other(); }
    bool GetUint64(uint64_t *) override { return Other(); }
    uint8_t GetFloat32(float *) override { return Other(); }
    bool GetFloat64(void *) override { return Other(); }
    uint8_t GetRZCharStr(char *, uint32_t) override { return Other(); }
    bool GetGZStr(void *) override { return Other(); }
    uint32_t GetGZSerializable(void *) override { return Other(); }
    bool GetVoid(void *data, uint32_t size) override
    {
        log.push_back(tagGetVoid);
        log.push_back(size);
        auto *bytes = static_cast<uint8_t *>(data);
        for (uint32_t i = 0; i < size; ++i) bytes[i] = uint8_t(Word());
        return true;
    }
    uint8_t GetError() override
    {
        log.push_back(tagError);
        return errorAnswer;
    }
    void SetMetadata(void *) override { Other(); }
    void *GetMetadata() override { return reinterpret_cast<void *>(Other()); }
    void *DeletingDestructor(uint32_t) override { return reinterpret_cast<void *>(Other()); }
    bool SetByteOrder(uint32_t) override { return Other(); }
    bool Reset() override { return Other(); }

private:
    uint32_t Other()
    {
        log.push_back(tagOther);
        return 0;
    }
};

} // namespace streamfx
