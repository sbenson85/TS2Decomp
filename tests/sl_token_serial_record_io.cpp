// cSLTokenSerialRecordIO (vtable 0xe606ec) and cSLTokenSerialRecordIO_Text (0xe6075c): src/gz/cSLTokenSerialRecordIO.*
// (lane 261215d). Every slot and the three helpers behind them, against the image's, over a logging serial record
// (tests/sl_token_fx.h): results, outputs, the calls on the record with their values, the bytes written, the codec's
// position and the heap.
//
// Narrowed: the original's text reader looks at a character that no read has stored when the record has no more data
// (0x9baa80), and for the small integers (0x9bb1a0, 0x9bb1c0) it stores a number it never initialised when the token was
// not terminated: that stack slot holds the reader's own `this`, so the low byte or word of an address. Neither value
// means anything to a caller, so the text of a string that starts at the end and those numbers are not compared;
// the results, which are, do not depend on them.
#include "sl_token_fx.h"

#include "gz/cSLTokenSerialRecordIO.h"

#include <cmath>
#include <iterator>

using namespace slfx;

namespace {

using IO = cSLTokenSerialRecordIO;
using Text = cSLTokenSerialRecordIO_Text;
using Key = cGZPersistResourceKey;
using Def = cGZPersistTokenDef;

struct Binary {
    using Class = IO;
    using Adapters = cSLTokenSerialRecordIOAdapters;
    static constexpr const char *kName = "binary";
    static constexpr uint32_t kReadDef = 0x9bb8e0, kWriteDef = 0x9bcfb0;
    static constexpr uint32_t kRead[12] = {0x9bb020, 0x9bb040, 0x9bb000, 0x9bafe0, 0x9bb090, 0x9bb0b0,
                                           0x9bafa0, 0x9bafc0, 0x9baf60, 0x9baf80, 0x9baf20, 0x9baf40};
    static constexpr uint32_t kWrite[12] = {0x9bc300, 0x9bc310, 0x9bc2e0, 0x9bc2c0, 0x9bc320, 0x9bc340,
                                            0x9bc280, 0x9bc2a0, 0x9bc240, 0x9bc260, 0x9bc200, 0x9bc220};
};

struct Textual {
    using Class = Text;
    using Adapters = cSLTokenSerialRecordIO_TextAdapters;
    static constexpr const char *kName = "text";
    static constexpr uint32_t kReadDef = 0x9bb940, kWriteDef = 0x9bd000;
    static constexpr uint32_t kRead[12] = {0x9bb470, 0x9bb4d0, 0x9bb3a0, 0x9bb2c0, 0x9bb4e0, 0x9bb0b0,
                                           0x9bb1e0, 0x9bb2b0, 0x9bb1c0, 0x9bb1c0, 0x9bb1a0, 0x9bb1a0};
    static constexpr uint32_t kWrite[12] = {0x9bc9e0, 0x9bca40, 0x9bc910, 0x9bc840, 0x9bcb10, 0x9bcbe0,
                                            0x9bc6a0, 0x9bc770, 0x9bc500, 0x9bc5d0, 0x9bc360, 0x9bc430};
};

// The value types in slot order: Read in slots 2-13, Write in 15-26.
template <class T> constexpr int kIndex = -1;
template <> constexpr int kIndex<Key> = 0;
template <> constexpr int kIndex<cRZString> = 1;
template <> constexpr int kIndex<double> = 2;
template <> constexpr int kIndex<float> = 3;
template <> constexpr int kIndex<int64_t> = 4;
template <> constexpr int kIndex<uint64_t> = 5;
template <> constexpr int kIndex<int32_t> = 6;
template <> constexpr int kIndex<uint32_t> = 7;
template <> constexpr int kIndex<int16_t> = 8;
template <> constexpr int kIndex<uint16_t> = 9;
template <> constexpr int kIndex<int8_t> = 10;
template <> constexpr int kIndex<uint8_t> = 11;

template <class Fn> void ForEachType(Fn fn)
{
    fn(std::type_identity<Key>());
    fn(std::type_identity<cRZString>());
    fn(std::type_identity<double>());
    fn(std::type_identity<float>());
    fn(std::type_identity<int64_t>());
    fn(std::type_identity<uint64_t>());
    fn(std::type_identity<int32_t>());
    fn(std::type_identity<uint32_t>());
    fn(std::type_identity<int16_t>());
    fn(std::type_identity<uint16_t>());
    fn(std::type_identity<int8_t>());
    fn(std::type_identity<uint8_t>());
}

// A codec over its own record, made by the side's constructor.
template <class Kind> struct Codec {
    Trace trace;
    FakeRecord record{&trace};
    alignas(8) uint8_t memory[sizeof(Text)];
    Side side;

    Codec(difftest::Context &ctx, Side side, const std::vector<uint8_t> &data, int failAt, uint32_t position, Random random)
        : side(side)
    {
        trace.text.reserve(1 << 16);
        record.mData.reserve(1 << 14);
        record.mData = data;
        record.mFailAt = failAt;
        random.Fill(memory, sizeof(memory));
        if constexpr (std::is_same_v<Kind, Binary>) {
            const auto construct = Pick(ctx, side, 0x9b9b80, &cSLTokenSerialRecordIOAdapters::Construct, nullptr, -1);
            SL_CHECK(construct(Self(), nullptr, &record) == Self());
        } else if (side == kImage) {
            // The text codec's constructor is inlined in its users: the binary one's fields, and the table.
            ctx.Original<decltype(&cSLTokenSerialRecordIOAdapters::Construct)>(0x9b9b80)(Self(), nullptr, &record);
            Word(0) = reinterpret_cast<uintptr_t>(GameAddress<void>(Text::kVTable));
        } else {
            ::new (memory) Text(&record);
        }
        SL_CHECK(vtpair::IsTableOf(Word(0), side == kImage ? vtpair::Side::Original : vtpair::Side::Ours,
                                   Kind::Class::kVTable));
        SL_CHECK(Word(1) == reinterpret_cast<uintptr_t>(&record));
        SL_CHECK(Word(2) == 4);
        SL_CHECK(Word(3) == data.size());
        Word(2) = position;
        record.mPosition = position < data.size() ? position : static_cast<uint32_t>(data.size());
    }

    typename Kind::Class *Self() { return reinterpret_cast<typename Kind::Class *>(memory); }
    uint32_t &Word(int i) { return reinterpret_cast<uint32_t *>(memory)[i]; }

    template <class Fn> Fn Function(difftest::Context &ctx, uint32_t rva, Fn adapter, int slot)
    {
        return Pick(ctx, side, rva, adapter, Kind::Class::OwnVTable(), slot);
    }
    void State(bool ok) { trace.Add("= %d, position %u of %u", ok, Word(2), Word(3)); }

    template <class T> bool Read(difftest::Context &ctx, Random &random)
    {
        constexpr int i = kIndex<T>;
        const auto read = Function(ctx, Kind::kRead[i], &Kind::Adapters::template Read<T>, 2 + i);
        Value<T> out(random);
        const uint32_t rawReads = record.mRawReads;
        difftest::FillStackBelow();
        const bool ok = read(Self(), nullptr, &out.value);
        State(ok);
        if (Defined<T>(ok, rawReads)) trace.AddValue("out", out.value);
        return ok;
    }
    template <class T> bool Write(difftest::Context &ctx, const T &value)
    {
        constexpr int i = kIndex<T>;
        const auto write = Function(ctx, Kind::kWrite[i], &Kind::Adapters::template Write<T>, 15 + i);
        const bool ok = write(Self(), nullptr, &value);
        State(ok);
        return ok;
    }
    bool ReadDef(difftest::Context &ctx, Random &random)
    {
        const auto read = Function(ctx, Kind::kReadDef, &Kind::Adapters::ReadDef, 1);
        Value<Def> def(random);
        difftest::FillStackBelow();
        const bool ok = read(Self(), nullptr, &def.value);
        State(ok);
        trace.AddValue("def", def.value);
        return ok;
    }
    bool WriteDef(difftest::Context &ctx, const cRZString &name, const Def &def)
    {
        const auto write = Function(ctx, Kind::kWriteDef, &Kind::Adapters::WriteDef, 14);
        const bool ok = write(Self(), nullptr, name, def);
        State(ok);
        return ok;
    }

private:
    // See the top of the file.
    template <class T> bool Defined(bool ok, uint32_t rawReadsBefore)
    {
        if (ok || std::is_same_v<Kind, Binary>) return true;
        if constexpr (std::is_same_v<T, cRZString>) return record.mRawReads != rawReadsBefore;
        if constexpr (std::is_integral_v<T> && sizeof(T) <= 2) {
            const bool comment = std::memchr(record.mData.data(), ';', record.mPosition) != nullptr;
            return record.mRawReads != rawReadsBefore && record.mLastByte == ',' && !comment;
        }
        return true;
    }
};

// Runs `body` with a codec on each side and compares the traces, the record's bytes and the heap.
template <class Kind, class Body>
void OnEachSide(difftest::Context &ctx, const char *what, const std::vector<uint8_t> &data, int failAt, uint32_t position,
                Random &random, Body body)
{
    Trace trace[kSideCount];
    const uint32_t seed = random();
    for (int side = 0; side < kSideCount; ++side) {
        Codec<Kind> codec(ctx, static_cast<Side>(side), data, failAt, position, Random(seed));
        Random values(seed);
        {
            difftest::AllocationCounter heap;
            body(codec, values);
            heap.Stop();
            codec.trace.Add("blocks %lld", heap.Blocks());
            SL_CHECK(heap.Blocks() == 0);
        }
        codec.trace.AddBytes("record", codec.record.mData.data(), codec.record.mData.size());
        trace[side] = codec.trace;
    }
    Compare(ctx, what, trace);
}

std::vector<uint8_t> Bytes(const std::string &text)
{
    return {text.begin(), text.end()};
}

template <class Kind> void CheckTables(difftest::Context &ctx)
{
    const uint32_t table = Kind::Class::kVTable;
    SL_CHECK(HasSlot(table, 0, 0x9b9fa0));
    SL_CHECK(HasSlot(table, 1, Kind::kReadDef));
    SL_CHECK(HasSlot(table, 14, Kind::kWriteDef));
    for (int i = 0; i < 12; ++i) {
        SL_CHECK(HasSlot(table, 2 + i, Kind::kRead[i]));
        SL_CHECK(HasSlot(table, 15 + i, Kind::kWrite[i]));
    }
}

template <class Kind> void CheckWrites(difftest::Context &ctx)
{
    Random random(0x51705 + sizeof(Kind::kName));
    ForEachType([&]<class T>(std::type_identity<T>) {
        for (int round = 0; round < 40; ++round)
            for (int failAt = 0; failAt < 4; ++failAt)
                OnEachSide<Kind>(ctx, Kind::kName, {}, failAt, random.Below(40), random, [&](auto &codec, Random &values) {
                    Value<T> value(values);
                    codec.Write(ctx, value.value);
                    codec.Write(ctx, value.value);
                });
    });
    for (int round = 0; round < 200; ++round)
        OnEachSide<Kind>(ctx, Kind::kName, {}, round % 5, 4, random, [&](auto &codec, Random &values) {
            const cRZString name(values.Text(values.Length()).c_str());
            const Value<Def> def(values);
            codec.WriteDef(ctx, name, def.value);
        });
}

// The extremes, and the numbers whose text depends on the format's type.
template <class T, class Kind> void CheckWrittenValues(difftest::Context &ctx, std::initializer_list<T> values)
{
    Random random(7);
    OnEachSide<Kind>(ctx, "values", {}, 0, 4, random, [&](auto &codec, Random &) {
        for (const T &value : values) codec.Write(ctx, value);
    });
}

void CheckDeletingDestructor(difftest::Context &ctx)
{
    Trace log;
    FakeRecord record(&log);
    for (int flags = 0; flags < 4; ++flags)
        for (int text = 0; text < 2; ++text) {
            size_t frees[kSideCount] = {};
            for (int side = 0; side < kSideCount; ++side) {
                void *const memory = std::malloc(sizeof(IO));
                IO *const io = text ? ::new (memory) Text(&record) : ::new (memory) IO(&record);
                if (side == kImage)
                    *static_cast<void **>(memory) = GameAddress<void>(text ? Text::kVTable : IO::kVTable);
                const auto destroy = Pick(ctx, static_cast<Side>(side), 0x9b9fa0,
                                          &cSLTokenSerialRecordIOAdapters::DeletingDestructor,
                                          text ? Text::OwnVTable() : IO::OwnVTable(), 0);
                difftest::FreeRecorder recorder;
                IO *const result = destroy(io, nullptr, flags);
                recorder.Stop();
                SL_CHECK(result == io);
                SL_CHECK(recorder.Freed(memory) == ((flags & 1) != 0));
                frees[side] = recorder.Count();
                if (!(flags & 1)) std::free(memory);
            }
            SL_CHECK(frees[kAdapter] == frees[kImage] && frees[kSlots] == frees[kImage]);
        }
}

} // namespace

