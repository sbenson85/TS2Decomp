// cGZExpatXmlParser (src/gz/cGZExpatXmlParser.h, lane 261206l): original vs ours.
//
// Mode 0 makes the parser with the original factory 0x1ab2a4, mode 1 with ours; every slot then runs through the object's
// own vtable, so mode 0 runs the image's bodies (and its expat callbacks), mode 1 ours. Expat itself (third-party, in the
// image) runs on both sides. A seeded script feeds documents (whole, in chunks, through GetBuffer / ParseBuffer), swaps
// handlers, pushes and pops them and reads the error, position and base back. After each step: the slot's result, the
// log of every handler fake's calls (strings by content, AddRef / Release in order) and the object's state. At the end the
// object goes through Release (deleting destructor, flags 1) or slot 24 with flags 0 (the block left to compare).
//
// The fakes are the handler interfaces' only real producers' shape: cTSWantTreeLoader, cTSTradeableRewardsLoader and the
// property set reader are content handlers (StartElement / EndElement / CharacterData); the comment, default, DTD,
// external entity and processing-instruction handlers have no implementer outside cGZExpatTester, so each fake logs
// every call it gets and returns true.
//
// State compared: word +0 (the class's table, vtpair), the count +4, the handler stack's size (+0x18; the deque's map,
// size and offset words are the container's own bookkeeping, the stack's contents show through PopHandlers), the six
// handlers (+0x1c..+0x30, as fake indices), whether an expat parser is held (+0x34; its address is expat's heap), +0x38,
// the base and encoding strings (+0x3c, +0x5c, through their own tables), the namespace flag (+0x7c) and the cached error
// and position (+0x80..+0x90).
//
// Not driven (undefined on both sides: expat is handed a null parser, or back() is read from an empty deque): ParseBuffer
// with no parser held, GetBuffer with neither a parser nor a content handler, PopHandlers on an empty stack.
//
// Covered RVAs: 0x1ab2a4 (factory), 0x1ab454 (constructor), 0x1ab54b (destructor), 0x1ab640 (deleting destructor), 0x1ab4c8
// / 0x1ab5c2 (the handler set's copy and destructor), the 24 slots (0x1abcf1, 0x148fb0, 0x1abd29, 0x1abadd, 0x1ab860,
// 0x1abb52, 0x1abe43, 0x1abe93, 0x1abdef, 0x1abe77, 0x1abe27, 0x1abdd3, 0x1abe0b, 0x1abeaa, 0x1abc1a, 0x1abba5, 0x1ab7e0,
// 0x1ab883, 0x1ab7c4, 0x1ab7a8, 0x1ab78c, 0x1ab770, 0x1abd98, 0x1ab807), 0x1ab665 (EnsureParser), 0x1abd40
// (CacheErrorPosition), 0x1ab8a9 (TranslateError), the twelve callbacks (0x1aba77, 0x1ab9d9, 0x1ab979, 0x1ab993, 0x1aba62,
// 0x1ab9c4, 0x1ab9aa, 0x1aba28, 0x1ababa, 0x1aba0e, 0x1ab9f0, 0x1aba48) and 0x1ab60e (cRZAutoRefCount::operator=(T *)).
#include "difftest.h"
#include "free_recorder.h"
#include "vt_pairs.h"

#include "gz/cGZExpatXmlParser.h"
#include "rz/cRZString.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <random>
#include <vector>

