// The Expat 1.2 we link (ts2expat12, CMakeLists.txt "Expat 1.2") against the copy in the image: the same documents and the same calls
// on a parser of each library, each writing a log; the logs must be equal. Library code, so no status row rests on this: it says that
// swapping the library changes nothing, and that every entry of the hook table that sends the image's copy to ours
// (src/hook/tables/Expat12Redirect.cpp) names the right pair. The image's functions are found through that table and called as
// they are here (no hook, no patch), so each library runs whole on its own side.
//
// Documents: every kind of markup, internal, external and parameter entities, namespaces, the errors, and a seeded generator of
// documents, which are also damaged; in UTF-8, UTF-16 of either byte order, ISO-8859-1 and US-ASCII; whole, in pieces and through the
// parser's own buffer.
#include "difftest.h"

#include "game/game.h"
#include "hook/hooks.h"

#include <xmlparse.h>

#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <random>
#include <set>
#include <string>
#include <vector>

namespace {

bool gImage = false; // whose library runs
std::vector<std::string> gLog;
std::set<std::string> gUsed; // the hook entries the documents went through

// The running library's function: ours, or the one the hook table replaces with it.
template <class Fn> Fn *On(Fn *ours)
{
    for (const HookSpec *hook : RegisteredHooks()) {
        if (hook->replacement != reinterpret_cast<const void *>(ours)) continue;
        gUsed.insert(hook->name);
        return gImage ? reinterpret_cast<Fn *>(GameAddress<void>(hook->rva)) : ours;
    }
    std::abort(); // use only what the table holds
}

void Log(const char *format, ...)
{
    char text[4096];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof text, format, args);
    va_end(args);
    gLog.emplace_back(text);
}

std::string Text(const char *text, int length = -1)
{
    if (!text) return "(null)";
    std::string out;
    const size_t size = length < 0 ? std::strlen(text) : static_cast<size_t>(length);
    for (size_t i = 0; i < size; ++i) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        char code[8];
        std::snprintf(code, sizeof code, c >= ' ' && c < 0x7f ? "%c" : "\\%02x", c);
        out += code;
    }
    return out;
}

// ---- the handlers ----

struct Run {
    XML_Parser parser;
    int depth = 0;           // of external entities
    bool refuseExternal = false;
};

void LogPosition(XML_Parser parser)
{
    Log(" at line %d column %d byte %ld", On(&XML_GetCurrentLineNumber)(parser), On(&XML_GetCurrentColumnNumber)(parser),
        On(&XML_GetCurrentByteIndex)(parser));
}
// Only in a handler: after an error in an entity the library subtracts pointers into two buffers, so the number is of the heap.
void LogEvent(XML_Parser parser)
{
    LogPosition(parser);
    Log(" %d bytes", On(&XML_GetCurrentByteCount)(parser));
}

void StartElement(void *user, const char *name, const char **attributes)
{
    Log("start %s, %d given", Text(name).c_str(), On(&XML_GetSpecifiedAttributeCount)(static_cast<Run *>(user)->parser));
    for (; *attributes; attributes += 2) Log(" %s = %s", Text(attributes[0]).c_str(), Text(attributes[1]).c_str());
    LogEvent(static_cast<Run *>(user)->parser);
}
void EndElement(void *user, const char *name)
{
    Log("end %s", Text(name).c_str());
    LogEvent(static_cast<Run *>(user)->parser);
}
void Characters(void *, const char *text, int length) { Log("text %s", Text(text, length).c_str()); }
void Instruction(void *, const char *target, const char *data) { Log("instruction %s: %s", Text(target).c_str(), Text(data).c_str()); }
void Comment(void *, const char *text) { Log("comment %s", Text(text).c_str()); }
void StartCdata(void *) { Log("cdata"); }
void EndCdata(void *) { Log("end of cdata"); }
void Default(void *, const char *text, int length) { Log("default %s", Text(text, length).c_str()); }
void Unparsed(void *, const char *name, const char *base, const char *system, const char *publicId, const char *notation)
{
    Log("unparsed %s, %s, %s, %s, %s", Text(name).c_str(), Text(base).c_str(), Text(system).c_str(), Text(publicId).c_str(),
        Text(notation).c_str());
}
void Internal(void *, const char *name, const char *text, int length) { Log("entity %s: %s", Text(name).c_str(), Text(text, length).c_str()); }
void Notation(void *, const char *name, const char *base, const char *system, const char *publicId)
{
    Log("notation %s, %s, %s, %s", Text(name).c_str(), Text(base).c_str(), Text(system).c_str(), Text(publicId).c_str());
}