DIFF_TEST(cSLTokenSerialRecordIO_BinaryRead, 0x9bafa0)
{
    CheckTables<Binary>(ctx);
    Crt crt;
    Random random(0x261215d);
    uint64_t accepted = 0, refused = 0;

    // Each type with the record's end around its own: a value that only just fits is refused.
    ForEachType([&]<class T>(std::type_identity<T>) {
        for (uint32_t size = 0; size < 26; ++size)
            for (int failAt = 0; failAt < 3; ++failAt) {
                std::vector<uint8_t> data(4 + size);
                random.Fill(data.data(), data.size());
                if (std::is_same_v<T, cRZString> && size >= 4) {
                    const uint32_t length = random.Below(size); // sometimes more than there is
                    std::memcpy(data.data() + 4, &length, 4);
                }
                OnEachSide<Binary>(ctx, "binary read", data, failAt, 4, random, [&](auto &codec, Random &values) {
                    for (int i = 0; i < 2; ++i) ++(codec.template Read<T>(ctx, values) ? accepted : refused);
                });
            }
    });
    for (uint32_t size = 0; size < 20; ++size)
        for (int failAt = 0; failAt < 5; ++failAt) {
            std::vector<uint8_t> data(4 + size);
            random.Fill(data.data(), data.size());
            OnEachSide<Binary>(ctx, "binary def", data, failAt, 4, random, [&](auto &codec, Random &values) {
                ++(codec.ReadDef(ctx, values) ? accepted : refused);
            });
        }
    // A position near the top wraps around.
    OnEachSide<Binary>(ctx, "wrapped position", std::vector<uint8_t>(64), 0, 0xfffffffeu, random,
                       [&](auto &codec, Random &values) {
                           codec.record.mPosition = 0;
                           codec.template Read<uint32_t>(ctx, values);
                           codec.template Read<cRZString>(ctx, values);
                       });
    SL_CHECK(accepted > 500 && refused > 500);
}

