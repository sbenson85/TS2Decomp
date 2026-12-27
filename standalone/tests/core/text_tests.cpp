// Strings (cRZString, the UTF-8 conversions), .ini files (cRZIniFile) and XML documents (cGZExpatXmlParser).
#include "harness.h"

#include "gz/cGZExpatXmlParser.h"
#include "rz/RZTextConvert.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZString.h"

#include <cstring>
#include <utility>

namespace golden {
namespace {

// ---- cRZString ----

void StringEditing(Test &t)
{
    cRZString text("Pleasantview");
    text.Append(", population ")->Append(cRZString("24"))->Append("!!!", 1);
    t.Equal("Append", text.ToChar(), "Pleasantview, population 24!");
    t.Equal("Strlen", text.Strlen(), 28);
    text.Insert(0, "Old ", 4);
    t.Equal("Insert", text.ToChar(), "Old Pleasantview, population 24!");
    text.Replace(0, "New", 3);
    t.Equal("Replace, the same length", text.ToChar(), "New Pleasantview, population 24!");
    text.Replace(4, "Strange", 8);
    t.Equal("Replace, shorter", text.ToChar(), "New Strangeview, population 24!");
    text.Erase(15, 100);
    t.Equal("Erase past the end", text.ToChar(), "New Strangeview");
    text.Resize(3);
    t.Equal("Resize", text.ToChar(), "New");

    const cRZString whole("Bella Goth");
    t.Equal("a substring", cRZString(whole, 6, 3).ToChar(), "Got");
    t.Equal("a substring to the end", cRZString(whole, 6).ToChar(), "Goth");

    text.FromChar(nullptr);
    t.True("a null text empties the string", text.IsEmpty());
}

void StringComparing(Test &t)
{
    const cRZString text("Bella Goth");
    t.Equal("IsEqual", text.IsEqual("Bella Goth", true), true);
    t.Equal("IsEqual, other case", text.IsEqual("BELLA goth", true), false);
    t.Equal("IsEqual ignoring case", text.IsEqual("BELLA goth", false), true);
    t.Equal("IsEqual of a prefix", text.IsEqual("Bella", false), false);
    t.True("CompareTo a later text", text.CompareTo("Cassandra", true) < 0);
    t.True("CompareTo an earlier text", text.CompareTo("Alexander", true) > 0);
    t.Equal("CompareTo a prefix is the difference in length", text.CompareTo("Bella", true), 5);
    t.Equal("CompareTo ignoring case", text.CompareTo("bella GOTH", false), 0);

    const cRZString path("Objects/Chairs/chair.package");
    t.Equal("Find", path.Find("chair", 0, true), 15);
    t.Equal("Find ignoring case", path.Find("chair", 0, false), 8);
    t.Equal("Find from a position", path.Find("chair", 9, false), 15);
    t.Equal("Find nothing", path.Find("table", 0, false), -1);
    t.Equal("RFind", path.RFind("/", 0xffffffffu, true), 14);
    t.Equal("StartsWith", path.StartsWith("objects", 7, true), false);
    t.Equal("StartsWith ignoring case", path.StartsWith("objects", 7, false), true);
    t.Equal("EndsWith", rzstring::EndsWith(path, ".PACKAGE", 8, false), true);
}

void StringTrimmingAndSplitting(Test &t)
{
    cRZString text("\t  Motives \t");
    rzini::TrimLeading(text);
    t.Equal("TrimLeading", text.ToChar(), "Motives \t");
    rzini::TrimTrailing(text);
    t.Equal("TrimTrailing", text.ToChar(), "Motives");
    cRZString blank(" \t ");
    rzini::TrimBoth(blank);
    t.Equal("TrimBoth of blanks", blank.ToChar(), "");

    cRZString list("hunger,bladder,energy"), first;
    t.Equal("SplitAt", list.SplitAt(',', first), true);
    t.Equal("SplitAt, the first part", first.ToChar(), "hunger");
    t.Equal("SplitAt, the rest", list.ToChar(), "bladder,energy");
    t.Equal("SkipPast", list.SkipPast(','), true);
    t.Equal("SkipPast, the rest", list.ToChar(), "energy");
    t.Equal("SplitAt without a separator", list.SplitAt(',', first), false);
    t.Equal("SplitAt without a separator, the first part", first.ToChar(), "energy");
    t.Equal("SplitAt without a separator, the rest", list.ToChar(), "");
}

void StringFormatting(Test &t)
{
    cRZString text;
    text.Sprintf("%s has %d Simoleons (%+.2f%%), id 0x%08X", "Mortimer", 20000, 1.5, 0xBEEFu);
    t.Equal("Sprintf", text.ToChar(), "Mortimer has 20000 Simoleons (+1.50%), id 0x0000BEEF");
    // Up to 255 characters are formatted in a buffer on the stack; at 256 and above the string itself grows.
    for (const int width : {255, 256, 257, 5000}) {
        text.Sprintf("%*d", width, 7);
        const std::string expected = std::string(width - 1, ' ') + "7";
        t.Equal("Sprintf, " + std::to_string(width) + " characters", text.ToChar(), expected);
    }
}

void StringUtf8(Test &t)
{
    // "Zoë" (2 bytes), "€" (3 bytes) and the Japanese "シム".
    const cRZString text("Zo\xc3\xab \xe2\x82\xac \xe3\x82\xb7\xe3\x83\xa0");
    const std::u16string wide = RZText::ToUtf16(text);
    t.True("ToUtf16", wide == u"Zo\u00eb \u20ac \u30b7\u30e0");

    char back[32] = {};
    uint32_t length = sizeof back;
    const auto units = static_cast<uint32_t>(wide.size());
    const uint32_t used = RZText::Convert(wide.data(), units, RZText::kUtf16, back, &length, RZText::kUtf8);
    t.Equal("Convert to UTF-8, the units read", used, 8);
    t.Equal("Convert to UTF-8", std::string(back, length), text.ToChar());

    // The game's own codec: a character outside the 16-bit range keeps its low 16 bits only.
    t.True("ToUtf16 of U+1F600", RZText::ToUtf16(cRZString("\xf0\x9f\x98\x80")) == std::u16string(1, char16_t{0xf600}));

    // Case conversion touches ASCII letters only and leaves the bytes of others alone.
    cRZString mixed("Zo\xc3\x8b GOTH");
    rzstring::LowerCase(mixed);
    t.Equal("LowerCase", mixed.ToChar(), "zo\xc3\x8b goth");
    rzstring::UpperCase(mixed);
    t.Equal("UpperCase", mixed.ToChar(), "ZO\xc3\x8b GOTH");
}

// ---- cRZIniFile ----

constexpr char kIniText[] = "; settings of a test\r\n"
                            "[Graphics]\r\n"
                            "  Width = 1024  \r\n"
                            "height=768\r\n"
                            ";height=600\r\n"
                            "\r\n"
                            "Title = The Sims = 2\r\n"
                            "Empty =\r\n"
                            "[Sound Settings]\r\n"
                            "Volume = -12\r\n"
                            "Mask = 00FF7a10\r\n"
                            "Volume = 99\r\n";

std::string IniValue(cRZIniFile &ini, const char *section, const char *key)
{
    cRZString value;
    return ini.GetString(cRZString(section), cRZString(key), &value) ? value.ToChar() : "(none)";
}

void IniReading(Test &t)
{
    const TemporaryFile file(".ini");
    file.Write(kIniText);
    cRZIniFile ini(cRZString(file.Path().c_str()));

    t.Equal("a value without its blanks", IniValue(ini, "Graphics", "Width"), "1024");
    t.Equal("names in any case", IniValue(ini, "GRAPHICS", "Height"), "768");
    t.Equal("a value with an equals sign", IniValue(ini, "graphics", "title"), "The Sims = 2");
    t.Equal("an empty value", IniValue(ini, "graphics", "empty"), "");
    t.Equal("a key of another section", IniValue(ini, "graphics", "volume"), "(none)");
    t.Equal("a missing section", IniValue(ini, "network", "volume"), "(none)");
    t.Equal("the first of two equal keys", IniValue(ini, "sound settings", "volume"), "-12");
    t.Equal("HasSection", ini.HasSection(cRZString("sound SETTINGS")), true);
    t.Equal("HasSection of a missing one", ini.HasSection(cRZString("network")), false);

    int32_t number = 0;
    t.Equal("GetLong", ini.GetLong(cRZString("Sound Settings"), cRZString("Volume"), &number), true);
    t.Equal("GetLong, the value", number, -12);
    uint8_t mask[4] = {};
    t.Equal("GetBinary", ini.GetBinary(cRZString("Sound Settings"), cRZString("Mask"), mask, sizeof mask), 4);
    t.Equal("GetBinary, the bytes", Hex(mask[0] << 24 | mask[1] << 16 | mask[2] << 8 | mask[3]), "0x00ff7a10");

    std::string keys; // a key without a value is left out
    ini.ForEachKey(
        cRZString("graphics"),
        [](const cIGZString *key, const cIGZString *value, void *context) {
            *static_cast<std::string *>(context) += std::string(key->ToChar()) + "=" + value->ToChar() + "|";
        },
        &keys);
    t.Equal("ForEachKey", keys, "Width=1024|height=768|Title=The Sims = 2|");
}

void IniWriting(Test &t)
{
    const TemporaryFile file(".ini");
    const cRZString path(file.Path().c_str());
    const cRZString lot("Lot"), family("Family");
    {
        cRZIniFile ini(path);
        const uint8_t bytes[] = {0xde, 0xad, 0x01};
        t.True("SetString in a new file", ini.SetString(lot, cRZString("Name"), cRZString("165 Sim Lane")));
        t.True("SetLong in a new section", ini.SetLong(family, cRZString("Funds"), 20000));
        t.True("SetString before the next section", ini.SetString(lot, cRZString("Zone"), cRZString("residential")));
        t.True("SetString over a value", ini.SetString(lot, cRZString("name"), cRZString("Goth Manor")));
        t.True("SetBinary", ini.SetBinary(family, cRZString("Crest"), bytes, sizeof bytes));
        t.Equal("SetString without a key", ini.SetString(lot, cRZString(""), cRZString("x")), false);
    }
    // Writing a value again also takes the blank lines after it (here the one that came with the second section).
    const std::vector<uint8_t> written = file.Read();
    t.Equal("the file", std::string(written.begin(), written.end()),
            "[Lot]\r\nname = Goth Manor\r\nZone = residential\r\n[Family]\r\nFunds = 20000\r\nCrest = DEAD01\r\n");

    cRZIniFile again(path);
    t.Equal("read back, a text", IniValue(again, "lot", "name"), "Goth Manor");
    int32_t funds = 0;
    t.True("read back, GetLong", again.GetLong(family, cRZString("funds"), &funds));
    t.Equal("read back, a number", funds, 20000);
}

// ---- cGZExpatXmlParser ----

// Writes down each call the parser makes on its handlers. The parser holds references; the object lives on the stack.
class XmlLog final : public cIGZExpatContentHandler,
                     public cIGZExpatCommentHandler,
                     public cIGZExpatProcessingInstructionHandler {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++mReferences; }
    uint32_t Release() override { return --mReferences; }

