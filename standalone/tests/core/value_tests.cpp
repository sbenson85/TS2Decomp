// Random numbers (cRZRandom, cRZRandomSuper), variants (cRZVariant) and what stores them: the memory stream
// (cRZSerializableStream) and the typed fields of a package record (cGZPersistDBSerialRecord).
#include "harness.h"
#include "package.h"

#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistDBSerialRecord.h"
#include "rz/cRZRandom.h"
#include "rz/cRZSerializableStream.h"
#include "rz/cRZString.h"
#include "rz/cRZVariant.h"

#include <cstring>
#include <limits>

namespace golden {
namespace {

// ---- random numbers ----
// The numbers were computed from the generators' formulas by a separate program, not taken from the engine's output.

template <class Generator> uint32_t CrcOfDraws(Generator &generator, size_t count)
{
    std::vector<uint32_t> draws(count);
    for (uint32_t &draw : draws) draw = generator.RandomUint32Uniform();
    return Crc32(draws.data(), draws.size() * sizeof(uint32_t));
}

void RandomIntegers(Test &t)
{
    struct Case {
        uint32_t seed;
        uint32_t draws[5];
    };
    const Case cases[] = {
        {0, {0x0, 0xc63d3dc, 0xfed6a704, 0x6e80d665, 0xc0090daa}},
        {1, {0x41c6, 0x59d4967e, 0xbf022781, 0x959ac46b, 0x79d0f94b}},
        {0x51a71c5, {0xaae73e4a, 0x35401ccf, 0xf0f5bb74, 0xbaa81c35, 0x68a618dc}},
        {0xfffffffe, {0x4e6c7c73, 0xbfef4e96, 0x3012a608, 0xd1dffa58, 0x4c793668}},
    };
    cRZRandom random;
    for (const Case &c : cases) {
        random.Seed(c.seed);
        for (const uint32_t draw : c.draws)
            t.Equal("seed " + Hex(c.seed), Hex(random.RandomUint32Uniform()), Hex(draw));
    }
    random.Seed(1);
    t.Equal("the CRC of 10000 draws", Hex(CrcOfDraws(random, 10000)), "0x3ee947f7");

    random.Seed(2004);
    for (const uint32_t die : {0, 4, 2, 1, 5, 0, 3, 2, 3, 2, 3, 5})
        t.Equal("0 to 5", random.RandomUint32Uniform(6), die);
    random.Seed(2004);
    for (const int32_t value : {-10, 5, -3, -5, 9, -8, 2, -1, 1, -3, 0, 9})
        t.Equal("-10 to 9", random.RandomSint32RangeUniform(-10, 10), value);

    random.Seed(5);
    t.Equal("a range of nothing", random.RandomUint32Uniform(0), 0);
    t.Equal("a range of nothing draws no number", random.mIntegerSeed, 5);
}

void RandomReals(Test &t)
{
    cRZRandom random;
    random.Seed(2004);
    for (const double value : {0x1.14896cp-3, 0x1.cf0a7cp-1, 0x1.ab63e38p-2, 0x1.df2ec44p-2})
        t.Equal("0 to 1", random.RandomDoubleUniform(), value);
    random.Seed(2004);
    for (const double value : {-0x1.d6ed28p-2, 0x1.4f0a7cp+1})
        t.Equal("-1 to 3", random.RandomDoubleRangeUniform(-1.0, 3.0), value);
}

void RandomSuper(Test &t)
{
    struct Case {
        uint32_t seed;
        uint32_t draws[4];
    };
    const Case cases[] = {
        {1, {0xd3f6b9e5, 0xef284157, 0xd3639c7, 0x22f28abf}},
        {0, {0xd3f6b9e5, 0xef284157, 0xd3639c7, 0x22f28abf}}, // an even seed is made odd
        {4357, {0xaae64ac3, 0x5e7c47da, 0xb98e8121, 0xb010f327}},
        {0x51a71c5, {0x20184fd4, 0x97ce055c, 0x969e1637, 0x168059f5}},
    };
    cRZRandomSuper random;
    for (const Case &c : cases) {
        random.Construct(c.seed);
        for (const uint32_t draw : c.draws)
            t.Equal("seed " + Hex(c.seed), Hex(random.RandomUint32Uniform()), Hex(draw));
    }
    // 2000 draws use the state up three times.
    random.Construct(4357);
    t.Equal("the CRC of 2000 draws", Hex(CrcOfDraws(random, 2000)), "0x63d8dd80");
    random.Construct(4357);
    for (const uint32_t percent : {66, 36, 72, 68, 57, 81, 27, 83, 13, 95})
        t.Equal("0 to 99", random.RandomUint32Uniform(100), percent);
    random.Construct(4357);
    for (const double value : {0x1.57325618p-3, 0x1.bcf88fb4p-1, 0x1.cc740908p-3})
        t.Equal("0 to 1", random.RandomDoubleUniform(), value);
}

// ---- cRZVariant ----

constexpr uint32_t kHexText = 1, kWordText = 2; // the flags of a variant's text

std::string TextOf(cRZVariant &variant, uint32_t flags = 0, char separator = ',')
{
    cRZString text;
    variant.GetValString(text, flags, separator); // answers whether the variant is a string; the text is there anyway
    return text.ToChar();
}

void VariantConversions(Test &t)
{
    cRZVariant minusTwo(int32_t{-2});
    t.Equal("sint32: the kind", minusTwo.GetType(), cRZVariant::kTypeSint32);
    t.Equal("sint32 as sint8", minusTwo.ValSint8(), -2);
    t.Equal("sint32 as uint8", minusTwo.ValUint8(), 254);
    t.Equal("sint32 as uint16", minusTwo.ValUint16(), 65534);
    t.Equal("sint32 as sint64", minusTwo.ValSint64(), -2);
    t.Equal("sint32 as float64", minusTwo.ValFloat64(), -2.0);
    t.Equal("sint32 as a bool", minusTwo.ValBool(), 1);

    cRZVariant real(-3.75);
    t.Equal("float64 as sint32", real.ValSint32(), -3);
    t.Equal("float64 as float32", real.ValFloat32(), -3.75f);
    cRZVariant large(uint32_t{0xfffffff0});
    t.Equal("uint32 as sint64", large.ValSint64(), 0xfffffff0ll);
    t.Equal("uint32 as float64", large.ValFloat64(), 4294967280.0);
    t.Equal("uint32 as sint32", large.ValSint32(), -16);

    cRZVariant copy(large);
    t.Equal("IsEqual of a copy", copy.IsEqual(large), true);
    copy.SetValUint32(1);
    t.Equal("IsEqual of another value", copy.IsEqual(large), false);
    t.Equal("the copy is its own value", large.ValUint32(), 0xfffffff0u);
    cRZVariant sameNumber(int64_t{0xfffffff0});
    t.Equal("IsNotEqual", copy.IsNotEqual(sameNumber), true);
    copy.Erase();
    t.Equal("IsUndefined after Erase", copy.IsUndefined(), true);
}

void VariantTexts(Test &t)
{
    cRZVariant variant(int32_t{-42});
    t.Equal("sint32", TextOf(variant), "-42");
    variant.SetValUint16(0xbeef);
    t.Equal("uint16", TextOf(variant), "48879");
    t.Equal("uint16 in hexadecimal", TextOf(variant, kHexText), "0xbeef");
    variant.SetValBool(1);
    t.Equal("bool", TextOf(variant), "1");
    t.Equal("bool as a word", TextOf(variant, kWordText), "True");
    variant.SetValFloat64(0.15625);
    t.Equal("float64", TextOf(variant), "0.15625");
    variant.SetValSint64(-1); // ORIGINAL-BUG: a 64-bit integer's text never has a sign
    t.Equal("sint64", TextOf(variant), "18446744073709551615");
    const int16_t numbers[] = {3, -1, 4000};
    variant.SetSint16Array(numbers, 3);
    t.Equal("sint16 array", TextOf(variant, 0, ';'), "3;-1;4000");
    variant.SetValString(cRZString("Brandi Broke"));
    t.Equal("string", TextOf(variant), "Brandi Broke");

    struct Parsed {
        const char *text;
        uint16_t type;
        const char *result;
    };
    const Parsed parsed[] = {
        {"-17", cRZVariant::kTypeSint32, "-17"},   {"0x1F", cRZVariant::kTypeUint32, "31"},
        {"300", cRZVariant::kTypeUint8, "44"},     {"true", cRZVariant::kTypeBool, "1"},
        {"false", cRZVariant::kTypeBool, "0"},     {"-2.5e2", cRZVariant::kTypeFloat64, "-250"},
        {"2.9", cRZVariant::kTypeSint16, "2"},
    };
    for (const Parsed &p : parsed) {
        const std::string name = std::string("SetFromString \"") + p.text + "\"";
        t.True(name, variant.SetFromString(cRZString(p.text), p.type, 1, ','));
        t.Equal(name + ": the kind", variant.GetType(), p.type);
        t.Equal(name + ": the value", TextOf(variant), p.result);
    }
    t.True("SetFromString of a list", variant.SetFromString(cRZString("7,8,-9"), cRZVariant::kTypeSint32Array, 3, ','));
    t.Equal("SetFromString of a list: the count", variant.GetCount(), 3);
    t.Equal("SetFromString of a list: the last", variant.GetSint32Array()[2], -9);
}

// ---- the memory stream ----

std::string HexBytes(const uint8_t *bytes, size_t count)
{
    std::string text;
    char byte[4];
    for (size_t i = 0; i < count; ++i) {
        std::snprintf(byte, sizeof byte, "%02x", bytes[i]);
        text += byte;
    }
    return text;
}

void StreamRoundTrip(Test &t)
{
    struct Order {
        const char *name;
        uint32_t order;
        const char *bytes;
    };
    const Order orders[] = {
        {"the machine's order", 1,
         "fe" "3412" "feffffff" "efcdab8967452301" "0000c03f" "000000000000d0bf" "054c6c616d61"},
        // Only integers are turned around.
        {"the other order", 0,
         "fe" "1234" "fffffffe" "0123456789abcdef" "0000c03f" "000000000000d0bf" "054c6c616d61"},
    };
    for (const Order &o : orders) {
        const std::string name = std::string(o.name) + ": ";
        cRZSerializableStream stream(o.order);
        cIGZOStream &out = *stream.GetOStream();
        out.SetUint8(0xfe);
        out.SetUint16(0x1234);
        out.SetSint32(-2);
        out.SetUint64(0x0123456789abcdefull);
        out.SetFloat32(1.5f);
        out.SetFloat64(-0.25);
        out.SetGZStr(cRZString("Llama").AsInterface());
        t.Equal(name + "the bytes", HexBytes(stream.GetData(), stream.GetDataSize()), o.bytes);

        cIGZIStream &in = *stream.GetIStream();
        uint8_t byte = 0;
        uint16_t word = 0;
        int32_t integer = 0;
        uint64_t wide = 0;
        float single = 0;
        double real = 0;
        cRZString text;
        t.True(name + "GetUint8", in.GetUint8(&byte));
        t.Equal(name + "GetUint8, the value", byte, 0xfe);
        in.GetUint16(&word);
        t.Equal(name + "GetUint16", word, 0x1234);
        in.GetSint32(&integer);
        t.Equal(name + "GetSint32", integer, -2);
        in.GetUint64(&wide);
        t.True(name + "GetUint64", wide == 0x0123456789abcdefull);
        in.GetFloat32(&single);
        t.Equal(name + "GetFloat32", single, 1.5f);
        in.GetFloat64(&real);
        t.Equal(name + "GetFloat64", real, -0.25);
        in.GetGZStr(text.AsInterface());
        t.Equal(name + "GetGZStr", text.ToChar(), "Llama");
        t.Equal(name + "no error so far", in.GetError() & 0xff, 0);
        t.Equal(name + "reading past the end", in.GetSint32(&integer), false);
        t.Equal(name + "the error after that", in.GetError() & 0xff, 1);
    }
}

// ---- variants in a record ----

std::vector<cRZVariant> StoredVariants()
{
    std::vector<cRZVariant> variants;
    variants.emplace_back(true);
    variants.emplace_back(uint8_t{200});
    variants.emplace_back(int8_t{-100});
    variants.emplace_back(uint16_t{60000});
    variants.emplace_back(int16_t{-30000});
    variants.emplace_back(uint32_t{4000000000u});
    variants.emplace_back(int32_t{-2000000000});
    variants.emplace_back(uint64_t{0xfedcba9876543210ull});
    variants.emplace_back(std::numeric_limits<int64_t>::min());
    variants.emplace_back(0.1f);
    variants.emplace_back(-1e300);
    variants.emplace_back(cRZString("The Sim Next Door"));

    const uint16_t words[] = {1, 0xffff, 0x8000};
    const int32_t integers[] = {std::numeric_limits<int32_t>::min(), 0, 7, -1};
    const float singles[] = {0.5f, -1.25f};
    const uint8_t bytes[] = {9, 8, 7, 6, 5};
    variants.emplace_back();
    variants.back().SetUint16Array(words, 3);
    variants.emplace_back();
    variants.back().SetSint32Array(integers, 4);
    variants.emplace_back();
    variants.back().SetFloat32Array(singles, 2);
    variants.emplace_back();
    variants.back().SetUint8Array(bytes, 5);
    return variants;
}

void VariantRecords(Test &t)
{
    constexpr uint32_t kSerialRecordIid = 0xc56b8f08;
    const cGZPersistResourceKey key{0x56415249, 1, 1, 0};
    std::vector<cRZVariant> variants = StoredVariants();
    const TemporaryFile file(".package");
    {
        const Package package(file.Path(), Package::Access::kWrite);
        cIGZPersistDBRecord *record = nullptr;
        void *fields = nullptr;
        if (!t.True("CreateNewRecord", package.Segment().CreateNewRecord(key, &record))) return;
        if (!t.True("the record has fields", record->QueryInterface(kSerialRecordIid, &fields))) return;
        auto &writer = *static_cast<cIGZPersistDBSerialRecord *>(fields);
        for (const cRZVariant &variant : variants) t.True("SetFieldVariant", writer.SetFieldVariant(&variant));
        writer.Release();
        t.True("CloseRecord", package.Segment().CloseRecord(record));
    }

    const Package package(file.Path(), Package::Access::kRead);
    const std::vector<uint8_t> bytes = package.Read(key);
    t.Equal("the record's size", bytes.size(), 179);
    t.Equal("the record's CRC", Hex(Crc32(bytes)), "0x4ecf72a7");

    cIGZPersistDBRecord *record = nullptr;
    void *fields = nullptr;
    if (!t.True("OpenRecord", package.Segment().OpenRecord(key, &record, 1))) return;
    if (!t.True("the opened record has fields", record->QueryInterface(kSerialRecordIid, &fields))) return;
    auto &reader = *static_cast<cIGZPersistDBSerialRecord *>(fields);
    for (size_t i = 0; i < variants.size(); ++i) {
        const std::string name = "variant " + std::to_string(i);
        cRZVariant *variant = nullptr;
        if (!t.True(name + ": GetFieldVariant", reader.GetFieldVariant(&variant) && variant)) break;
        t.Equal(name + ": the kind", variant->GetType(), variants[i].GetType());
        t.Equal(name + ": the count", variant->GetCount(), variants[i].GetCount());
        t.Equal(name + ": the text", TextOf(*variant), TextOf(variants[i]));
        t.Equal(name + ": IsEqual", variant->IsEqual(variants[i]), true);
        variant->Release();
    }
    reader.Release();
    package.Segment().CloseRecord(record);
}

} // namespace

Area ValueTests()
{
    return {"Random numbers, variants and streams",
            {{"cRZRandom: integers", &RandomIntegers},
             {"cRZRandom: real numbers", &RandomReals},
             {"cRZRandomSuper", &RandomSuper},
             {"cRZVariant: conversions", &VariantConversions},
             {"cRZVariant: texts", &VariantTexts},
             {"cRZSerializableStream: both byte orders", &StreamRoundTrip},
             {"cRZVariant: in a package record", &VariantRecords}}};
}

} // namespace golden