int External(XML_Parser parser, const char *context, const char *base, const char *system, const char *publicId);

void SetHandlers(XML_Parser parser, uint32_t which)
{
    if (which & 1) On(&XML_SetElementHandler)(parser, &StartElement, &EndElement);
    if (which & 2) On(&XML_SetCharacterDataHandler)(parser, &Characters);
    if (which & 4) On(&XML_SetProcessingInstructionHandler)(parser, &Instruction);
    if (which & 8) On(&XML_SetCommentHandler)(parser, &Comment);
    if (which & 0x10) On(&XML_SetCdataSectionHandler)(parser, &StartCdata, &EndCdata);
    if (which & 0x20) On(&XML_SetDefaultHandlerExpand)(parser, &Default);
    if (which & 0x40) On(&XML_SetUnparsedEntityDeclHandler)(parser, &Unparsed);
    if (which & 0x80) On(&XML_SetInternalParsedEntityDeclHandler)(parser, &Internal);
    if (which & 0x100) On(&XML_SetNotationDeclHandler)(parser, &Notation);
    if (which & 0x200) On(&XML_SetExternalEntityRefHandler)(parser, &External);
}
constexpr uint32_t kAllHandlers = 0x3ff;

void LogEnd(XML_Parser parser, int result)
{
    const XML_Error error = On(&XML_GetErrorCode)(parser);
    Log("result %d, error %d (%s)", result, error, Text(On(&XML_ErrorString)(error)).c_str());
    LogPosition(parser);
}

int External(XML_Parser parser, const char *context, const char *base, const char *system, const char *publicId)
{
    Run &outer = *static_cast<Run *>(XML_GetUserData(parser));
    Log("external %s, %s, %s, %s", Text(context).c_str(), Text(base).c_str(), Text(system).c_str(), Text(publicId).c_str());
    if (outer.refuseExternal || outer.depth > 2) return 0;
    const char *text = "<?xml version='1.0' encoding='utf-8'?><inside n='1'>of &i; </inside> tail";
    if (system && std::strstr(system, ".dtd")) {
        text = "<!ELEMENT r ANY>\n<!ATTLIST r fixed CDATA #FIXED 'f' given (one|two) 'two'>\n<!ENTITY i \"from the dtd\">\n"
               "<![INCLUDE[<!ENTITY j 'included'>]]><![IGNORE[<!ENTITY j 'ignored'>]]>\n<!ENTITY % k SYSTEM 'k.ent'>\n%k;\n";
    } else if (system && std::strstr(system, "k.ent")) {
        text = "<!ENTITY l 'from k'><!NOTATION kn PUBLIC 'k'>";
    } else if (system && std::strstr(system, "bad")) {
        text = "<open>";
    }
    const XML_Parser inner = On(&XML_ExternalEntityParserCreate)(parser, context, nullptr);
    if (!inner) return 0;
    Run run{inner, outer.depth + 1};
    On(&XML_SetUserData)(inner, &run);
    const int result = On(&XML_Parse)(inner, text, static_cast<int>(std::strlen(text)), 1);
    LogEnd(inner, result);
    On(&XML_ParserFree)(inner);
    return result;
}

// ---- the documents ----

enum class Encoding { kUtf8, kUtf16Little, kUtf16Big, kLatin1, kAscii, kCount };