namespace {

using Blob = std::vector<uint32_t>;
constexpr uint32_t kGameTable = 0xda25a0;

Blob gLog; // every fake's calls, in order

// The parser under test, for handlers that ask it where it is (as a game handler may, to report an error's line).
cIGZExpatXmlParser *gParser = nullptr;

// The documents' internal entities, each with its own name, and their replacement texts' lengths (kDocuments).
size_t EntityTextLength(const char *name)
{
    if (std::strcmp(name, "i") == 0) return 10; // "inner text"
    if (std::strcmp(name, "q") == 0) return 5;  // "after"
    if (std::strcmp(name, "s") == 0) return 2;  // "pq", declared through a parameter entity
    return 0;
}

enum : uint32_t {
    evQueryInterface = 0xa1000000, // | fake index
    evAddRef = 0xa2000000,
    evRelease = 0xa3000000,
    evCall = 0xa4000000, // | fake index << 8 | slot; the arguments follow
    evNull = 0xa5ffffff,
};

void PushText(Blob &b, const char *text, size_t length)
{
    b.push_back(uint32_t(length));
    for (size_t i = 0; i < length; i += 4) {
        uint32_t w = 0;
        for (size_t k = 0; k < 4 && i + k < length; ++k) w |= uint32_t(uint8_t(text[i + k])) << (8 * k);
        b.push_back(w);
    }
}

void PushString(Blob &b, const char *text)
{
    if (!text) {
        b.push_back(evNull);
        return;
    }
    PushText(b, text, std::strlen(text));
}

// The counted part every fake shares: its index in the dump, and its references logged in order.
template <class Face> class Fake : public Face {
public:
    uint32_t index = 0;
    uint32_t refs = 0;

    bool QueryInterface(uint32_t iid, void **) override
    {
        gLog.push_back(evQueryInterface | index);
        gLog.push_back(iid);
        return false;
    }
    uint32_t AddRef() override
    {
        gLog.push_back(evAddRef | index);
        return ++refs;
    }
    uint32_t Release() override
    {
        gLog.push_back(evRelease | index);
        return --refs;
    }

protected:
    void Call(uint32_t slot) { gLog.push_back(evCall | index << 8 | slot); }
};

class FakeContent : public Fake<cIGZExpatContentHandler> {
public:
    bool StartElement(const char *name, const char **attributes, uint32_t count, uint32_t specified) override
    {
        Call(3);
        PushString(gLog, name);
        gLog.push_back(count);
        gLog.push_back(specified);
        for (uint32_t i = 0; i < count; ++i) PushString(gLog, attributes[i]);
        gLog.push_back(uint32_t(attributes[count] == nullptr));
        // Inside a callback expat knows the event's position and length (the only time the byte count is not 0).
        if (gParser) {
            gLog.push_back(uint32_t(gParser->GetCurrentLineNumber()));
            gLog.push_back(uint32_t(gParser->GetCurrentColumnNumber()));
            gLog.push_back(uint32_t(gParser->GetCurrentByteIndex()));
            gLog.push_back(uint32_t(gParser->GetCurrentByteCount()));
        }
        return true;
    }
    bool EndElement(const char *name) override
    {
        Call(4);
        PushString(gLog, name);
        return true;
    }
    bool CharacterData(const char *text, uint32_t length) override
    {
        Call(5);
        PushText(gLog, text, length);
        return true;
    }
    bool StartCdataSection() override
    {
        Call(6);
        return true;
    }
    bool EndCdataSection() override
    {
        Call(7);
        return true;
    }
    bool UnidentifiedSlot8(uint32_t, uint32_t) override
    {
        Call(8);
        return true;
    }
    bool UnidentifiedSlot9(uint32_t) override
    {
        Call(9);
        return true;
    }
    bool InternalParsedEntityDecl(const char *name, const char *text) override
    {
        Call(10);
        PushString(gLog, name);
        // The text is not null-terminated (expat's length is dropped): what follows it is expat's heap, which differs
        // between the sides. The documents' entities have names of their own, so read the length the name stands for.
        PushText(gLog, text, EntityTextLength(name));
        return true;
    }
    bool NotationDecl(const char *name, const char *base, const char *systemId, const char *publicId) override
    {
        Call(11);
        PushString(gLog, name);
        PushString(gLog, base);
        PushString(gLog, systemId);
        PushString(gLog, publicId);
        return true;
    }
};

class FakeComment : public Fake<cIGZExpatCommentHandler> {
public:
    bool Comment(const char *data) override
    {
        Call(3);
        PushString(gLog, data);
        return true;
    }
};

class FakeDefault : public Fake<cIGZExpatDefaultHandler> {
public:
    bool Default(const char *text, uint32_t length) override
    {
        Call(3);
        PushText(gLog, text, length);
        return true;
    }
};

class FakeDtd : public Fake<cIGZExpatDtdHandler> {
public:
    bool UnparsedEntityDecl(const char *entityName, const char *base, const char *systemId, const char *publicId,
                            const char *notationName) override
    {
        Call(3);
        PushString(gLog, entityName);
        PushString(gLog, base);
        PushString(gLog, systemId);
        PushString(gLog, publicId);
        PushString(gLog, notationName);
        return true;
    }
};

class FakeExternalEntity : public Fake<cIGZExpatExternalEntityReferenceHandler> {
public:
    bool UnidentifiedExternalEntityReference(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) override
    {
        Call(3);
        return true;
    }
};

class FakeProcessingInstruction : public Fake<cIGZExpatProcessingInstructionHandler> {
public:
    bool ProcessingInstruction(const char *target, const char *data) override
    {
        Call(3);
        PushString(gLog, target);
        PushString(gLog, data);
        return true;
    }
};

// The handlers one run owns (two of the content and processing-instruction kinds, so a swap shows).
struct Fakes {
    FakeContent content[2];
    FakeExternalEntity external;
    FakeDtd dtd;
    FakeDefault defaults;
    FakeComment comment;
    FakeProcessingInstruction pi[2];