DIFF_TEST(cSLTokenSerialRecordIO_BinaryWrite, 0x9bc2a0)
{
    Crt crt;
    CheckWrites<Binary>(ctx);
}

DIFF_TEST(cSLTokenSerialRecordIO_TextWrite, 0x9bc770)
{
    CheckTables<Textual>(ctx);
    Crt crt;
    CheckWrites<Textual>(ctx);
    CheckWrittenValues<uint8_t, Textual>(ctx, {0, 1, 0x7f, 0x80, 0xff});
    CheckWrittenValues<int8_t, Textual>(ctx, {0, 1, 0x7f, -0x80, -1});
    CheckWrittenValues<uint16_t, Textual>(ctx, {0, 0x7fff, 0x8000, 0xffff});
    CheckWrittenValues<int16_t, Textual>(ctx, {0, 0x7fff, -0x8000, -1});
    CheckWrittenValues<uint32_t, Textual>(ctx, {0, 0x7fffffff, 0x80000000, 0xffffffff});
    CheckWrittenValues<int32_t, Textual>(ctx, {0, INT32_MAX, INT32_MIN, -1});
    CheckWrittenValues<uint64_t, Textual>(ctx, {0, 1ull << 63, UINT64_MAX, 1ull << 32});
    CheckWrittenValues<int64_t, Textual>(ctx, {0, INT64_MAX, INT64_MIN, -1, 1ll << 32});
    CheckWrittenValues<float, Textual>(ctx, {0.0f, -0.0f, 1.5f, -1.0e-7f, 3.4e38f, 0.1f, 1234567.0f});
    CheckWrittenValues<double, Textual>(ctx, {0.0, -0.0, 1.5, 1.0e-7, 1.0e300, 0.1, 1234567.0, 123456.0});
}

