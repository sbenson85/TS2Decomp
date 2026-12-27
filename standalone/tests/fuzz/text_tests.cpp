// .ini files (cRZIniFile), XML (cGZExpatXmlParser) and command scripts (the command parser) that are badly formed.
#include "fuzz.h"

#include "gz/cBaseParser.h"
#include "gz/cGZExpatXmlParser.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZString.h"

#include <algorithm>

namespace golden {
namespace {

using namespace fuzz;

// ---- cRZIniFile ----

std::string Value(cRZIniFile &ini, const char *section, const char *key)
{
    cRZString value;
    return ini.GetString(cRZString(section), cRZString(key), value.AsInterface()) ? value.mString : "(none)";
}

void IniMalformed(Test &t)
{
    const TempFile file(".ini");
    file.Write(BytesOf("novalue\n[unterminated\nkey=1\n[]\nx=2\n[ok]\n=nokey\nbare\nkey==3\n[late"));
    cRZIniFile ini(cRZString(file.Path().c_str()));
    t.True("a section without its bracket is none", !ini.HasSection(cRZString("unterminated")));
    t.True("an empty name is none", !ini.HasSection(cRZString("")));
    t.True("the sound section", ini.HasSection(cRZString("ok")));
    t.Equal("a value with a second equals sign", Value(ini, "ok", "key"), "=3");
    t.Equal("a line without a value", Value(ini, "ok", "bare"), "(none)");
}

void IniNulsAndLongLines(Test &t)
{
    const TempFile file(".ini");
    Bytes text = BytesOf("[a]\nk=1");
    text.push_back(0);
    const Bytes rest = BytesOf("2\nlong=" + std::string(70000, 'x') + "\n[" + std::string(5000, 's') + "]\nz=1\n");
    text.insert(text.end(), rest.begin(), rest.end());
    file.Write(text);
    cRZIniFile ini(cRZString(file.Path().c_str()));
    t.Equal("a NUL reads as a blank", Value(ini, "a", "k"), "1 2");
    t.Equal("a line of 70,000", Value(ini, "a", "long").size(), 70000);
    t.True("a name of 5,000", ini.HasSection(cRZString(std::string(5000, 's').c_str())));
}

void IniNumbers(Test &t)
{
    const TempFile file(".ini");
    file.Write(BytesOf("[n]\nbig=99999999999999999999\nword=abc\nempty=\nminus=-\nhex=0x\nodd=abc\n"));
    cRZIniFile ini(cRZString(file.Path().c_str()));
    for (const char *const key : {"word", "empty", "minus", "hex"}) {
        int32_t number = 1234;
        ini.GetLong(cRZString("n"), cRZString(key), &number);
        t.True("no number gives 0 or leaves the value", number == 0 || number == 1234);
    }
    int32_t number = 0;
    t.True("an overflowing number is answered", ini.GetLong(cRZString("n"), cRZString("big"), &number));
    uint8_t out[8] = {9, 9, 9, 9, 9, 9, 9, 9};
    t.Equal("binary of an odd length", ini.GetBinary(cRZString("n"), cRZString("odd"), out, 2), 0);
    t.Equal("nothing past the room", out[2], 9);
}

void IniNoise(Test &t)
{
    const TempFile file(".ini");
    Random random(17);
    static constexpr std::string_view kAlphabet = "[]=;\r\n \tabc\"'0#";
    size_t answered = 0, sections = 0;
    for (int i = 0; i < 80; ++i, ++answered) {
        Bytes text(random.Below(1500));
        for (uint8_t &c : text)
            c = random.Below(5) ? static_cast<uint8_t>(kAlphabet[random.Below(kAlphabet.size())])
                                : static_cast<uint8_t>(random.Next());
        file.Write(text);
        cRZIniFile ini(cRZString(file.Path().c_str()));
        Value(ini, "a", "b");
        sections += ini.HasSection(cRZString("a"));
    }
    t.Equal("every file of noise got an answer", answered, 80);
    t.True("not every one has the section", sections < 80);
    cRZIniFile missing(cRZString((file.Path() + ".missing").c_str()));
    t.Equal("a file that is not there", Value(missing, "a", "b"), "(none)");
}

void IniFailingFile(Test &t)
{
    const Bytes text = BytesOf("[first]\r\nkey=value\r\n[second]\r\nother=thing\r\n");
    size_t whole = 0, none = 0;
    for (uint32_t budget = 0; budget <= 4 * text.size(); ++budget) {
        FaultFile file(text, budget); // the object is ours; the ini file only borrows it
        cRZIniFile ini(static_cast<cIGZFile *>(&file));
        const std::string value = Value(ini, "second", "other");
        whole += value == "thing";
        none += value == "(none)";
    }
    t.True("with no bytes at all there is no value", none != 0);
    t.True("with enough there is", whole != 0);
}

// ---- cGZExpatXmlParser ----

// The parser makes nothing without a handler for elements.
class Elements final : public cIGZExpatContentHandler {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool StartElement(const char *, const char **, uint32_t, uint32_t) override { return true; }
    bool EndElement(const char *) override { return true; }
    bool CharacterData(const char *, uint32_t) override { return true; }
};

struct Parsed {
    bool ok;
    uint32_t error;
};

Parsed ParseXml(std::string_view text, size_t step = 0)
{
    cIGZExpatXmlParser *const parser = cGZExpatXmlParserAdapters::Create();
    parser->AddRef();
    Elements elements;
    parser->SetContentHandler(&elements);
    bool ok = true;
    if (step == 0) {
        ok = parser->Parse(text.data(), static_cast<uint32_t>(text.size()), true);
    } else {
        for (size_t at = 0; ok && at < text.size(); at += step) {
            const size_t count = std::min(step, text.size() - at);
            ok = parser->Parse(text.data() + at, static_cast<uint32_t>(count), at + count == text.size());
        }
    }
    const Parsed parsed{ok, parser->GetErrorCode()};
    parser->Release();
    return parsed;
}

constexpr std::string_view kDocument =
    "<?xml version=\"1.0\"?><!DOCTYPE a [<!ENTITY e \"x\">]><a k=\"1\"><!-- c --><b>&e;&amp;</b><![CDATA[<]]></a>";

void XmlTruncated(Test &t)
{
    const Parsed whole = ParseXml(kDocument);
    t.True("the whole document", whole.ok);
    size_t accepted = 0;
    for (size_t length = 1; length < kDocument.size(); ++length) accepted += ParseXml(kDocument.substr(0, length)).ok;
    t.Equal("documents cut short that are taken", accepted, 0);
    // ORIGINAL-BUG (cGZExpatXmlParser::Parse): a clean piece that is not the last frees the parser, so a document fed
    // in pieces is refused.
    t.True("a byte at a time is not taken", !ParseXml(kDocument, 1).ok);
}

void XmlBroken(Test &t)
{
    for (const char *const text : {"<a></b>", "<a><b></a></b>", "<a k=1/>", "<a k=\"1\" k=\"2\"/>", "<a>&nothing;</a>",
                                   "<a>&#0;</a>", "<a>&#x110000;</a>", "<a>&#99999999999999999999;</a>", "<a/><b/>",
                                   "<a><!-- unterminated </a>", "<a k=\"unterminated/>", "<a>\xff\xfe\xfd</a>",
                                   "<a>\xc3</a>", "junk",
                                   "<!DOCTYPE a [<!ENTITY e \"&e;\">]><a>&e;</a>"}) {
        const Parsed parsed = ParseXml(text);
        t.True(std::string("refused: ") + text, !parsed.ok && parsed.error != 0);
    }
    Bytes nul = BytesOf("<a>x");
    nul.push_back(0);
    const Bytes rest = BytesOf("</a>");
    nul.insert(nul.end(), rest.begin(), rest.end());
    t.True("a NUL in the text", !ParseXml({reinterpret_cast<const char *>(nul.data()), nul.size()}).ok);
}

void XmlDeep(Test &t)
{
    std::string open, close;
    for (int i = 0; i < 4000; ++i) open += "<e>", close += "</e>";
    t.True("4,000 deep", ParseXml(open + close).ok);
    t.True("never closed", !ParseXml(open).ok);
    t.True("a long name", ParseXml("<" + std::string(60000, 'n') + "/>").ok);
    t.True("a long attribute", ParseXml("<a k=\"" + std::string(60000, 'v') + "\"/>").ok);
}

void XmlNoise(Test &t)
{
    Random random(23);
    size_t refused = 0, answered = 0;
    for (int i = 0; i < 400; ++i, ++answered) {
        // The XML declaration is left alone: non-ASCII bytes in a broken one fault inside expat
        // (notes/feedback/261227q.md).
        const size_t declaration = kDocument.find("?>") + 2;
        Bytes changed = BytesOf(kDocument.substr(0, declaration));
        const Bytes body = random.Damage(BytesOf(kDocument.substr(declaration)), 6);
        changed.insert(changed.end(), body.begin(), body.end());
        refused += !ParseXml({reinterpret_cast<const char *>(changed.data()), changed.size()}, i % 2 ? 7 : 0).ok;
    }
    for (int i = 0; i < 200; ++i, ++answered) {
        const Bytes noise = random.Noise(1 + random.Below(300));
        refused += !ParseXml({reinterpret_cast<const char *>(noise.data()), noise.size()}).ok;
    }
    t.Equal("every input got an answer", answered, 600);
    t.True("damage is noticed", refused > 300);
}

// ---- the command parser ----

class Commands {
public:
    Commands() : mParser(new nGZCommandParser::cBaseParser)
    {
        mParser->AddRef();
        mParser->Initialise(0);
    }
    ~Commands() { mParser->Release(); }
    Commands(const Commands &) = delete;
    Commands &operator=(const Commands &) = delete;