    Fakes()
    {
        content[0].index = 1;
        content[1].index = 2;
        external.index = 3;
        dtd.index = 4;
        defaults.index = 5;
        comment.index = 6;
        pi[0].index = 7;
        pi[1].index = 8;
    }

    uint32_t IndexOf(uint32_t word) const
    {
        if (!word) return 0;
        const void *p = reinterpret_cast<const void *>(uintptr_t(word));
        if (p == static_cast<const cIGZExpatContentHandler *>(&content[0])) return 1;
        if (p == static_cast<const cIGZExpatContentHandler *>(&content[1])) return 2;
        if (p == static_cast<const cIGZExpatExternalEntityReferenceHandler *>(&external)) return 3;
        if (p == static_cast<const cIGZExpatDtdHandler *>(&dtd)) return 4;
        if (p == static_cast<const cIGZExpatDefaultHandler *>(&defaults)) return 5;
        if (p == static_cast<const cIGZExpatCommentHandler *>(&comment)) return 6;
        if (p == static_cast<const cIGZExpatProcessingInstructionHandler *>(&pi[0])) return 7;
        if (p == static_cast<const cIGZExpatProcessingInstructionHandler *>(&pi[1])) return 8;
        return 0xbad00000u;
    }

    void PushRefs(Blob &b) const
    {
        for (const FakeContent &f : content) b.push_back(f.refs);
        b.push_back(external.refs);
        b.push_back(dtd.refs);
        b.push_back(defaults.refs);
        b.push_back(comment.refs);
        for (const FakeProcessingInstruction &f : pi) b.push_back(f.refs);
    }
};

uint32_t Word(const void *object, size_t offset)
{
    uint32_t w;
    std::memcpy(&w, static_cast<const char *>(object) + offset, sizeof(w));
    return w;
}

void PushState(Blob &b, const void *object, vtpair::Side side, const Fakes &fakes)
{
    const auto *bytes = static_cast<const uint8_t *>(object);
    b.push_back(uint32_t(vtpair::IsTableOf(Word(object, 0), side, kGameTable)));
    b.push_back(Word(object, 0x04));
    b.push_back(Word(object, 0x18)); // the handler stack's size
    for (size_t offset = 0x1c; offset <= 0x30; offset += 4) b.push_back(fakes.IndexOf(Word(object, offset)));
    b.push_back(uint32_t(Word(object, 0x34) != 0));
    b.push_back(Word(object, 0x38));
    PushString(b, reinterpret_cast<const cIGZString *>(bytes + 0x3c)->ToChar());
    PushString(b, reinterpret_cast<const cIGZString *>(bytes + 0x5c)->ToChar());
    b.push_back(bytes[0x7c]);
    for (size_t offset = 0x80; offset <= 0x90; offset += 4) b.push_back(Word(object, offset));
}

void Drain(Blob &b)
{
    b.insert(b.end(), gLog.begin(), gLog.end());
    gLog.clear();
}

void Same(difftest::Context &ctx, const Blob &a, const Blob &b, const char *what, uint32_t seed)
{
    ++ctx.cases;
    if (a == b) return;
    size_t i = 0;
    while (i < a.size() && i < b.size() && a[i] == b[i]) ++i;
    size_t m = i;
    while (m > 0 && (a[m - 1] & 0xffffff00u) != 0x0b000000u) --m;
    ctx.Fail("%s seed %u: differ at word %u (sizes %u/%u): %08x vs %08x (marker %08x, +%u)", what, seed, unsigned(i),
             unsigned(a.size()), unsigned(b.size()), i < a.size() ? a[i] : 0, i < b.size() ? b[i] : 0,
             m > 0 ? a[m - 1] : 0, unsigned(i - m));
    if (std::getenv("FX_DUMP")) {
        for (size_t k = i > m + 24 ? i - 24 : m; k < i + 4 && k < a.size() && k < b.size(); ++k)
            std::printf("  [%u] %08x %08x\n", unsigned(k - m), a[k], b[k]);
    }
}

// The documents: every expat callback the parser sets, namespaces, DTD declarations, external entities (the sub-parser
// callback), and the errors expat reports (with a multi-line one for the position getters).
const char *const kDocuments[] = {
    "<?xml version=\"1.0\"?>\n<root a=\"1\" b=\"two\">\n  <child>text &amp; more</child>\n  <!-- a comment -->\n"
    "  <![CDATA[x<y]]>\n  <?target some data?>\n</root>\n",
    "<!DOCTYPE r [\n<!NOTATION n SYSTEM \"n.bin\">\n<!NOTATION p PUBLIC \"-//P//EN\" \"p.bin\">\n"
    "<!ENTITY u SYSTEM \"u.bin\" NDATA n>\n<!ENTITY i \"inner text\">\n<!ATTLIST r d CDATA \"def\">\n]>\n"
    "<r x=\"1\">&i; and <e/></r>",
    "<!DOCTYPE r SYSTEM \"r.dtd\">\n<r/>",
    "<!DOCTYPE r [<!ENTITY e SYSTEM \"e.xml\">]>\n<r>&e;</r>",
    "<p:r xmlns:p=\"urn:p\" p:a=\"1\" plain=\"2\"><q xmlns=\"urn:q\"><z/></q><p:s/></p:r>",
    "<r><a></r>",
    "<r>",
    "junk",
    "<r/><x/>",
    "<r>&undefined;</r>",
    "<r a=\"1\" a=\"2\"/>",
    "<?xml version=\"1.0\" encoding=\"bogus\"?><r/>",
    "<?xml version=\"1.0\" encoding=\"ISO-8859-1\"?><r>caf\xe9</r>",
    "<r>\xff\xfe</r>",
    "<r>&#0;</r>",
    "<r><![CDATA[never closed</r>",
    "\n\n  <outer>\n    <inner attr='v'>line three</inner>\n\n    <broken attr=></outer>",
    "<r xmlns:a=\"urn:a\"><a:x a:y=\"1\"/><b:x/></r>",
    // Parameter entities (parsed only with a DTD handler, 0x1ab665): an external subset, and an internal one.
    "<!DOCTYPE r SYSTEM \"r.dtd\">\n<r>&undeclared;</r>",
    "<!DOCTYPE r [<!ENTITY % p SYSTEM \"p.ent\"> %p; <!ENTITY q \"after\">]>\n<r>&q;</r>",
    "<!DOCTYPE r [<!ENTITY % p \"<!ENTITY s 'pq'>\"> %p;]>\n<r>&s;</r>",
};
constexpr uint32_t kDocumentCount = sizeof(kDocuments) / sizeof(kDocuments[0]);

const char *const kEncodings[] = {"UTF-8", "ISO-8859-1", "US-ASCII", "UTF-16", "bogus", ""};
const char *const kBases[] = {"", "file:///base/", "http://x/y.xml", "relative"};
const uint32_t kIids[] = {cIGZExpatXmlParser::kIid, 1, 0x6b6b01d1, 0};

// The expat parser the object holds, as the script knows it. The parser keeps one only after a chunk that was not the last
// failed (spent: expat then points its position into the text it stopped in) or after GetBuffer (unparsed). Expat 1.2
// reads outside its buffers (normal_updatePosition, both sides) when a spent parser is fed again, or when one parser gets
// text both through XML_Parse and XML_GetBuffer / XML_ParseBuffer, so the script feeds only a fresh parser (or an unparsed
// one through its buffer). Every caller in the game parses one document in one final Parse call.
enum class Held { kNone, kUnparsed, kSpent };

// One step of the script, on the parser `p` (mode's side).
void Step(Blob &b, cIGZExpatXmlParser *p, Fakes &f, std::mt19937 &r, Held &held)
{
    const uint8_t *object = reinterpret_cast<const uint8_t *>(p);
    const bool hasContent = Word(object, 0x1c) != 0;
    const uint32_t stackSize = Word(object, 0x18);
    const uint32_t op = r() % 24;
    b.push_back(op);
    if (Word(object, 0x34) == 0) held = Held::kNone;
    const bool fresh = held == Held::kNone;
    bool unparsed = false;
    switch (op) {
    case 0:
    case 1:
    case 2: { // a whole document, mostly final
        if (!fresh) break;
        const char *doc = kDocuments[r() % kDocumentCount];
        const bool isFinal = r() % 5 != 0;
        b.push_back(p->Parse(doc, uint32_t(std::strlen(doc)), isFinal));
        break;
    }
    case 3: { // a document in two chunks (the second only when the first did not leave a spent parser)
        if (!fresh) break;
        const char *doc = kDocuments[r() % kDocumentCount];
        const uint32_t length = uint32_t(std::strlen(doc));
        const uint32_t split = 1 + r() % (length - 1);
        b.push_back(p->Parse(doc, split, false));
        if (Word(object, 0x34) == 0) b.push_back(p->Parse(doc + split, length - split, true));
        break;
    }
    case 4: { // nothing to parse
        const uint32_t which = r() % 3;
        const char *doc = kDocuments[0];
        b.push_back(which == 0 ? p->Parse(nullptr, 5, true) : which == 1 ? p->Parse(doc, 0, true) : p->Parse(nullptr, 0, false));
        break;
    }
    case 5: { // through expat's own buffer
        if (held == Held::kSpent || (fresh && !hasContent)) break;
        const char *doc = kDocuments[r() % kDocumentCount];
        const uint32_t length = uint32_t(std::strlen(doc));
        void *buffer = p->GetBuffer(length);
        b.push_back(uint32_t(buffer != nullptr));
        if (!buffer || Word(object, 0x34) == 0) break;
        std::memcpy(buffer, doc, length);
        unparsed = r() % 4 == 0;
        if (unparsed) break; // the parser stays held, with the text not yet parsed
        b.push_back(p->ParseBuffer(length, r() % 4 != 0));
        break;
    }
    case 6: {
        cRZString encoding(kEncodings[r() % (sizeof(kEncodings) / sizeof(kEncodings[0]))]);
        b.push_back(p->SetEncoding(encoding));
        break;
    }
    case 7:
        b.push_back(p->SetIgnoreNamespaces(r() % 2 != 0));
        break;
    case 8:
    case 9: {
        const uint32_t which = r() % 4;
        b.push_back(p->SetContentHandler(which < 2 ? &f.content[which] : nullptr));
        break;
    }
    case 10:
        b.push_back(p->SetExternalEntityReferenceHandler(r() % 3 ? &f.external : nullptr));
        break;
    case 11:
        b.push_back(p->SetDtdHandler(r() % 3 ? &f.dtd : nullptr));
        break;
    case 12:
        b.push_back(p->SetCommentHandler(r() % 3 ? &f.comment : nullptr));
        break;
    case 13:
        b.push_back(p->SetDefaultHandler(r() % 3 ? &f.defaults : nullptr));
        break;
    case 14: {
        const uint32_t which = r() % 3;
        b.push_back(p->SetProcessingInstructionHandler(which < 2 ? &f.pi[which] : nullptr));
        break;
    }
    case 15:
        p->PushHandlers("element");
        break;
    case 16:
        if (stackSize) p->PopHandlers();
        break;
    case 17:
        b.push_back(p->GetErrorCode());
        break;
    case 18: {
        cRZString out("previous");
        const uint32_t code = r() % 26;
        b.push_back(code);
        b.push_back(p->GetErrorString(out, code));
        PushString(b, out.ToChar());
        break;
    }
    case 19:
        b.push_back(uint32_t(p->GetCurrentLineNumber()));
        b.push_back(uint32_t(p->GetCurrentColumnNumber()));
        b.push_back(uint32_t(p->GetCurrentByteIndex()));
        b.push_back(uint32_t(p->GetCurrentByteCount()));
        break;
    case 20: {
        cRZString base(kBases[r() % (sizeof(kBases) / sizeof(kBases[0]))]);
        b.push_back(p->SetBase(base));
        break;
    }
    case 21: {
        cRZString out(r() % 2 ? "stale" : "");
        b.push_back(p->GetBase(out));
        PushString(b, out.ToChar());
        break;
    }
    case 22: {
        void *out = reinterpret_cast<void *>(uintptr_t(0x5a5a5a5a));
        const uint32_t iid = kIids[r() % 4];
        b.push_back(p->QueryInterface(iid, &out));
        b.push_back(out == p ? 1u : out == reinterpret_cast<void *>(uintptr_t(0x5a5a5a5a)) ? 2u : 3u);
        b.push_back(Word(object, 4));
        if (out == p) b.push_back(p->Release());
        break;
    }
    case 23:
        b.push_back(p->AddRef());
        b.push_back(p->Release());
        break;
    }
    if (Word(object, 0x34) == 0)
        held = Held::kNone;
    else if (op <= 3 && fresh)
        held = Held::kSpent;
    else if (op == 5 && held != Held::kSpent)
        held = unparsed ? Held::kUnparsed : Held::kSpent;
}

using FactoryFn = cIGZExpatXmlParser *(__cdecl *)();
using ConstructFn = void *(__thiscall *)(void *);
using DestructFn = void(__thiscall *)(void *);
using DeletingFn = void *(__thiscall *)(void *, uint32_t);
using AssignFn = void *(__thiscall *)(void *, cIGZUnknown *);

} // namespace