// `text` (ASCII with \x01 for a letter outside it) in an encoding.
std::string Encode(const std::string &text, Encoding encoding)
{
    std::string out;
    if (encoding == Encoding::kUtf16Little) out = "\xff\xfe";
    if (encoding == Encoding::kUtf16Big) out = "\xfe\xff";
    for (const char c : text) {
        const uint32_t code = c == '\x01' ? 0xe9u : static_cast<unsigned char>(c);
        switch (encoding) {
        case Encoding::kUtf16Little: out += {static_cast<char>(code), '\0'}; break;
        case Encoding::kUtf16Big: out += {'\0', static_cast<char>(code)}; break;
        case Encoding::kUtf8:
            if (code < 0x80) out += static_cast<char>(code);
            else out += {static_cast<char>(0xc0 | code >> 6), static_cast<char>(0x80 | (code & 0x3f))};
            break;
        default: out += static_cast<char>(code); break;
        }
    }
    return out;
}

const char *const kNames[] = {nullptr, "UTF-8", "UTF-16", "ISO-8859-1", "US-ASCII", "nonsense", "utf-8", "UTF-16BE", "UTF-16LE"};

const std::string kDocuments[] = {
    "<?xml version=\"1.0\" standalone='yes'?>\n<root a=\"1\" b='t&lt;wo\n'>\r\n  <child>text &amp; &#65;&#x42; \x01</child>\n  <!-- a comment -->\n"
    "  <![CDATA[x<y]]>\n  <?target some data?><?bare?>\n</root>\n<!-- after -->",
    "<!DOCTYPE r [\n<!NOTATION n SYSTEM \"n.bin\">\n<!NOTATION p PUBLIC \"-//P//EN\" \"p.bin\">\n"
    "<!ENTITY u SYSTEM \"u.bin\" NDATA n>\n<!ENTITY i \"inner <b>bold</b> &#38;amp; text\">\n"
    "<!ATTLIST r d CDATA \"def&i2;\" t NMTOKENS ' a  b ' id ID #IMPLIED>\n<!ENTITY i2 'two'>\n<!ELEMENT r (#PCDATA|b|e)*>]>\n"
    "<r x=\"1\" t='  many   spaces '>&i; and <e/></r>",
    "<!DOCTYPE r SYSTEM \"r.dtd\">\n<r>&i;&j;&l;</r>",
    "<!DOCTYPE r PUBLIC 'pub  lic' \"r.dtd\" [<!ENTITY e SYSTEM \"e.xml\"><!ENTITY i 'mine'>]>\n<r>&e;&i;</r>",
    "<!DOCTYPE r [<!ENTITY e SYSTEM \"bad.xml\">]>\n<r>&e;</r>",
    "<p:r xmlns:p=\"urn:p\" p:a=\"1\" plain=\"2\"><q xmlns=\"urn:q\"><z/><y xmlns=''/></q><p:s/></p:r>",
    "<r xmlns:a=\"urn:a\" xmlns:b='urn:a'><a:x a:y=\"1\" b:y='2'/><c:x/></r>",
    "<!DOCTYPE r [<!ENTITY % p \"<!ENTITY s 'pq'>\"> %p;]>\n<r>&s;</r>",
    "<!DOCTYPE r [<!ENTITY a '&b;'><!ENTITY b '&a;'>]><r>&a;</r>",
    "<!DOCTYPE r [<!ENTITY u SYSTEM 'u' NDATA n>]><r>&u;</r>",
    "<!DOCTYPE r [<!ENTITY e SYSTEM 'e'>]><r a='&e;'/>",
    "<r><a></r>", "<r>", "junk", "", "   ", "<r/><x/>", "<r>&undefined;</r>", "<r a=\"1\" a=\"2\"/>",
    "<?xml version=\"1.0\" encoding=\"bogus\"?><r/>", "<?xml version=\"1.0\" encoding=\"ISO-8859-1\"?><r>caf\x01</r>",
    "<?xml version=\"1.0\" encoding=\"utf-16\"?><r>\x01</r>", "<?xml version=\"1.0\" encoding=\"us-ascii\"?><r>\x01</r>",
    " <?xml version='1.0'?><r/>", "<r>&#0;</r>", "<r>&#x110000;</r>", "<r>]]></r>", "<r><!-- a -- b --></r>", "<r><![CDATA[never closed</r>",
    "\n\n  <outer>\n    <inner attr='v'>line three</inner>\n\n    <broken attr=></outer>", "<r><a b='<'/></r>", "<1/>", "<r></r",
    "<!DOCTYPE r [<!ENTITY i 'unclosed", "<r>&#xe9;&#8364;&#x10000;</r>",
};