    // A script; whether the engine threw on the way.
    bool Run(const std::string &script)
    {
        std::vector<char> text(script.begin(), script.end());
        text.push_back('\0');
        try {
            mParser->RunText(text.data(), static_cast<uint32_t>(script.size()), "fuzz");
            return false;
        } catch (...) {
            return true;
        }
    }
    bool Works()
    {
        Run("set probe 42");
        const char *const value = mParser->FindVariable("probe");
        return value && std::string(value) == "42";
    }

private:
    nGZCommandParser::cBaseParser *mParser;
};

void CommandsUnterminated(Test &t)
{
    for (const char *const script : {"set a \"unterminated", "set a 'unterminated", "set a (1 + ", "set a ((((((((",
                                     "set a $(", "set a $", "if (1", "set", "set a", "noSuchCommand x y", "\\",
                                     "set a 1 \\", "# only a comment", "\"", "((", "))", "-", "set -"}) {
        Commands parser;
        parser.Run(script);
        t.True(std::string("usable after: ") + script, parser.Works());
    }
}

void CommandsExtreme(Test &t)
{
    Commands parser;
    parser.Run("set a " + std::string(100000, 'x'));
    parser.Run(std::string(100000, 'y'));
    parser.Run("set deep " + std::string(300, '(') + "1" + std::string(300, ')'));
    parser.Run("set big 99999999999999999999999999");
    Bytes nul = BytesOf("set a 1\nset b ");
    nul.push_back(0);
    parser.Run(std::string(nul.begin(), nul.end()) + "2\nset c 3");
    t.True("usable after long, deep and NUL", parser.Works());
}

void CommandsNoise(Test &t)
{
    Commands parser;
    Random random(31);
    static constexpr std::string_view kAlphabet = "()\"'$ \n\t\\+-*/=<>!&|abset0123456789.,;#{}";
    size_t ran = 0;
    for (int i = 0; i < 300; ++i, ++ran) {
        std::string script = i % 2 ? "set v " : "";
        for (uint32_t n = random.Below(60); n != 0; --n)
            script += random.Below(8) ? kAlphabet[random.Below(kAlphabet.size())] : static_cast<char>(random.Next() | 1);
        parser.Run(script);
    }
    t.Equal("every script ran or threw", ran, 300);
    Commands fresh;
    t.True("a new parser works", fresh.Works());
}

} // namespace

Area TextFuzz()
{
    return {"text parsers",
            {{"ini: broken sections and keys", IniMalformed},
             {"ini: NULs and very long lines", IniNulsAndLongLines},
             {"ini: values that are no numbers", IniNumbers},
             {"ini: noise", IniNoise},
             {"ini: a file that stops answering", IniFailingFile},
             {"XML: cut at every byte", XmlTruncated},
             {"XML: broken documents", XmlBroken},
             {"XML: very deep and very long", XmlDeep},
             {"XML: damaged and noise", XmlNoise},
             {"commands: unterminated input", CommandsUnterminated},
             {"commands: very long, deep and NULs", CommandsExtreme},
             {"commands: noise", CommandsNoise}}};
}

} // namespace golden