DIFF_TEST(ExpatXmlParser_Construct, 0x1ab454)
{
    Fakes fakes;
    for (uint32_t seed = 0; seed < 20; ++seed) {
        Blob blobs[2];
        for (int mode = 0; mode < 2; ++mode) {
            Blob &b = blobs[mode];
            std::mt19937 r(seed + 1);
            alignas(8) uint8_t block[sizeof(cGZExpatXmlParser)];
            for (uint8_t &x : block) x = uint8_t(r());
            void *e = mode ? static_cast<void *>(::new (block) cGZExpatXmlParser)
                           : ctx.Original<ConstructFn>(0x1ab454)(block);
            b.push_back(uint32_t(e == block));
            PushState(b, block, mode ? vtpair::Side::Ours : vtpair::Side::Original, fakes);
            for (size_t i = 0x7d; i < 0x80; ++i) b.push_back(block[i]); // the flag's padding keeps its garbage
            difftest::FreeRecorder rec;
            if (mode)
                reinterpret_cast<cGZExpatXmlParser *>(block)->~cGZExpatXmlParser();
            else
                ctx.Original<DestructFn>(0x1ab54b)(block);
            rec.Stop();
            b.push_back(uint32_t(rec.Freed(block)));
        }
        Same(ctx, blobs[0], blobs[1], "ExpatXmlParser_Construct", seed);
    }
}