DIFF_TEST(cSLTokenSerialRecordIO_TextRead, 0x9bb2b0)
{
    Crt crt;
    Random random(0x7e47);
    uint64_t accepted = 0, refused = 0;

    // One token for every type: each way to write, space, comment, reject and cut off a value.
    static const char *const kTokens[] = {
        "0,", "1,", "42,", "-1,", "255,", "256,", "-128,", "65535,", "65536,", "2147483648,", "-2147483648,",
        "4294967295,", "4294967296,", "9223372036854775807,", "-9223372036854775809,", "18446744073709551615,",
        "1.5,", "-2.25e3,", "1e400,", ".5,", "0x10,", "+7,", "  12 ,", "\t13,", "\r\n14,", "\r15,", "1\n6,", "1 7,", "1\t8,",
        ",", " ,", "\r\n,", "abc,", "a b  ,", "12abc,", "nan,", ";note\r5,", "; a, b\r\n 6,", "7;note\r,", ";\r;\r8,",
        ";note\n9\r10,", ";,", ";cut off", "9;cut", "12", "x", " ", ";", ";\r", "1,2,3,", "1,2,", "1,,3,", "1,x,3,", "x,2,3,",
        "1,2,x,", "1,2,3", "a;,\r;,\rb,", "\x80\xff,", "a string that is longer than its own buffer,",
        "   a string that is longer than its own buffer, "};
    ForEachType([&]<class T>(std::type_identity<T>) {
        for (const char *token : kTokens)
            for (int failAt = 0; failAt < 4; ++failAt)
                for (uint32_t spare = 0; spare < 2; ++spare) // a delimiter in the record's last byte is out of reach
                    OnEachSide<Textual>(ctx, token, Bytes("TKT1" + std::string(token) + std::string(spare, ' ')), failAt, 4,
                                        random, [&](auto &codec, Random &values) {
                                            for (int i = 0; i < 2; ++i)
                                                ++(codec.template Read<T>(ctx, values) ? accepted : refused);
                                        });
    });

    static const char *const kDefs[] = {
        "\r\nTK_Name[ 1, 2, 3 ]= ", "n[1,2,3]=1,", "[0,0,0]=.", "n[4294967295,65535,65536]=.", "n[-1,-1,-1]=.",
        "n[1,2,3]junk=.", "n[x,2,3]=.", "n[1,x,3]=.", "n[1,2,x]=.", "n[1,2,3]", "n[1,2,3", "n[1,2", "n[1", "n", "",
        ";comment [\r\nn[1;[\r,2,3];=\r=.", "n[1,2,3]=", "[1 2,3,4]=."};
    for (const char *text : kDefs)
        for (int failAt = 0; failAt < 20; ++failAt)
            OnEachSide<Textual>(ctx, text, Bytes("TKT1" + std::string(text)), failAt, 4, random,
                                [&](auto &codec, Random &values) { ++(codec.ReadDef(ctx, values) ? accepted : refused); });

    // Anything: the parser's own characters, mostly.
    static const char kAlphabet[] = "0123456789,,,,[]]==;\r\r\n\t  -+.eExa%";
    for (int round = 0; round < 4000; ++round) {
        std::vector<uint8_t> data(4 + random.Below(60));
        for (uint8_t &c : data) c = kAlphabet[random.Below(sizeof(kAlphabet) - 1)];
        const int failAt = random.Below(3) == 0 ? 1 + random.Below(30) : 0;
        OnEachSide<Textual>(ctx, "random text", data, failAt, 4, random, [&](auto &codec, Random &values) {
            for (int i = 0; i < 3; ++i) {
                bool ok = false;
                const uint32_t op = values.Below(13);
                if (op == 12)
                    ok = codec.ReadDef(ctx, values);
                else
                    ForEachType([&]<class T>(std::type_identity<T>) {
                        if (static_cast<int>(op) == kIndex<T>) ok = codec.template Read<T>(ctx, values);
                    });
                ++(ok ? accepted : refused);
            }
        });
    }
    SL_CHECK(accepted > 2000 && refused > 2000);
}