std::string Generated(std::mt19937 &r, int depth = 0)
{
    static const char *const kTags[] = {"a", "bee", "c-d", "n:e", "_f.1"};
    static const char *const kPieces[] = {"words ", "&lt;", "&#233;", "\n\t", "\r\n", "\x01\x01", "<!-- c -->", "<![CDATA[ & ]]>", "<?p i?>", "]]", "&quot;&apos;"};
    const std::string tag = kTags[r() % 5];
    std::string out = "<" + tag;
    if (depth == 0) out += " xmlns:n='urn:n'";
    for (uint32_t i = r() % 4; i > 0; --i) {
        const char quote = r() % 2 ? '"' : '\'';
        out += " at" + std::to_string(i) + (r() % 2 ? " = " : "=") + quote + (r() % 2 ? "va&amp;l\n\x01" : "") + quote;
    }
    if (r() % 6 == 0) return out + "/>";
    out += ">";
    for (uint32_t i = r() % 6; i > 0; --i) out += depth < 4 && r() % 2 ? Generated(r, depth + 1) : std::string(kPieces[r() % 11]);
    return out + "</" + tag + ">";
}

struct Plan {
    std::string bytes;
    const char *encoding = nullptr;
    char separator = 0; // of namespaces and names (0: no namespaces)
    uint32_t handlers = kAllHandlers;
    XML_ParamEntityParsing parameterEntities = XML_PARAM_ENTITY_PARSING_ALWAYS;
    bool refuseExternal = false;
    bool setEncoding = false;
    int way = 0;          // whole, in pieces, through the parser's buffer
    uint32_t piece = 0;
};

void Parse(const Plan &plan)
{
    const char *const early = plan.setEncoding ? nullptr : plan.encoding;
    const XML_Parser parser = plan.separator ? On(&XML_ParserCreateNS)(early, plan.separator) : On(&XML_ParserCreate)(early);
    Run run{parser};
    run.refuseExternal = plan.refuseExternal;
    On(&XML_SetUserData)(parser, &run);
    if (plan.setEncoding) Log("encoding set: %d", On(&XML_SetEncoding)(parser, plan.encoding));
    Log("base set: %d", On(&XML_SetBase)(parser, "the/base"));
    Log("base %s", Text(On(&XML_GetBase)(parser)).c_str());
    Log("parameter entities: %d", On(&XML_SetParamEntityParsing)(parser, plan.parameterEntities));
    SetHandlers(parser, plan.handlers);
    const int size = static_cast<int>(plan.bytes.size());
    int result = 1;
    if (plan.way == 0) {
        result = On(&XML_Parse)(parser, plan.bytes.data(), size, 1);
    } else {
        int at = 0;
        do {
            const int take = std::min<int>(size - at, static_cast<int>(plan.piece));
            const bool last = at + take >= size;
            if (plan.way == 1) {
                result = On(&XML_Parse)(parser, plan.bytes.data() + at, take, last);
            } else {
                void *const buffer = On(&XML_GetBuffer)(parser, take);
                std::memcpy(buffer, plan.bytes.data() + at, static_cast<size_t>(take));
                result = On(&XML_ParseBuffer)(parser, take, last);
            }
            at += take;
        } while (result != 0 && at < size);
    }
    LogEnd(parser, result);
    On(&XML_ParserFree)(parser);
}