DIFF_TEST(ExpatXmlParser_Slots, 0x1ab2a4)
{
    const FactoryFn original = ctx.Original<FactoryFn>(0x1ab2a4);
    for (uint32_t seed = 0; seed < 400; ++seed) {
        Blob blobs[2];
        for (int mode = 0; mode < 2; ++mode) {
            Fakes fakes;
            gLog.clear();
            Blob &b = blobs[mode];
            const vtpair::Side side = mode ? vtpair::Side::Ours : vtpair::Side::Original;
            std::mt19937 r(seed * 7919u + 3);
            cIGZExpatXmlParser *p = mode ? cGZExpatXmlParserAdapters::Create() : original();
            gParser = seed % 2 ? p : nullptr;
            PushState(b, p, side, fakes);
            b.push_back(p->AddRef());
            // Most runs start the way the game's callers do: a content handler first.
            if (seed % 8) b.push_back(p->SetContentHandler(&fakes.content[0]));
            const uint32_t steps = 10 + r() % 40;
            Held held = Held::kNone;
            for (uint32_t step = 0; step < steps; ++step) {
                b.push_back(0x0b000000u | step);
                Step(b, p, fakes, r, held);
                Drain(b);
                PushState(b, p, side, fakes);
            }
            b.push_back(0x0b0000ffu);
            gParser = nullptr;
            // The end: Release (the deleting destructor with flags 1), or slot 24 with flags 0 and the block compared.
            const bool viaRelease = seed % 3 != 0;
            const bool parserHeld = Word(p, 0x34) != 0;
            b.push_back(uint32_t(parserHeld));
            difftest::FreeRecorder rec;
            if (viaRelease) {
                b.push_back(p->Release());
            } else {
                b.push_back(uint32_t((*reinterpret_cast<DeletingFn *const *>(p))[24](p, 0) == p));
            }
            rec.Stop();
            Drain(b);
            b.push_back(uint32_t(rec.Freed(p)));
            // The object's own block is among the frees, at its size (the deque's blocks are the container's own).
            bool objectSize = false;
            for (size_t i = 0; i < rec.Count(); ++i)
                if (rec.Pointer(i) == p) objectSize = rec.Size(i) == sizeof(cGZExpatXmlParser);
            b.push_back(uint32_t(objectSize));
            if (!viaRelease) ::operator delete(p);
            // Every reference the parser took has gone back (a held expat parser is leaked, not its handlers).
            fakes.PushRefs(b);
        }
        Same(ctx, blobs[0], blobs[1], "ExpatXmlParser_Slots", seed);
    }
}

