#pragma once
// Shared by the tests of the Create-a-Sim data classes (cas_bin_info.cpp, cas_body_part_data.cpp,
// cas_body_part_data_factory.cpp, cas_locked_object_data.cpp).
//
// Each test runs the same steps on two objects: the image's, built by its original constructor and carrying the game's
// vtables, and ours, built by our constructor and carrying ours. A virtual function is called through the object's own
// vtable (CallSlot), so on the image's object that is the original at the RVA its slot holds (CheckSlots says which) and on
// ours a slot-order mistake calls the wrong function. Both sides log into svcfx's event log, by content.
//
// The streams and the persist record are C++ classes over the game's interfaces. They read and write as the real ones do on
// a complete record; a read past the end of the data is logged and fills zeros, and no test makes one.
#include "cas_logged_allocator.h"
#include "difftest.h"
#include "logging_property_set.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "cas/cTSCASBodyPartSystemTypes.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZIStream.h"
#include "gz/cIGZOStream.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZString.h"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <vector>

namespace casdata {

using svcfx::Blob;
using svcfx::Ev;

// What the image's code and ours share: the allocator service (its blocks logged) and operator new.
struct Heap {
    castest::LoggedAllocator service;
    propfx::ImageHeap image;
    explicit Heap(difftest::Context &ctx) : service(ctx) {}
};

// Slot `slot` of the vtable `face` carries.
template <class R, class... A> R CallSlot(void *face, unsigned slot, A... args)
{
    using Fn = R(__thiscall *)(void *, A...);
    return (*static_cast<Fn *const *>(face))[slot](face, args...);
}

struct SlotRva {
    unsigned slot;
    uint32_t rva;
};
// The game's vtable holds these functions in these slots: what CallSlot runs on the image's object.
template <size_t N> void CheckSlots(difftest::Context &ctx, uint32_t vtable, const SlotRva (&slots)[N])
{
    for (const SlotRva &s : slots) {
        ++ctx.cases;
        if (shape::GameVTable(vtable)[s.slot] != GameAddress<void>(s.rva))
            ctx.Fail("vtable %#x slot %u is not %#x", vtable, s.slot, s.rva);
    }
}

// Runs `run(side)` for the image's side (0) and ours (1) and compares what they logged, and that neither left a block behind.
template <class Run> void Compare(difftest::Context &ctx, const char *what, uint32_t seed, Run &&run)
{
    Blob log[2];
    for (int side = 0; side < 2; ++side) {
        ctx.Mark(side ? "ours" : "image");
        svcfx::ResetAll();
        castest::LoggedAllocator::log.clear();
        const long long left = castest::BlocksOf([&] { run(side); });
        svcfx::CaptureFakes(svcfx::gEv);
        log[side] = svcfx::gEv;
        if (left != 0) ctx.Fail("%s seed %u: side %d leaves %lld heap blocks", what, seed, side, left);
        if (!castest::LoggedAllocator::live.empty())
            ctx.Fail("%s seed %u: side %d leaves %u service blocks", what, seed, side,
                     unsigned(castest::LoggedAllocator::live.size()));
        castest::LoggedAllocator::live.clear();
    }
    svcfx::Same(ctx, log[0], log[1], what, seed);
}

[[noreturn]] inline void Unexpected(const char *what)
{
    std::fprintf(stderr, "cas_data_fixture.h: an unexpected call: %s\n", what);
    std::abort();
}

// ---- logging ----

inline void LogKey(const cGZPersistResourceKey &key)
{
    Ev(key.type);
    Ev(key.group);
    Ev(key.instance);
    Ev(key.resource);
}
inline void LogPoints(const nTSCASCore::PartPointVector &points)
{
    Ev(uint32_t(points.size()));
    Ev(uint32_t(points.capacity()));
    for (const nTSCASCore::PartPoint &point : points)
        for (const float f : point.mXyz) Ev(std::bit_cast<uint32_t>(f));
}
// Whether the object's word at `offset` is its class's vtable on that side.
inline void LogVTable(const void *object, uint32_t offset, int side, uint32_t vtable)
{
    Ev(vtpair::IsTableOf(shape::Word(object, offset), side ? vtpair::Side::Ours : vtpair::Side::Original, vtable));
}

inline cGZPersistResourceKey RandomKey(std::mt19937 &rng)
{
    cGZPersistResourceKey key{};
    key.type = rng();
    key.group = rng();
    key.instance = rng();
    key.resource = rng();
    return key;
}

// ---- streams ----

enum : uint32_t { evGet = 0x1000, evSet = 0x2000, evRef = 0x3000, evQuery = 0x4000 };

// The reference count and QueryInterface of a fake that answers one interface id.
template <class Interface, uint32_t kIid> class Counted : public Interface {
public:
    bool answers = true;
    int refs = 0;
    bool QueryInterface(uint32_t riid, void **out) override
    {
        Ev(evQuery);
        Ev(riid);
        if (!answers || riid != kIid) return false;
        *out = static_cast<Interface *>(this);
        ++refs;
        return true;
    }
    uint32_t AddRef() override { return uint32_t(++refs); }
    uint32_t Release() override { return uint32_t(--refs); }
};

class InStream : public Counted<cIGZIStream, 0x051b11bd> {
public:
    std::vector<uint8_t> bytes;
    size_t at = 0;

