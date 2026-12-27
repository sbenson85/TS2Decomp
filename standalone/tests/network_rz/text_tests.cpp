// cRZString (comparing, searching, editing, formatting, splitting), its substrings, wildcards, encodings, line breaking,
// the shared number and list parsers and the string-key hashes.
#include "areas.h"

#include "rz/RZTextBreak.h"
#include "rz/RZTextConvert.h"
#include "rz/RZTextParse.h"
#include "rz/RZWildcard.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZString.h"
#include "rz/cRZStringSub.h"
#include "ts/cTSPersistSystem.h"

#include <cstdint>
#include <string>

namespace golden {
namespace {

// The bytes of a UTF-16 text in hexadecimal units.
std::string Units(const std::u16string &text)
{
    std::string out;
    for (const char16_t unit : text) {
        char word[8];
        std::snprintf(word, sizeof word, "%04x ", static_cast<unsigned>(unit));
        out += word;
    }
    return out;
}

std::string Hex64(uint64_t value)
{
    char text[24];
    std::snprintf(text, sizeof text, "%016llx", static_cast<unsigned long long>(value));
    return text;
}

int Sign(int value) { return value < 0 ? -1 : value > 0 ? 1 : 0; }

// The group names' service, which the key parser keeps a pointer to.
class Translator : public nRZSceneGraph::cGroupNameTranslationProvider {
public:
    uint32_t GetGroupIdForPathChars(const char *path) override
    {
        mAsked += std::string("[") + path + "]";
        return 0x1000 + static_cast<uint32_t>(std::strlen(path));
    }
    uint32_t Release() override { return 1; }
    std::string mAsked;
};

void Comparisons(Test &t)
{
    const cRZString text("Hello World");
    t.True("same", text.IsEqual("Hello World", true));
    t.True("case matters", !text.IsEqual("hello world", true));
    t.True("or not", text.IsEqual("hello world", false));
    t.True("a length given", !text.IsEqual("Hello World", 5, true));
    t.True("other string", text.IsEqual(cRZString("HELLO WORLD"), false));
    t.Equal("equal", text.CompareTo("Hello World", true), 0);
    t.Equal("longer sorts after its prefix", text.CompareTo("Hello", true), 6);
    t.Equal("shorter sorts before", text.CompareTo("Hello World!", true), -1);
    t.Equal("first difference", Sign(text.CompareTo("Help", true)), -1);
    t.Equal("case ignored", text.CompareTo("HELLO WORLD", false), 0);
    t.Equal("upper case first", Sign(text.CompareTo("hello", true)), -1);
    t.True("starts with", text.StartsWith("hel", 3, false));
    t.True("case sensitive start", !text.StartsWith("hel", 3, true));
    t.True("longer than the string", !text.StartsWith("Hello World and more", 20, true));
}

void Searching(Test &t)
{
    const cRZString text("abcABCabc");
    t.Equal("first", text.Find("abc", 0, true), 0);
    t.Equal("from a position", text.Find("abc", 1, true), 6);
    t.Equal("ignoring case", text.Find("abc", 1, false), 3);
    t.Equal("missing", text.Find("abd", 0, true), -1);
    t.Equal("past the end", text.Find("a", 100, true), -1);
    t.Equal("last", text.RFind("abc", 0xffffffff, true), 6);
    t.Equal("last before", text.RFind("abc", 5, true), 0);
    t.Equal("last ignoring case", text.RFind("ABC", 5, false), 3);
    t.Equal("by string", text.Find(cRZString("Ca"), 0, true), 5);
    t.Equal("by string, last", text.RFind(cRZString("c"), 0xffffffff, false), 8);
}

void Editing(Test &t)
{
    cRZString text("one three");
    text.Insert(4, cRZString("two "));
    t.Equal("insert", text.mString, "one two three");
    text.Insert(0, "zero one", 5);
    t.Equal("insert part", text.mString, "zero one two three");
    text.Erase(0, 5);
    t.Equal("erase", text.mString, "one two three");
    text.Replace(4, "2", 3);
    t.Equal("replace", text.mString, "one 2 three");
    text.Replace(4, cRZString("II"));
    t.Equal("replace by a string", text.mString, "one IIthree");
    text.Append(" four", 3);
    text.Append(static_cast<const char *>(nullptr));
    text += "!";
    t.Equal("append", text.mString, "one IIthree fo!");
    text.Resize(3);
    t.Equal("shorter", text.mString, "one");
    text.Resize(5);
    t.Equal("longer is NUL filled", text.Strlen(), 5u);
    text.FromChar(nullptr);
    t.True("emptied", text.IsEmpty());
    text.FromChar("abcdef", 4);
    t.Equal("part", text.mString, "abcd");
}

void Formatting(Test &t)
{
    cRZString text("old");
    text.Sprintf("%d/%s/%08x", -5, "x", 0xbeefu);
    t.Equal("values", text.mString, "-5/x/0000beef");
    const std::string long300(300, 'y');
    text.Sprintf("<%s>", long300.c_str());
    t.Equal("past the small buffer", text.Strlen(), 302u);
    t.Equal("its ends", text.mString.substr(0, 2) + text.mString.substr(300), "<yy>");
    const std::string exact(256, 'z');
    text.Sprintf("%s", exact.c_str());
    t.Equal("exactly the buffer", text.Strlen(), 256u);
    text.Sprintf("");
    t.True("nothing", text.IsEmpty());
}

void Splitting(Test &t)
{
    cRZString text("key=value=more"), head;
    t.True("split", text.SplitAt('=', head));
    t.Equal("head", head.mString, "key");
    t.Equal("tail", text.mString, "value=more");
    t.True("skip", text.SkipPast('='));
    t.Equal("after it", text.mString, "more");
    t.True("no separator", !text.SplitAt('=', head));
    t.Equal("all goes out", head.mString, "more");
    t.True("nothing stays", text.IsEmpty());
    cRZString other("abc");
    t.True("nothing to skip", !other.SkipPast(','));
    t.True("all dropped", other.IsEmpty());
}

void Substrings(Test &t)
{
    const cRZString text("substring");
    alignas(cRZString) unsigned char storage[sizeof(cRZString)];
    auto *const out = reinterpret_cast<cRZString *>(storage);
    const auto take = [out](cRZString *made) {
        const std::string value = made->mString;
        out->Destruct();
        return value;
    };
    t.Equal("mid", take(Sub(text).Mid(out, 3, 3)), "str");
    t.Equal("mid to the end", take(Sub(text).Mid(out, 6, 100)), "ing");
    t.Equal("mid past the end", take(Sub(text).Mid(out, 9, 1)), "");
    t.Equal("left", take(Sub(text).Left(out, 3)), "sub");
    t.Equal("left all", take(Sub(text).Left(out, 99)), "substring");
    t.Equal("right", take(Sub(text).Right(out, 4)), "ring");
    t.Equal("right all", take(Sub(text).Right(out, 99)), "substring");
}

void CaseFolding(Test &t)
{
    cRZString text("MiXed 123 \xc4");
    rzstring::LowerCase(text);
    t.Equal("lower", text.mString, "mixed 123 \xc4");
    rzstring::UpperCase(text);
    t.Equal("upper", text.mString, "MIXED 123 \xc4");
    t.True("ends with", rzstring::EndsWith(text, "123 \xc4", 5, true));
    t.True("case matters", !rzstring::EndsWith(text, "mixed 123 \xc4", 11, true));
    t.True("or not", rzstring::EndsWith(text, "mixed 123 \xc4", 11, false));
    t.True("longer than the string", !rzstring::EndsWith(text, "a much longer text", 18, false));
}

void Wildcards(Test &t)
{
    t.True("exact", RZWildcard::Match("file.txt", "file.txt"));
    t.True("one character", RZWildcard::Match("file.txt", "f?le.txt"));
    t.True("a run", RZWildcard::Match("file.txt", "*.txt"));
    t.True("an empty run", RZWildcard::Match("file.txt", "file*.txt"));
    t.True("two runs", RZWildcard::Match("abcXdefYgh", "a*X*Y*h"));
    t.True("a final star", RZWildcard::Match("anything", "any*"));
    t.True("too short", !RZWildcard::Match("ab", "ab?"));
    t.True("case matters", !RZWildcard::Match("File", "file"));
    t.True("insensitive", RZWildcard::MatchCase("File", "f*E", 0));
    t.True("sensitive", !RZWildcard::MatchCase("File", "f*E", 1));
    const cRZString name("Lot_07"), pattern("lot_??");
    t.True("strings", RZWildcard::MatchCaseString(name.AsInterface(), pattern.AsInterface(), 0));
    t.True("strings, sensitive", !RZWildcard::MatchCaseString(name.AsInterface(), pattern.AsInterface(), 1));
}

void Utf8AndUtf16(Test &t)
{
    // a, e acute, the euro sign, a character outside the basic plane
    const cRZString text("a\xc3\xa9\xe2\x82\xac\xf0\x9f\x98\x80");
    // The game's decoder keeps the low 16 bits of the last.
    t.Equal("units", Units(RZText::ToUtf16(text)), "0061 00e9 20ac f600 ");
    const char16_t wide[] = u"a\x00e9\x20ac";
    char narrow[16] = {};
    uint32_t length = sizeof narrow;
    t.Equal("consumed", RZText::Convert(wide, 3, RZText::kUtf16, narrow, &length, RZText::kUtf8), 3u);
    t.Equal("back to UTF-8", std::string(narrow, length), "a\xc3\xa9\xe2\x82\xac");
    char ascii[8] = {};
    length = sizeof ascii;
    t.Equal("ASCII", RZText::Convert("abc", 3, RZText::kUtf8, ascii, &length, RZText::kAscii), 3u);
    t.Equal("its bytes", std::string(ascii, length), "abc");
    cRZString out;
    t.True("same encoding copies", RZText::ConvertStringToString(text, out, RZText::kDefault));
    t.Equal("unchanged", out.mString, text.mString);
    char cut[4] = {};
    length = 2;
    t.Equal("cut to the room", RZText::ConvertString(text, cut, &length, RZText::kUtf8), 2u);
    t.Equal("two bytes", std::string(cut, length), "a\xc3");
}

void LineBreaking(Test &t)
{
    t.True("a full stop starts no line", !RZText::CanStartLine('.'));
    t.True("a letter does", RZText::CanStartLine('a'));
    t.True("an opening bracket ends none", !RZText::CanEndLine('('));
    t.True("a letter does", RZText::CanEndLine('a'));
    t.True("line breaks", RZText::IsLineBreakChar(10) && RZText::IsLineBreakChar(0x2028));
    t.True("a space is none", !RZText::IsLineBreakChar(' '));
    t.True("break after a space", RZText::IsBreakSpace(' ') && RZText::IsBreakSpace('-') && RZText::IsBreakSpace(0x3000));
    t.True("not after a letter or a newline", !RZText::IsBreakSpace('a') && !RZText::IsBreakSpace(10));
    t.True("a Thai mark", RZText::IsThaiMark(0x0e34));
    t.True("a consonant is none", !RZText::IsThaiMark(0x0e01));
    const uint16_t word[] = {'h', 'i', ' ', 'x'};
    t.Equal("a cluster up to the space", RZText::ClusterLength(word, 4), 3u);
    t.Equal("no text", RZText::ClusterLength(word, 0), 0u);
    const uint16_t thai[] = {0x0e01, 0x0e34, 0x0e48, 0x0e33, 'a'};
    t.Equal("a Thai syllable", RZText::ThaiClusterLength(thai, 5), 4u);
}

void Numbers(Test &t)
{
    t.Equal("hex", Hex64(rztext::ParseHex64("  0xDEADbeefCAFE rest")), "0000deadbeefcafe");
    t.Equal("no prefix", Hex64(rztext::ParseHex64("ff")), "00000000000000ff");
    t.Equal("no digits", Hex64(rztext::ParseHex64("xyz")), "0000000000000000");
    t.Equal("decimal", Hex64(rztext::ParseInt64("12345")), "0000000000003039");
    t.Equal("negative", Hex64(rztext::ParseInt64(" -2")), "fffffffffffffffe");
    t.Equal("octal", Hex64(rztext::ParseInt64("017")), "000000000000000f");
    t.Equal("hex prefix", Hex64(rztext::ParseInt64("+0x1F")), "000000000000001f");
    t.Equal("stops at a digit of no base", Hex64(rztext::ParseInt64("19z")), "0000000000000013");
    const char *end = nullptr;
    const char *const text = " -12.5e2xyz";
    t.Equal("double", rztext::ReadDouble(text, &end), -1250.0);
    t.Equal("end", std::string(end), "xyz");
    t.Equal("negative exponent", rztext::ParseDouble("5e-1"), 0.5);
    t.Equal("strtod", rztext::ParseStrtod("2.25!"), 2.25);
    t.Equal("32 bits", StringKeyParser::ParseNumber("0x1234abcd"), 0x1234abcdu);
    t.Equal("32 bits, decimal", StringKeyParser::ParseNumber("77"), 77u);
}

std::string Split(const char *text, char separator, uint32_t room)
{
    cRZString parts[6];
    uint32_t count = room;
    const bool all = rztext::SplitText(text, static_cast<uint32_t>(std::strlen(text)), separator, parts, &count);
    std::string out = all ? "" : "more:";
    for (uint32_t i = 0; i < count; ++i) out += "[" + parts[i].mString + "]";
    return out;
}

void Lists(Test &t)
{
    t.Equal("commas", Split("  a , b,c ", ',', 6), "[a][b][c ]");
    t.Equal("spaces and tabs", Split("one\t two  three", ' ', 6), "[one][two][three]");
    t.Equal("quotes guard", Split("\"a,b\",c", ',', 6), "[a,b][c]");
    t.Equal("empty parts", Split("a,,b", ',', 6), "[a][][b]");
    t.Equal("too many", Split("a,b,c", ',', 2), "more:[a][b]");
    t.Equal("blank", Split("   ", ',', 6), "");
}

void KeyHashes(Test &t)
{
    // The published check values of CRC-24 (OpenPGP) and CRC-32/MPEG-2.
    t.Equal("CRC24", StringKeyParser::Crc24("123456789", false), 0x21cf02u);
    t.Equal("CRC32", StringKeyParser::Crc32("123456789", false), 0x0376e6e7u);
    t.Equal("CRC32 of bytes", StringKeyParser::Crc32OfBytes("123456789", 9), 0x0376e6e7u);
    t.Equal("nothing", StringKeyParser::Crc32OfBytes("", 0), 0xffffffffu);
    t.Equal("lower case", StringKeyParser::Crc24("AbC", true), StringKeyParser::Crc24("abc", false));
    t.True("unless asked", StringKeyParser::Crc24("ABC", false) != StringKeyParser::Crc24("abc", false));
    t.Equal("lower case, 32", StringKeyParser::Crc32("AbC", true), StringKeyParser::Crc32("abc", false));
}

std::string Key(const char *text, uint32_t preset)
{
    StringKeyParser::Result result = {};
    StringKeyParser::ParseKey(&result, text, preset, nullptr);
    char out[64];
    std::snprintf(out, sizeof out, "%u %08x %08x %08x", result.value, result.id, result.hash24, result.crc32);
    return out;
}

void Keys(Test &t)
{
    const uint32_t hash = StringKeyParser::Crc24("thing", true) | 0xff000000;
    const uint32_t crc = StringKeyParser::Crc32("thing", true);
    const auto expected = [hash, crc](uint32_t id) {
        char out[64];
        std::snprintf(out, sizeof out, "9 %08x %08x %08x", id, hash, crc);
        return std::string(out);
    };
    t.Equal("a bare text", Key("thing", 9), expected(0x1c0532fa));
    t.Equal("a leading mark", Key("!Thing", 9), expected(0x1c0532fa));
    t.Equal("a number", Key("#0x1234!thing", 9), expected(0x1234));
    t.Equal("a second mark", Key("##77!thing", 9), expected(77));
    t.Equal("no text", Key("#5!", 3), "3 00000005 00000000 00000000");

    Translator translator;
    ts2_rva_10f8f2c = static_cast<nRZSceneGraph::cGroupNameTranslationProvider *>(&translator);
    t.Equal("a name", Key("Group!thing", 9), expected(0x1005));
    StringKeyParser::Result result = {};
    StringKeyParser::ParseKey(&result, "*!thing", 9, "lot.package");
    t.Equal("the other file's name", result.id, 0x100bu);
    t.Equal("asked", translator.mAsked, "[Group][lot.package]");
    ts2_rva_10f8f2c = nullptr;
}

} // namespace

Area StringTests()
{
    return {"strings and text",
            {{"comparisons", Comparisons},
             {"searching", Searching},
             {"editing", Editing},
             {"formatting", Formatting},
             {"splitting", Splitting},
             {"substrings", Substrings},
             {"case folding", CaseFolding},
             {"wildcards", Wildcards},
             {"UTF-8 and UTF-16", Utf8AndUtf16},
             {"line breaking", LineBreaking},
             {"numbers", Numbers},
             {"separated lists", Lists},
             {"key hashes", KeyHashes},
             {"key texts", Keys}}};
}

} // namespace golden