// 0x1ab60e: cRZAutoRefCount<T>::operator=(T *) out of line (the parser's handler setters and the fresh cell players).
DIFF_TEST(ExpatXmlParser_AutoRefAssign, 0x1ab60e)
{
    const AssignFn original = ctx.Original<AssignFn>(0x1ab60e);
    for (uint32_t seed = 0; seed < 64; ++seed) {
        Blob blobs[2];
        for (int mode = 0; mode < 2; ++mode) {
            Fakes fakes;
            gLog.clear();
            Blob &b = blobs[mode];
            std::mt19937 r(seed + 11);
            cIGZUnknown *const objects[3] = {nullptr, &fakes.comment, &fakes.defaults};
            cRZAutoRefCount<cIGZUnknown> field;
            for (int step = 0; step < 8; ++step) {
                cIGZUnknown *const object = objects[r() % 3];
                b.push_back(0x0b000000u | uint32_t(step));
                void *const result = mode ? static_cast<void *>(&(field = object)) : original(&field, object);
                b.push_back(uint32_t(result == &field));
                b.push_back(fakes.IndexOf(uint32_t(reinterpret_cast<uintptr_t>(field.Get()))));
                Drain(b);
            }
            field = nullptr;
            Drain(b);
            fakes.PushRefs(b);
        }
        Same(ctx, blobs[0], blobs[1], "ExpatXmlParser_AutoRefAssign", seed);
    }
}