    template <class T> InStream &Put(T value)
    {
        const auto *const raw = reinterpret_cast<const uint8_t *>(&value);
        bytes.insert(bytes.end(), raw, raw + sizeof(T));
        return *this;
    }
    InStream &PutText(const char *text)
    {
        Put(uint32_t(std::strlen(text)));
        bytes.insert(bytes.end(), text, text + std::strlen(text));
        return *this;
    }

    bool GetUint16(uint16_t *value) override { return Take(evGet + 7, value, sizeof(*value)); }
    bool GetUint32(uint32_t *value) override { return Take(evGet + 9, value, sizeof(*value)); }
    bool GetFloat32(float *value) override { return Take(evGet + 12, value, sizeof(*value)); }
    uint8_t GetGZStr(cIGZString *text) override
    {
        uint32_t length = 0;
        Take(evGet + 15, &length, sizeof(length));
        text->FromChar(reinterpret_cast<const char *>(bytes.data() + at), length);
        at += length;
        return true;
    }
    uint32_t GetVoid(void *data, uint32_t size) override
    {
        Ev(size);
        return Take(evGet + 17, data, size);
    }

    uint32_t Skip(uint32_t) override { Unexpected("Skip"); }
    bool GetSint8(int8_t *) override { Unexpected("GetSint8"); }
    bool GetUint8(uint8_t *) override { Unexpected("GetUint8"); }
    bool GetSint16(int16_t *) override { Unexpected("GetSint16"); }
    bool GetSint32(int32_t *) override { Unexpected("GetSint32"); }
    bool GetSint64(int64_t *) override { Unexpected("GetSint64"); }
    bool GetUint64(uint64_t *) override { Unexpected("GetUint64"); }
    bool GetFloat64(double *) override { Unexpected("GetFloat64"); }
    uint8_t GetRZCharStr(char *, uint32_t) override { Unexpected("GetRZCharStr"); }
    uint32_t GetGZSerializable(cIGZSerializable *) override { Unexpected("GetGZSerializable"); }
    uint32_t GetError() override { Unexpected("GetError"); }
    void *SetOwner(cIGZVariant *) override { Unexpected("SetOwner"); }
    cIGZVariant *GetOwner() override { Unexpected("GetOwner"); }
    bool SetByteOrder(uint32_t) override { Unexpected("SetByteOrder"); }
    bool Reset() override { Unexpected("Reset"); }

private:
    bool Take(uint32_t event, void *out, size_t size)
    {
        Ev(event);
        if (at + size > bytes.size()) {
            Ev(0xdead);
            std::memset(out, 0, size);
            return false;
        }
        if (size) std::memcpy(out, bytes.data() + at, size);
        at += size;
        return true;
    }
};

class OutStream : public Counted<cIGZOStream, 0xc51b11cb> {
public:
    uint32_t SetUint16(uint16_t value) override { return Log(evSet + 7, value); }
    uint32_t SetUint32(uint32_t value) override { return Log(evSet + 9, value); }
    uint32_t SetFloat32(float value) override { return Log(evSet + 12, std::bit_cast<uint32_t>(value)); }
    uint32_t SetGZStr(const cIGZString *text) override
    {
        Ev(evSet + 15);
        propfx::LogText(text->ToChar());
        return 1;
    }
    uint32_t SetVoid(const void *data, uint32_t size) override
    {
        Log(evSet + 17, size);
        for (uint32_t i = 0; i < size; ++i) Ev(static_cast<const uint8_t *>(data)[i]);
        return 1;
    }