void Compare(difftest::Context &ctx, const Plan &plan, const char *what, uint32_t number)
{
    std::vector<std::string> logs[2];
    for (int side = 0; side < 2; ++side) {
        gImage = side == 0;
        gLog.clear();
        Parse(plan);
        logs[side] = gLog;
    }
    ++ctx.cases;
    if (logs[0] == logs[1]) return;
    size_t at = 0;
    while (at < logs[0].size() && at < logs[1].size() && logs[0][at] == logs[1][at]) ++at;
    ctx.Fail("%s %u, line %zu of %zu / %zu: image '%s', ours '%s'", what, number, at, logs[0].size(), logs[1].size(),
             at < logs[0].size() ? logs[0][at].c_str() : "", at < logs[1].size() ? logs[1][at].c_str() : "");
}

} // namespace

// Each document in each encoding, with and without namespaces.
DIFF_TEST(Expat12_Documents, 0x3a50)
{
    uint32_t number = 0;
    for (const std::string &document : kDocuments) {
        for (int encoding = 0; encoding < static_cast<int>(Encoding::kCount); ++encoding) {
            for (const char separator : {'\0', '|'}) {
                Plan plan;
                plan.bytes = Encode(document, static_cast<Encoding>(encoding));
                plan.separator = separator;
                Compare(ctx, plan, "document", number++);
            }
        }
    }
    gImage = false;
    for (int code = -2; code < 40; ++code) { // the messages, past the last one
        ++ctx.cases;
        const std::string ours = Text(On(&XML_ErrorString)(code));
        gImage = true;
        const std::string image = Text(On(&XML_ErrorString)(code));
        gImage = false;
        if (ours != image) ctx.Fail("message %d: image '%s', ours '%s'", code, image.c_str(), ours.c_str());
    }
}

// Seeded: generated or damaged documents, the encoding named or not, handlers left out, the text in pieces.
DIFF_TEST(Expat12_Seeded, 0x2930)
{
    int whole = 0;
    for (uint32_t seed = 0; seed < 6000 && ctx.failures.size() < 10; ++seed) {
        std::mt19937 r(seed * 7919u + 12);
        const std::string text = r() % 3 ? Generated(r) : kDocuments[r() % std::size(kDocuments)];
        Plan plan;
        plan.bytes = Encode(text, static_cast<Encoding>(r() % static_cast<uint32_t>(Encoding::kCount)));
        if (r() % 3 == 0) plan.encoding = kNames[r() % std::size(kNames)];
        plan.setEncoding = r() % 2 != 0;
        if (r() % 2) plan.separator = "|# "[r() % 3];
        if (r() % 3 == 0) plan.handlers = r() & kAllHandlers;
        plan.parameterEntities = static_cast<XML_ParamEntityParsing>(r() % 3);
        plan.refuseExternal = r() % 5 == 0;
        plan.way = static_cast<int>(r() % 3);
        plan.piece = r() % 2 ? 1 + r() % 7 : 1 + r() % 200;
        if (r() % 3 == 0) {
            for (uint32_t i = 1 + r() % 3; i > 0 && !plan.bytes.empty(); --i) {
                const size_t at = r() % plan.bytes.size();
                if (r() % 2) plan.bytes[at] = static_cast<char>(r());
                else plan.bytes.erase(at, 1 + r() % 4);
            }
        }
        Compare(ctx, plan, "seed", seed);
        for (const std::string &line : gLog)
            if (line.starts_with("result 1, ")) ++whole;
    }
    if (whole < 1500) ctx.Fail("only %d documents parsed without an error", whole);
    for (const HookSpec *hook : RegisteredHooks())
        if (std::strncmp(hook->name, "Expat12_", 8) == 0 && !gUsed.contains(hook->name)) ctx.Fail("no document calls %s", hook->name);
}