// The two helpers, with every delimiter their callers pass.
DIFF_TEST(cSLTokenSerialRecordIO_TextTokens, 0x9baa80)
{
    Crt crt;
    Random random(0x70c3);
    uint64_t accepted = 0;
    static const char kAlphabet[] = "01289,,[]=; \r\n\t-ab";
    for (int round = 0; round < 3000; ++round) {
        std::vector<uint8_t> data(5 + random.Below(50));
        for (uint8_t &c : data) c = kAlphabet[random.Below(sizeof(kAlphabet) - 1)];
        const char delimiter = "[,]="[random.Below(4)];
        const bool number = round % 2 == 0;
        OnEachSide<Textual>(ctx, "token", data, 0, 4, random, [&](auto &codec, Random &values) {
            for (int i = 0; i < 3; ++i) {
                difftest::FillStackBelow();
                const uint32_t rawReads = codec.record.mRawReads;
                bool ok;
                if (number) {
                    const auto read = codec.Function(ctx, 0x9bb0d0, &cSLTokenSerialRecordIO_TextAdapters::ReadUint32, -1);
                    Value<uint32_t> out(values);
                    ok = read(codec.Self(), nullptr, &out.value, delimiter);
                    codec.trace.AddValue("number", out.value);
                } else {
                    const auto read = codec.Function(ctx, 0x9baa80, &cSLTokenSerialRecordIO_TextAdapters::ReadToken, -1);
                    Value<cRZString> out(values);
                    ok = read(codec.Self(), nullptr, out.value, delimiter);
                    if (codec.record.mRawReads != rawReads) codec.trace.AddValue("token", out.value);
                }
                codec.State(ok);
                accepted += ok;
            }
        });
    }
    SL_CHECK(accepted > 1000);
}

DIFF_TEST(cSLTokenSerialRecordIO_DeletingDestructor, 0x9b9fa0) { CheckDeletingDestructor(ctx); }