    uint32_t Flush() override { Unexpected("Flush"); }
    uint32_t SetSint8(int8_t) override { Unexpected("SetSint8"); }
    uint32_t SetUint8(uint8_t) override { Unexpected("SetUint8"); }
    uint32_t SetSint16(int16_t) override { Unexpected("SetSint16"); }
    uint32_t SetSint32(int32_t) override { Unexpected("SetSint32"); }
    uint32_t SetSint64(int64_t) override { Unexpected("SetSint64"); }
    uint32_t SetUint64(uint64_t) override { Unexpected("SetUint64"); }
    uint32_t SetFloat64(double) override { Unexpected("SetFloat64"); }
    uint8_t SetRZCharStr(const char *) override { Unexpected("SetRZCharStr"); }
    uint32_t SetGZSerializable(cIGZSerializable *) override { Unexpected("SetGZSerializable"); }
    uint32_t GetError() override { Unexpected("GetError"); }
    void *SetOwner(cIGZVariant *) override { Unexpected("SetOwner"); }
    cIGZVariant *GetOwner() override { Unexpected("GetOwner"); }
    bool SetByteOrder(uint32_t) override { Unexpected("SetByteOrder"); }
    bool Reset() override { Unexpected("Reset"); }

private:
    static uint32_t Log(uint32_t event, uint32_t value)
    {
        Ev(event);
        Ev(value);
        return 1;
    }
};

// A persist record: its key, and the stream it is read or written through (null: it has none).
class Record : public cIGZPersistDBRecord {
public:
    cGZPersistResourceKey key{};
    cIGZUnknown *stream = nullptr;

    bool QueryInterface(uint32_t riid, void **out) override { return stream && stream->QueryInterface(riid, out); }
    const cGZPersistResourceKey &GetKey() const override { return key; }

    uint32_t AddRef() override { Unexpected("AddRef"); }
    uint32_t Release() override { Unexpected("Release"); }
    void SetKey(const cGZPersistResourceKey &) override { Unexpected("SetKey"); }
    uint32_t GetAccessFlags() const override { Unexpected("GetAccessFlags"); }
    bool Close() override { Unexpected("Close"); }
    bool Abort() override { Unexpected("Abort"); }
    uint32_t ReadBytes(void *, uint32_t) override { Unexpected("ReadBytes"); }
    uint32_t WriteBytes(const void *, uint32_t) override { Unexpected("WriteBytes"); }
    uint32_t GetSize() override { Unexpected("GetSize"); }
    bool SetSize(uint32_t) override { Unexpected("SetSize"); }
    uint32_t GetPosition() override { Unexpected("GetPosition"); }
    bool SeekAbsolute(uint32_t) override { Unexpected("SeekAbsolute"); }
    bool SeekRelative(int32_t) override { Unexpected("SeekRelative"); }
    bool QueryChild(uint32_t, void **) override { Unexpected("QueryChild"); }
    void SetChild(cIGZUnknown *) override { Unexpected("SetChild"); }
    bool TestHighFlags(uint8_t) override { Unexpected("TestHighFlags"); }
    void SetHighFlags(uint8_t, bool) override { Unexpected("SetHighFlags"); }
};

} // namespace casdata
