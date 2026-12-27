#pragma once
// Fixture of the cSLToken* tests (tests/sl_token_*.cpp, lane 261215d): the serial record the token classes read and write,
// the three ways each function is run, and the stand-ins over the image's CRT.
//
// Every case runs on three sides with equal inputs: the image's functions (by RVA) on an object the image's constructor
// made, our hook adapters on an object of ours, and our own vtable's slots on another one. The fake record logs every
// call with its value, so the order and the width of all accesses are compared along with the bytes.
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "game/game.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistDBSerialRecord.h"
#include "gz/cIGZPersistTokenRecord.h"
#include "rz/cRZString.h"
#include "shape.h"
#include "vt_pairs.h"

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <type_traits>
#include <vector>

namespace slfx {

enum Side { kImage, kAdapter, kSlots, kSideCount };
inline const char *const kSideNames[kSideCount] = {"original", "adapter", "our slot"};

#define SL_CHECK(cond)                                                                                                 \
    do {                                                                                                               \
        ++ctx.cases;                                                                                                   \
        if (!(cond)) ctx.Fail("%s:%d: check failed: %s", __FILE__, __LINE__, #cond);                                   \
    } while (0)

// The function to call on `side`: the image's, our adapter, or what our vtable has in `slot` (all take ecx and the stack
// only, so a slot can be called as the adapter's type). A helper without a slot passes -1 and runs the adapter twice.
template <class Fn> Fn Pick(difftest::Context &ctx, Side side, uint32_t rva, Fn adapter, const void *ourTable, int slot)
{
    if (side == kImage) return ctx.Original<Fn>(rva);
    if (side == kSlots && slot >= 0) return reinterpret_cast<Fn>(static_cast<void *const *>(ourTable)[slot]);
    return adapter;
}

// The image's table has `rva` in `slot`.
inline bool HasSlot(uint32_t table, int slot, uint32_t rva)
{
    return GameAddress<const void *>(table)[slot] == GameAddress<const void>(rva);
}

// ---- the trace of one side ----

struct Trace {
    std::string text;

    void Add(const char *fmt, ...)
    {
        difftest::NotCounted bookkeeping;
        char line[1200];
        va_list args;
        va_start(args, fmt);
        std::vsnprintf(line, sizeof(line), fmt, args);
        va_end(args);
        text += line;
        text += '\n';
    }
    void AddBytes(const char *what, const void *data, size_t size)
    {
        difftest::NotCounted bookkeeping;
        text += what;
        char hex[4];
        for (size_t i = 0; i < size; ++i) {
            std::snprintf(hex, sizeof(hex), " %02x", static_cast<const uint8_t *>(data)[i]);
            text += hex;
        }
        text += '\n';
    }
    void AddString(const char *what, const cRZString &value) { AddBytes(what, value.mString.data(), value.mString.size()); }
    template <class T> void AddValue(const char *what, const T &value)
    {
        if constexpr (std::is_same_v<T, cRZString>)
            AddString(what, value);
        else
            AddBytes(what, &value, sizeof(value));
    }
};

// The first line in which two traces differ, for the failure report.
inline std::string FirstDifference(const std::string &a, const std::string &b)
{
    size_t at = 0;
    while (at < a.size() && at < b.size() && a[at] == b[at]) ++at;
    const auto line = [at](const std::string &s) {
        const size_t start = at == 0 ? 0 : s.rfind('\n', at - 1) + 1; // npos + 1 is 0
        return s.substr(start, s.find('\n', start) - start).substr(0, 150);
    };
    return "'" + line(a) + "' / '" + line(b) + "'";
}

inline void Compare(difftest::Context &ctx, const char *what, const Trace (&trace)[kSideCount])
{
    for (int side = kAdapter; side < kSideCount; ++side) {
        ++ctx.cases;
        if (trace[side].text != trace[kImage].text)
            ctx.Fail("%s, original / %s: %s", what, kSideNames[side],
                     FirstDifference(trace[kImage].text, trace[side].text).c_str());
    }
}

// ---- the serial record ----

class FakeDBRecord : public cIGZPersistDBRecord {
public:
    explicit FakeDBRecord(Trace *trace) : mTrace(trace) {}

    bool QueryInterface(uint32_t, void **) override { return Unexpected("QueryInterface"); }
    uint32_t AddRef() override { return Unexpected("AddRef"); }
    uint32_t Release() override { return Unexpected("Release"); }
    const cGZPersistResourceKey &GetKey() const override
    {
        mTrace->Add("db.GetKey");
        return mKey;
    }
    void SetKey(const cGZPersistResourceKey &) override { Unexpected("SetKey"); }
    uint32_t GetAccessFlags() const override { return Unexpected("GetAccessFlags"); }
    bool Close() override { return Unexpected("Close"); }
    bool Abort() override { return Unexpected("Abort"); }
    uint32_t ReadBytes(void *, uint32_t) override { return Unexpected("ReadBytes"); }
    uint32_t WriteBytes(const void *, uint32_t) override { return Unexpected("WriteBytes"); }
    uint32_t GetSize() override { return Unexpected("GetSize"); }
    bool SetSize(uint32_t) override { return Unexpected("SetSize"); }
    uint32_t GetPosition() override { return Unexpected("GetPosition"); }
    bool SeekAbsolute(uint32_t) override { return Unexpected("SeekAbsolute"); }
    bool SeekRelative(int32_t) override { return Unexpected("SeekRelative"); }
    bool QueryChild(uint32_t, void **) override { return Unexpected("QueryChild"); }
    void SetChild(cIGZUnknown *) override { Unexpected("SetChild"); }
    bool TestHighFlags(uint8_t) override { return Unexpected("TestHighFlags"); }
    void SetHighFlags(uint8_t, bool) override { Unexpected("SetHighFlags"); }

    cGZPersistResourceKey mKey = {};

private:
    bool Unexpected(const char *what) const
    {
        mTrace->Add("db: unexpected %s", what);
        return false;
    }
    Trace *mTrace;
};

// A serial record over a byte vector. A read past the end fails without storing anything, and so does the access that
// `mFailAt` counts down to (1: the next one). GetSize is not logged: the original asks for it once more when a record
// that could not take its type id is closed (0x9bc0a0), which nobody can observe in the game's records.
class FakeRecord : public cIGZPersistDBSerialRecord {
public:
    explicit FakeRecord(Trace *trace) : mDB(trace), mTrace(trace) {}

    std::vector<uint8_t> mData;
    uint32_t mPosition = 0;
    uint32_t mRefs = 1;
    int mFailAt = 0;
    uint8_t mLastByte = 0; // of the last raw read
    uint32_t mRawReads = 0;
    FakeDBRecord mDB;

    bool QueryInterface(uint32_t, void **) override { return Unexpected("QueryInterface"); }
    uint32_t AddRef() override
    {
        mTrace->Add("AddRef");
        return ++mRefs;
    }
    uint32_t Release() override
    {
        mTrace->Add("Release");
        return --mRefs;
    }
    cIGZPersistDBRecord *AsPersistDBRecord() override
    {
        mTrace->Add("AsPersistDBRecord");
        return &mDB;
    }

    bool GetFieldUint8(uint8_t *dst) override { return Get("u8", dst); }
    bool GetFieldSint8(int8_t *dst) override { return Get("s8", dst); }
    bool GetFieldUint16(uint16_t *dst) override { return Get("u16", dst); }
    bool GetFieldSint16(int16_t *dst) override { return Get("s16", dst); }
    bool GetFieldUint32(uint32_t *dst) override { return Get("u32", dst); }
    bool GetFieldSint32(int32_t *dst) override { return Get("s32", dst); }
    bool GetFieldUint64(uint64_t *dst) override { return Get("u64", dst); }
    bool GetFieldSint64(int64_t *dst) override { return Get("s64", dst); }
    bool GetFieldFloat32(float *dst) override { return Get("f32", dst); }
    bool GetFieldFloat64(double *dst) override { return Get("f64", dst); }
    bool GetFieldString(cIGZString *dst) override
    {
        uint32_t length = 0;
        if (Failing("get string") || !Take(&length, 4) || length > mData.size() - mPosition) return Short("string");
        dst->FromChar(reinterpret_cast<const char *>(mData.data()) + mPosition, length);
        mPosition += length;
        mTrace->Add("get string %u", length);
        return true;
    }
    bool GetFieldResKey(cGZPersistResourceKey *dst) override
    {
        uint32_t words[3];
        if (Failing("get key") || !Take(words, sizeof(words))) return Short("key");
        dst->type = words[0];
        dst->group = words[1];
        dst->instance = words[2];
        mTrace->Add("get key %x %x %x", words[0], words[1], words[2]);
        return true;
    }
    bool GetFieldVoid(void *dst, uint32_t size) override
    {
        if (Failing("get raw") || !Take(dst, size)) return Short("raw");
        mLastByte = static_cast<const uint8_t *>(dst)[size - 1];
        ++mRawReads;
        mTrace->AddBytes("get raw", dst, size);
        return true;
    }

    bool SetFieldUint8(uint8_t value) override { return Put("u8", value); }
    bool SetFieldSint8(int8_t value) override { return Put("s8", value); }
    bool SetFieldUint16(uint16_t value) override { return Put("u16", value); }
    bool SetFieldSint16(int16_t value) override { return Put("s16", value); }
    bool SetFieldUint32(uint32_t value) override { return Put("u32", value); }
    bool SetFieldSint32(int32_t value) override { return Put("s32", value); }
    bool SetFieldUint64(uint64_t value) override { return Put("u64", value); }
    bool SetFieldSint64(int64_t value) override { return Put("s64", value); }
    bool SetFieldFloat32(float value) override { return Put("f32", value); }
    bool SetFieldFloat64(double value) override { return Put("f64", value); }
    bool SetFieldString(const cIGZString *value) override
    {
        const uint32_t length = value->Strlen();
        mTrace->AddBytes("set string", value->Data(), length);
        if (Failing("set string")) return false;
        Append(&length, 4);
        Append(value->Data(), length);
        return true;
    }
    bool SetFieldResKey(const cGZPersistResourceKey *key) override
    {
        mTrace->Add("set key %x %x %x", key->type, key->group, key->instance);
        if (Failing("set key")) return false;
        Append(key, 12);
        return true;
    }
    bool SetFieldVoid(const void *src, uint32_t size) override
    {
        mTrace->AddBytes("set raw", src, size);
        if (Failing("set raw")) return false;
        Append(src, size);
        return true;
    }
    uint32_t GetSize() override { return static_cast<uint32_t>(mData.size()); }

    // Nothing in the family uses these.
    bool GetFieldUint8Array(uint8_t *, uint32_t) override { return Unexpected("GetFieldUint8Array"); }
    bool GetFieldSint8Array(int8_t *, uint32_t) override { return Unexpected("GetFieldSint8Array"); }
    bool GetFieldUint16Array(uint16_t *, uint32_t) override { return Unexpected("GetFieldUint16Array"); }
    bool GetFieldSint16Array(int16_t *, uint32_t) override { return Unexpected("GetFieldSint16Array"); }
    bool GetFieldUint32Array(uint32_t *, uint32_t) override { return Unexpected("GetFieldUint32Array"); }
    bool GetFieldSint32Array(int32_t *, uint32_t) override { return Unexpected("GetFieldSint32Array"); }
    bool GetFieldUint64Array(uint64_t *, uint32_t) override { return Unexpected("GetFieldUint64Array"); }
    bool GetFieldSint64Array(int64_t *, uint32_t) override { return Unexpected("GetFieldSint64Array"); }
    bool GetFieldFloat32Array(float *, uint32_t) override { return Unexpected("GetFieldFloat32Array"); }
    bool GetFieldFloat64Array(double *, uint32_t) override { return Unexpected("GetFieldFloat64Array"); }
    bool GetFieldVariant(cRZVariant **) override { return Unexpected("GetFieldVariant"); }
    bool SetFieldUint8Array(const uint8_t *, uint32_t) override { return Unexpected("SetFieldUint8Array"); }
    bool SetFieldSint8Array(const int8_t *, uint32_t) override { return Unexpected("SetFieldSint8Array"); }
    bool SetFieldUint16Array(const uint16_t *, uint32_t) override { return Unexpected("SetFieldUint16Array"); }
    bool SetFieldSint16Array(const int16_t *, uint32_t) override { return Unexpected("SetFieldSint16Array"); }
    bool SetFieldUint32Array(const uint32_t *, uint32_t) override { return Unexpected("SetFieldUint32Array"); }
    bool SetFieldSint32Array(const int32_t *, uint32_t) override { return Unexpected("SetFieldSint32Array"); }
    bool SetFieldUint64Array(const uint64_t *, uint32_t) override { return Unexpected("SetFieldUint64Array"); }
    bool SetFieldSint64Array(const int64_t *, uint32_t) override { return Unexpected("SetFieldSint64Array"); }
    bool SetFieldFloat32Array(const float *, uint32_t) override { return Unexpected("SetFieldFloat32Array"); }
    bool SetFieldFloat64Array(const double *, uint32_t) override { return Unexpected("SetFieldFloat64Array"); }
    bool SetFieldVariant(const cRZVariant *) override { return Unexpected("SetFieldVariant"); }
    bool SetSize(uint32_t) override { return Unexpected("SetSize"); }
    uint32_t GetPosition() override { return Unexpected("GetPosition"); }
    bool SeekAbsolute(uint32_t) override { return Unexpected("SeekAbsolute"); }
    bool SeekRelative(int32_t) override { return Unexpected("SeekRelative"); }
    bool GetFieldBlob(void *, uint32_t, uint32_t) override { return Unexpected("GetFieldBlob"); }
    bool SetFieldBlob(const void *, uint32_t, uint32_t) override { return Unexpected("SetFieldBlob"); }
    cIGZOStream *SetFieldStringThenOStream(const cIGZString *) override { return Unexpected("OStream"), nullptr; }
    cIGZOStream *GetOStream(uint32_t) override { return Unexpected("GetOStream"), nullptr; }
    cIGZIStream *GetFieldStringThenIStream(cIGZString *) override { return Unexpected("IStream"), nullptr; }

private:
    bool Unexpected(const char *what)
    {
        mTrace->Add("unexpected %s", what);
        return false;
    }
    bool Short(const char *what)
    {
        mTrace->Add("no %s", what);
        return false;
    }
    bool Failing(const char *what)
    {
        if (mFailAt == 0 || --mFailAt != 0) return false;
        mTrace->Add("%s fails", what);
        return true;
    }
    bool Take(void *dst, uint32_t size)
    {
        if (size > mData.size() - mPosition) return false;
        std::memcpy(dst, mData.data() + mPosition, size);
        mPosition += size;
        return true;
    }
    void Append(const void *src, uint32_t size)
    {
        difftest::NotCounted bookkeeping;
        const auto *const bytes = static_cast<const uint8_t *>(src);
        mData.insert(mData.end(), bytes, bytes + size);
    }
    template <class T> bool Get(const char *what, T *dst)
    {
        if (Failing(what) || !Take(dst, sizeof(T))) return Short(what);
        mTrace->Add("get %s", what);
        mTrace->AddBytes(" ", dst, sizeof(T));
        return true;
    }
    template <class T> bool Put(const char *what, T value)
    {
        mTrace->Add("set %s", what);
        mTrace->AddBytes(" ", &value, sizeof(T));
        if (Failing(what)) return false;
        Append(&value, sizeof(T));
        return true;
    }

    Trace *mTrace;
};

// ---- the image's CRT ----
//
// Library code of the image that cannot run in the mapped, uninitialised image, replaced for the image's side only by the
// same functions of our CRT; what the codecs pass to it and do with the results stays the original's.
// sscanf (0x242ec5) and cRZString::Sprintf (0x1ad6f7) reach locale data the image's start-up would have made. The image's
// array new (0x8252b1) is stood in for so that its blocks start out as zeros: the original leaves a new token's numbers
// uninitialised, ours makes them 0, and no caller can rely on the difference.
struct Crt {
    static int __cdecl Scan(const char *text, const char *format, ...)
    {
        va_list args;
        va_start(args, format);
        const int fields = std::vsscanf(text, format, args);
        va_end(args);
        return fields;
    }
    static cRZString *__cdecl Print(cRZString *self, const char *format, ...)
    {
        char text[2048];
        va_list args;
        va_start(args, format);
        std::vsnprintf(text, sizeof(text), format, args);
        va_end(args);
        self->FromChar(text);
        return self;
    }
    static void *__cdecl NewZeroed(size_t size) { return std::calloc(size ? size : 1, 1); }

    shape::CodePatch scan{0x242ec5, shape::CodeOf(&Scan)};
    shape::CodePatch newArray{0x8252b1, shape::CodeOf(&NewZeroed)};
    shape::StandIn print{0x1ad6f7, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &Print};
};

// ---- random values ----

struct Random {
    std::mt19937 engine;
    explicit Random(uint32_t seed) : engine(seed) {}

    uint32_t operator()() { return engine(); }
    uint32_t Below(uint32_t n) { return engine() % n; }
    void Fill(void *data, size_t size)
    {
        for (size_t i = 0; i < size; ++i) static_cast<uint8_t *>(data)[i] = static_cast<uint8_t>(engine() >> 11);
    }
    // `length` characters with no NUL, or (binary) any bytes.
    std::string Text(uint32_t length, bool binary = false)
    {
        std::string text(length, ' ');
        for (char &c : text) c = binary && Below(6) == 0 ? '\0' : static_cast<char>(33 + Below(94));
        return text;
    }
    // Short and long ones: on both sides of the string's own buffer.
    uint32_t Length() { return Below(4) == 0 ? 14 + Below(30) : Below(12); }
};

// A value of each of the token types, to pass in or to be overwritten.
template <class T> struct Value {
    T value;
    explicit Value(Random &random) { random.Fill(&value, sizeof(value)); }
};
template <> struct Value<cRZString> {
    cRZString value;
    explicit Value(Random &random)
    {
        const std::string text = random.Text(random.Length(), true);
        value.FromChar(text.data(), static_cast<uint32_t>(text.size()));
    }
};
// Finite, and of the sizes that a token holds.
template <> inline Value<float>::Value(Random &random)
{
    const int32_t whole = static_cast<int32_t>(random());
    value = random.Below(5) == 0 ? static_cast<float>(whole) * 1.0e20f : static_cast<float>(whole) / 4096.0f;
}
template <> inline Value<double>::Value(Random &random)
{
    const int32_t whole = static_cast<int32_t>(random());
    value = random.Below(5) == 0 ? whole * 1.0e200 : whole / 4096.0;
}

} // namespace slfx