    bool StartElement(const char *name, const char **attributes, uint32_t count, uint32_t) override
    {
        mText += std::string("<") + name;
        for (uint32_t i = 0; i + 1 < count; i += 2) mText += std::string(" ") + attributes[i] + "=" + attributes[i + 1];
        mText += ">";
        return true;
    }
    bool EndElement(const char *name) override
    {
        mText += std::string("</") + name + ">";
        return true;
    }
    bool CharacterData(const char *text, uint32_t length) override
    {
        mText.append(text, length);
        return true;
    }
    bool StartCdataSection() override
    {
        mText += "{";
        return true;
    }
    bool EndCdataSection() override
    {
        mText += "}";
        return true;
    }
    bool Comment(const char *data) override
    {
        mText += std::string("(comment:") + data + ")";
        return true;
    }
    bool ProcessingInstruction(const char *target, const char *data) override
    {
        mText += std::string("(") + target + ":" + data + ")";
        return true;
    }

    std::string mText;
    uint32_t mReferences = 0;
};

struct XmlResult {
    bool parsed = false;
    std::string log;
    uint32_t error = 0;
    std::string message;
    int32_t line = 0, column = 0, byteIndex = 0;
    uint32_t referencesLeft = 0;
};

XmlResult ParseXml(const char *document, bool ignoreNamespaces = true)
{
    XmlResult result;
    XmlLog log;
    cIGZExpatXmlParser *const parser = cGZExpatXmlParserAdapters::Create();
    parser->AddRef();
    parser->SetIgnoreNamespaces(ignoreNamespaces);
    parser->SetContentHandler(&log);
    parser->SetCommentHandler(&log);
    parser->SetProcessingInstructionHandler(&log);
    result.parsed = parser->Parse(document, static_cast<uint32_t>(std::strlen(document)), true);
    result.log = log.mText;
    result.error = parser->GetErrorCode();
    result.line = parser->GetCurrentLineNumber();
    result.column = parser->GetCurrentColumnNumber();
    result.byteIndex = parser->GetCurrentByteIndex();
    cRZString message;
    if (parser->GetErrorString(message, result.error)) result.message = message.ToChar();
    parser->Release();
    result.referencesLeft = log.mReferences;
    return result;
}

void XmlEvents(Test &t)
{
    const XmlResult result = ParseXml("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                                      "<!DOCTYPE lot [<!ATTLIST wall height CDATA \"16\">]>\n"
                                      "<lot name='Goth &amp; Sons' id=\"7\"><!-- walls --><wall/>"
                                      "<note>Zo\xc3\xab &lt;3 &#8364;"
                                      "<![CDATA[<raw> & ]]></note><?tool run fast?></lot>");
    t.Equal("Parse", result.parsed, true);
    t.Equal("the calls", result.log,
            "<lot name=Goth & Sons id=7>(comment: walls )<wall height=16></wall>"
            "<note>Zo\xc3\xab <3 \xe2\x82\xac{<raw> & }</note>(tool:run fast)</lot>");
    t.Equal("no error", result.error, cIGZExpatXmlParser::kErrorNone);
    t.Equal("the references on the handlers are given back", result.referencesLeft, 0);

    const char *const withNamespaces = "<a:x xmlns:a='urn:sims'><y/></a:x>";
    t.Equal("namespaces ignored", ParseXml(withNamespaces, true).log, "<a:x xmlns:a=urn:sims><y></y></a:x>");
    t.Equal("namespaces resolved", ParseXml(withNamespaces, false).log, "<urn:sims@x><y></y></urn:sims@x>");
}

void XmlErrors(Test &t)
{
    struct Case {
        const char *document;
        cIGZExpatXmlParser::Error error;
        const char *message;
        int32_t line, column, byteIndex;
        const char *log; // the calls made before the error
    };
    const Case cases[] = {
        {"<a>\n  <b></a>", cIGZExpatXmlParser::kErrorTagMismatch, "mismatched tag", 2, 7, 11, "<a>\n  <b>"},
        {"<a x='1' x='2'/>", cIGZExpatXmlParser::kErrorDuplicateAttribute, "duplicate attribute", 1, 9, 9, ""},
        {"<a/><b/>", cIGZExpatXmlParser::kErrorJunkAfterDocElement, "junk after document element", 1, 4, 4, "<a></a>"},
        {"<a>&none;</a>", cIGZExpatXmlParser::kErrorUndefinedEntity, "undefined entity", 1, 3, 3, "<a>"},
        {"<a><![CDATA[x", cIGZExpatXmlParser::kErrorUnclosedCdataSection, "unclosed CDATA section", 1, 13, 13, "<a>{x"},
        {"<a", cIGZExpatXmlParser::kErrorUnclosedToken, "unclosed token", 1, 0, 0, ""},
        {" ", cIGZExpatXmlParser::kErrorNoElements, "no element found", 1, 1, 1, ""},
    };
    for (const Case &c : cases) {
        const std::string name = std::string("'") + c.document + "', ";
        const XmlResult result = ParseXml(c.document);
        t.Equal(name + "Parse", result.parsed, false);
        t.Equal(name + "the error", result.error, c.error);
        t.Equal(name + "its text", result.message, c.message);
        t.Equal(name + "the line", result.line, c.line);
        t.Equal(name + "the column", result.column, c.column);
        t.Equal(name + "the byte", result.byteIndex, c.byteIndex);
        t.Equal(name + "the calls", result.log, c.log);
    }
}

} // namespace

Area TextTests()
{
    return {"Strings, .ini and XML files",
            {{"cRZString: editing", &StringEditing},
             {"cRZString: comparing and searching", &StringComparing},
             {"cRZString: trimming and splitting", &StringTrimmingAndSplitting},
             {"cRZString: formatting", &StringFormatting},
             {"UTF-8 text", &StringUtf8},
             {"cRZIniFile: reading", &IniReading},
             {"cRZIniFile: writing", &IniWriting},
             {"cGZExpatXmlParser: the handlers' calls", &XmlEvents},
             {"cGZExpatXmlParser: errors and their positions", &XmlErrors}}};
}

} // namespace golden
