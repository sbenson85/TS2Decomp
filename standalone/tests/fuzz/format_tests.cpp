// Saved records that are cut off or wrong: the in-memory stream itself, behaviour trees (BHAV), property sets, variants
// read from text, and Lua chunks.
#include "fuzz.h"

#include "tests/core/tree_bytes.h"

#include "gz/cGZAny.h"
#include "gz/cGZLua5.h"
#include "gz/cGZPropertySet.h"
#include "gz/cGZPropertySetSerializer.h"
#include "gz/cIGZLua5Thread.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "rz/cRZVariant.h"

namespace golden {
namespace {

using namespace fuzz;

constexpr uint32_t kOrder = 1;

void Fill(cRZSerializableStream &stream, const Bytes &bytes)
{
    stream.SetVoid(bytes.data(), static_cast<uint32_t>(bytes.size()));
}

// ---- cRZSerializableStream ----

void StreamShortReads(Test &t)
{
    cRZSerializableStream stream(kOrder);
    Fill(stream, Bytes{1, 2, 3, 4, 5});
    uint32_t word = 0;
    t.True("four bytes of five", stream.GetVoid(&word, 4) != 0);
    t.True("four more are not there", stream.GetVoid(&word, 4) == 0);
    t.True("the error is kept", stream.GetError() != 0);
    t.True("a huge skip", stream.Skip(0xffffffffu) == 0);
    t.True("the last byte is still there", stream.Skip(1) != 0);
    t.Equal("nothing left", stream.Remaining(), 0);
}

void StreamBadLengths(Test &t)
{
    // A record that says it is longer than it is.
    cRZSerializableStream source(kOrder), target(kOrder);
    Fill(source, Bytes{100, 0, 0, 0, 'a', 'b'});
    target.Read(reinterpret_cast<ifaces::cIGZIStream *>(source.GetIStream()));
    t.True("the source says it ran out", source.GetError() != 0);
    t.Equal("the room is the size said", target.GetCapacity(), 100);
    t.True("the unread bytes are zeros", target.GetData() && target.GetData()[50] == 0);
}

// ---- behaviour trees ----

Bytes SampleTree()
{
    const TreePointer tree = NewTree();
    const cRZString name("fuzz");
    tree->SetName(name.AsInterface());
    tree->SetArgCount(2);
    tree->SetLocalCount(3);
    XPrimParam param{};
    for (int i = 0; i < 5; ++i) tree->AddNode(2, static_cast<uint32_t>(i + 1), 0xfffe, &param);
    return TreeBytes(*tree);
}

void TreeCuts(Test &t)
{
    const Bytes bytes = SampleTree();
    const TreePointer whole = NewTree();
    t.True("the whole tree", ReadTree(*whole, bytes));
    t.Equal("its nodes", whole->GetNodeCount(), 5);
    size_t taken = 0;
    for (size_t length = 0; length < bytes.size(); ++length) {
        const TreePointer tree = NewTree();
        taken += ReadTree(*tree, Bytes(bytes.begin(), bytes.begin() + length));
    }
    t.True("there are cuts to try", bytes.size() > 80);
    t.Equal("trees cut short that are taken", taken, 0);
}

void TreeCounts(Test &t)
{
    Bytes bytes = SampleTree();
    int16_t version = 0;
    std::memcpy(&version, &bytes[0x40], 2);
    t.True("the sample has a signature", version <= 0);
    // The node count follows it.
    for (const uint16_t claimed : {uint16_t{6}, uint16_t{0x7fff}}) {
        std::memcpy(&bytes[0x42], &claimed, 2);
        const TreePointer tree = NewTree();
        t.True("more nodes than there are", !ReadTree(*tree, bytes));
        t.True("reading stops where the bytes do", tree->GetNodeCount() <= 0x7fff);
    }
    const uint16_t negative = 0x8000;
    std::memcpy(&bytes[0x42], &negative, 2);
    const TreePointer tree = NewTree();
    ReadTree(*tree, bytes);
    t.True("a negative count makes no node", tree->GetNode(0) == nullptr);
}

void TreeDamaged(Test &t)
{
    const Bytes bytes = SampleTree();
    Random random(91);
    size_t taken = 0, refused = 0;
    for (int i = 0; i < 300; ++i) {
        const TreePointer tree = NewTree();
        ++(ReadTree(*tree, i % 3 ? random.Damage(bytes, 8) : random.Noise(random.Below(200))) ? taken : refused);
    }
    t.Equal("every damaged tree got an answer", taken + refused, 300);
    t.True("the noise is refused", refused >= 50);
    const TreePointer tree = NewTree();
    Bytes name(0x40, 'n');
    name.insert(name.end(), {0x07, 0x80, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0});
    ReadTree(*tree, name);
    t.Equal("a name without its end stops at 64", std::strlen(tree->GetName()->ToChar()), 64);
}

// ---- property sets ----

using NamedSet = cRZAutoRefCount<cGZPropertySetString>;

// `Serializer` is the dispatcher (XML, the form chosen by `binary`) or the binary form's own.
template <class Serializer> Bytes SampleSet(uint8_t binary)
{
    const NamedSet set(new cGZPropertySetString);
    const auto put = [&](const char *name, auto &&value) {
        const GZServiceString key(name);
        set->SetProperty(&key, &value);
    };
    put("number", gz::AnyUint32(7));
    put("flag", gz::AnyBoolean(1));
    put("text", gz::AnyString(*cRZString("words").AsInterface()));
    const cRZAutoRefCount<Serializer> serializer(new Serializer);
    cRZSerializableStream stream(kOrder);
    serializer->Write(static_cast<cIGZOStream *>(&stream), set.Get(), binary);
    return {stream.GetData(), stream.GetData() + stream.GetDataSize()};
}

struct SetRead {
    bool ok;
    uint32_t count;
};

template <class Serializer> SetRead ReadSet(const Bytes &bytes)
{
    const cRZAutoRefCount<Serializer> serializer(new Serializer);
    cRZSerializableStream stream(kOrder);
    Fill(stream, bytes);
    const NamedSet set(new cGZPropertySetString);
    const bool ok = serializer->Read(static_cast<cIGZIStream *>(&stream), set.Get());
    return {ok, set->GetCount()};
}

using Binary = cGZPropertySetSerializerBinaryString;
using Xml = cGZPropertySetSerializerString;

void BinarySetCuts(Test &t)
{
    const Bytes bytes = SampleSet<Binary>(1);
    const SetRead whole = ReadSet<Binary>(bytes);
    t.True("the whole set", whole.ok);
    t.Equal("its properties", whole.count, 3);
    size_t taken = 0;
    for (size_t length = 0; length < bytes.size(); ++length)
        taken += ReadSet<Binary>(Bytes(bytes.begin(), bytes.begin() + length)).ok;
    t.Equal("sets cut short that are taken", taken, 0);
}

void BinarySetFields(Test &t)
{
    const Bytes bytes = SampleSet<Binary>(1);
    const auto reads = [&](size_t at, uint32_t value) {
        Bytes changed = bytes;
        std::memcpy(&changed[at], &value, 4);
        return ReadSet<Binary>(changed);
    };
    t.True("a count too high", !reads(6, 4).ok);
    t.True("a huge count", !reads(6, 0x7fffffffu).ok);
    t.True("a type nobody has", !reads(10, 0x12345678u).ok);
    t.True("a name longer than the record", !reads(14, 0x10000u).ok);
    t.Equal("a count of none", reads(6, 0).count, 0);
}

void XmlSets(Test &t)
{
    const Bytes bytes = SampleSet<Xml>(0);
    const SetRead whole = ReadSet<Xml>(bytes);
    t.True("the whole XML", whole.ok);
    t.Equal("its properties", whole.count, 3);
    // All but what follows the root's end tag.
    size_t end = bytes.size();
    while (end != 0 && bytes[end - 1] != '>') --end;
    size_t taken = 0;
    for (size_t length = 1; length < end; ++length) taken += ReadSet<Xml>(Bytes(bytes.begin(), bytes.begin() + length)).ok;
    t.Equal("XML cut short that is taken", taken, 0);
    size_t answered = 0;
    Random random(101);
    for (int i = 0; i < 200; ++i, ++answered) ReadSet<Xml>(random.Damage(bytes, 5));
    t.Equal("every damaged document got an answer", answered, 200);
    for (const char *const value : {"<cGZPropertySetString><AnyUint32 key=\"a\" type=\"0xeb61e4f7\">99999999999999999999"
                                    "</AnyUint32></cGZPropertySetString>",
                                    "<cGZPropertySetString><AnyNothing key=\"a\">1</AnyNothing></cGZPropertySetString>",
                                    "<cGZPropertySetString><AnyUint32>1</AnyUint32></cGZPropertySetString>",
                                    "<cGZPropertySetString><cGZPropertySetString></cGZPropertySetString>",
                                    "<other/>"}) {
        const SetRead read = ReadSet<Xml>(BytesOf(value));
        t.True("an odd document leaves at most one property", read.count <= 1);
    }
}

// ---- variants from text ----

void Variants(Test &t)
{
    const char *const texts[] = {"", " ", "x", "-", "0x", "999999999999999999999999", "-999999999999999999999999",
                                 "1e999999", "nan", ",", ",,,,", "1,2,", "\xff\xfe", "true,false,maybe"};
    size_t answered = 0;
    for (const char *const text : texts) {
        for (uint32_t type = 0; type <= 0x0f; ++type) {
            for (const uint32_t kind : {type, type | 0x8000u}) {
                cRZVariant value;
                value.SetFromString(*cRZString(text).AsInterface(), kind, 4, ',');
                cRZString out;
                value.GetValString(*out.AsInterface(), 0, ',');
                ++answered;
            }
        }
    }
    t.Equal("every text and type got an answer", answered, std::size(texts) * 32);
    cRZVariant value;
    t.True("a type past the end", !value.SetFromString(*cRZString("1").AsInterface(), 0x11, 1, ','));
    t.True("an empty text", !value.SetFromString(*cRZString("").AsInterface(), cRZVariant::kTypeUint32, 1, ','));
    t.True("a sound one", value.SetFromString(*cRZString(" 12 ").AsInterface(), cRZVariant::kTypeUint32, 1, ','));
}

// ---- Lua ----

class Interpreter {
public:
    Interpreter()
    {
        void *made = nullptr;
        cGZLua5::Create(cIGZLua5::kIid, &made);
        mLua = static_cast<cIGZLua5 *>(made);
        mLua->Open(cIGZLua5::kOpenString | cIGZLua5::kOpenMath);
    }
    ~Interpreter()
    {
        mLua->Close();
        mLua->Release();
    }
    Interpreter(const Interpreter &) = delete;
    Interpreter &operator=(const Interpreter &) = delete;
    cIGZLua5Thread &Main() const { return *mLua->GetMainThread(); }
    int32_t Load(std::string_view text) const
    {
        const int32_t status = Main().LoadBuffer(text.data(), static_cast<uint32_t>(text.size()), "fuzz");
        Main().SetTop(0);
        return status;
    }
    bool Works() const
    {
        const int32_t status = Main().DoString("probe = 6 * 7 if probe ~= 42 then nothing() end");
        Main().SetTop(0);
        return status == 0;
    }

private:
    cIGZLua5 *mLua = nullptr;
};

void LuaSyntax(Test &t)
{
    const Interpreter lua;
    for (const char *const script : {"x = ", "x = 'unterminated", "x = [[unterminated", "--[[unterminated", "end",
                                     "function f(", "x = 3..2..", "local = 1", "if x then", "{{{{",
                                     "x = 'a\\", "return return", "\xff\xfe"}) {
        t.True(std::string("refused: ") + script, lua.Load(script) != 0);
    }
    t.True("still works", lua.Works());
}

void LuaDeep(Test &t)
{
    const Interpreter lua;
    t.True("expressions too deep", lua.Load("x = " + std::string(20000, '(') + "1" + std::string(20000, ')')) != 0);
    std::string blocks;
    for (int i = 0; i < 20000; ++i) blocks += "do ";
    t.True("blocks too deep", lua.Load(blocks) != 0);
    t.True("a huge number", lua.Load("x = " + std::string(10000, '9')) == 0);
    t.True("a long name", lua.Load(std::string(100000, 'n') + " = 1") == 0);
    t.True("still works", lua.Works());
}

void LuaNoise(Test &t)
{
    const Interpreter lua;
    Random random(111);
    static constexpr std::string_view kAlphabet = "()[]{}\"'-=+*/.,;:<>~ \nabcdefgnorstuxl0123456789#%^\\";
    size_t refused = 0, answered = 0;
    for (int i = 0; i < 500; ++i, ++answered) {
        std::string script;
        for (uint32_t n = 1 + random.Below(80); n != 0; --n) script += kAlphabet[random.Below(kAlphabet.size())];
        refused += lua.Load(script) != 0;
    }
    t.Equal("every script got an answer", answered, 500);
    t.True("most are no programs", refused > 250);
    t.True("still works", lua.Works());
}

void LuaBinaryHeads(Test &t)
{
    // A compiled chunk's mark with a header that is not this build's.
    const Interpreter lua;
    for (const std::string &chunk : {std::string("\x1bLua", 4), std::string("\x1bLua\x51", 5),
                                     std::string("\x1bLuaP\x07", 6), std::string("\x1bXYZ", 4), std::string("\x1b", 1)})
        t.True("a foreign or cut chunk is refused", lua.Load(chunk) != 0);
    t.True("still works", lua.Works());
}

} // namespace

Area FormatFuzz()
{
    return {"saved records and scripts",
            {{"stream: reads past the end", StreamShortReads},
             {"stream: a length longer than the record", StreamBadLengths},
             {"BHAV: cut at every byte", TreeCuts},
             {"BHAV: node counts out of range", TreeCounts},
             {"BHAV: damaged and noise", TreeDamaged},
             {"property sets: binary cut at every byte", BinarySetCuts},
             {"property sets: binary fields out of range", BinarySetFields},
             {"property sets: XML", XmlSets},
             {"variants from text", Variants},
             {"Lua: syntax errors", LuaSyntax},
             {"Lua: very deep and very long", LuaDeep},
             {"Lua: noise", LuaNoise},
             {"Lua: compiled chunk headers", LuaBinaryHeads}}};
}

} // namespace golden
