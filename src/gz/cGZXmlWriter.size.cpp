// cGZXmlWriter, cGZXmlBufferWriter and cGZXmlFileWriter (standalone shape; src/gz/cGZXmlWriter.h).
#include "gz/cGZXmlWriter.h"

#include "gz/cIGZFile.h"

#include <cstring>
#include <new>

namespace {

// A new line, then the spaces an indent is cut from. ORIGINAL-BUG: the indent is written in chunks of up to
// kMaxIndentChunk (0x41) spaces but the text has only 64, so a chunk of 0x41 also writes the NUL after them (an indent
// of 0x41 spaces or more, depth 33 at the width of 2). Ours writes the same bytes, from a text sized for it.
constexpr char kNewlineIndent[] = "\n                                                                ";
static_assert(sizeof(kNewlineIndent) == cGZXmlWriter::kMaxIndentChunk + 1, "a whole chunk after the new line, its NUL");
const char *const kIndentSpaces = kNewlineIndent + 1;

uint32_t Length(const char *text)
{
    return static_cast<uint32_t>(std::strlen(text));
}

} // namespace

// ---- cGZXmlWriter ----

cGZXmlWriter::cGZXmlWriter(bool indent)
    : mRefCount(0), mIndent(indent), mInline(false), mState(kNone), mDepth(0), mIndentWidth(kIndentWidth)
{
}

cGZXmlWriter::~cGZXmlWriter() = default;

bool cGZXmlWriter::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != 1 && riid != cIGZXmlWriter::kIid) return false;
    *ppv = static_cast<cIGZXmlWriter *>(this);
    AddRef();
    return true;
}

uint32_t cGZXmlWriter::AddRef()
{
    return ++mRefCount;
}

uint32_t cGZXmlWriter::Release()
{
    const uint32_t count = --mRefCount;
    if (count != 0) return count;
    // ORIGINAL-BUG (see the header): destroyed as a cGZXmlWriter whatever the class. The original frees 0x18 bytes;
    // the game's delete ignores the size, and ours does not pass one that is wrong for the two derived classes.
    this->~cGZXmlWriter();
    ::operator delete(this);
    return 0;
}

bool cGZXmlWriter::CloseOpen()
{
    const char *close;
    uint32_t length;
    switch (mState) {
    case kStartTag:
        close = ">";
        length = 1;
        break;
    case kProcessingInstruction:
        close = "?>";
        length = 2;
        break;
    case kCData:
        close = "]]>";
        length = 3;
        break;
    default:
        mState = kNone;
        return true;
    }
    if (!Write(close, length)) return false;
    mState = kNone;
    return true;
}

bool cGZXmlWriter::WriteEscaped(const char *text)
{
    const char *start = text;
    const char *p = text;
    for (; *p != '\0'; ++p) {
        const char *entity;
        uint32_t length;
        switch (*p) {
        case '"':
            entity = "&quot;";
            length = 6;
            break;
        case '&':
            entity = "&amp;";
            length = 5;
            break;
        case '\'':
            entity = "&apos;";
            length = 6;
            break;
        case '<':
            entity = "&lt;";
            length = 4;
            break;
        case '>':
            entity = "&gt;";
            length = 4;
            break;
        default:
            continue;
        }
        if (start < p && !Write(start, static_cast<uint32_t>(p - start))) return false;
        if (!Write(entity, length)) return false;
        start = p + 1;
    }
    if (start < p) return Write(start, static_cast<uint32_t>(p - start));
    return true;
}

bool cGZXmlWriter::WriteIndent()
{
    if (!mIndent) return true;
    uint32_t remaining = mIndentWidth * mDepth;
    uint32_t chunk = remaining < kMaxIndentChunk ? remaining : kMaxIndentChunk;
    bool ok = Write(kNewlineIndent, chunk + 1);
    while (ok) {
        remaining -= chunk;
        // Done at zero, or when the width x depth was above 0x7fffffff (a depth wrapped below zero by an unbalanced
        // EndElement): the original tests the remainder as signed.
        if (remaining == 0 || remaining > 0x7fffffffu) return true;
        chunk = remaining < kMaxIndentChunk ? remaining : kMaxIndentChunk;
        ok = Write(kIndentSpaces, chunk);
    }
    return false;
}

bool cGZXmlWriter::StartDocument()
{
    return StartProcessingInstruction("xml") &&
           Attribute("version", "1.0") &&
           Attribute("encoding", "UTF-8") && EndProcessingInstruction();
}

bool cGZXmlWriter::StartElement(const char *name)
{
    if (!CloseOpen() || !WriteIndent() || !Write("<", 1) || !Write(name, Length(name))) {
        return false;
    }
    ++mDepth;
    mState = kStartTag;
    mInline = true;
    return true;
}

bool cGZXmlWriter::EndElement(const char *name)
{
    const State state = mState;
    --mDepth; // unchecked, as in the original: an EndElement with none open wraps it (see WriteIndent)
    switch (state) {
    case kNone:
        break;
    case kStartTag:
        mState = kNone;
        mInline = false;
        return Write("/>", 2);
    case kCData:
        CloseOpen();
        break;
    default:
        return false;
    }
    if (!mInline && !WriteIndent()) return false;
    mInline = false;
    return Write("</", 2) && Write(name, Length(name)) && Write(">", 1);
}

bool cGZXmlWriter::StartProcessingInstruction(const char *target)
{
    if (!CloseOpen() || !Write("<?", 2) || !Write(target, Length(target))) return false;
    mInline = false;
    mState = kProcessingInstruction;
    return true;
}

bool cGZXmlWriter::EndProcessingInstruction()
{
    const State state = mState;
    mInline = false;
    if (state == kNone || state == kStartTag) {
        mState = kNone;
        return false;
    }
    if (state != kProcessingInstruction) return false;
    mState = kNone;
    return Write("?>", 2);
}

bool cGZXmlWriter::Attribute(const char *name, const char *value)
{
    if (mState != kStartTag && mState != kProcessingInstruction) return false;
    return Write(" ", 1) && Write(name, Length(name)) && Write("=\"", 2) &&
           WriteEscaped(value) && Write("\"", 1);
}

bool cGZXmlWriter::Text(const char *text)
{
    return CloseOpen() && WriteEscaped(text);
}

bool cGZXmlWriter::CData(const char *text)
{
    if (mState != kCData) {
        if (!CloseOpen() || !Write("<![CDATA[", 9)) return false;
        mState = kCData;
    }
    return Write(text, Length(text));
}

bool cGZXmlWriter::Comment(const char *text)
{
    if (!CloseOpen() || !Write("<!-- ", 5)) return false;
    const char *p = text;
    char c = *p;
    if (c != '\0') {
        do {
            ++p;
            if (c == '-') {
                // ORIGINAL-BUG (see the header): `text` is never moved past what was written. The write takes the
                // character after the dash, at most the NUL, so it stays inside the text.
                if (text < p && !Write(text, static_cast<uint32_t>(p - text + 1))) return false;
                while (*p == '-') ++p;
            }
            c = *p;
        } while (c != '\0');
        if (text < p && !Write(text, static_cast<uint32_t>(p - text))) return false;
    }
    return Write(" -->", 4);
}

// ---- cGZXmlBufferWriter ----

cGZXmlBufferWriter::cGZXmlBufferWriter() : cGZXmlWriter(true)
{
    mText.Construct();
}

cGZXmlBufferWriter::~cGZXmlBufferWriter()
{
    mText.Destruct();
}

bool cGZXmlBufferWriter::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != cIGZXmlBufferWriter::kIid) return cGZXmlWriter::QueryInterface(riid, ppv);
    *ppv = static_cast<cIGZXmlBufferWriter *>(this);
    AddRef();
    return true;
}

uint32_t cGZXmlBufferWriter::AddRef()
{
    return cGZXmlWriter::AddRef();
}

uint32_t cGZXmlBufferWriter::Release()
{
    return cGZXmlWriter::Release();
}

bool cGZXmlBufferWriter::Write(const char *text, uint32_t length)
{
    mText.mString.append(text, length);
    return true;
}

cIGZString *cGZXmlBufferWriter::GetString()
{
    return mText.AsInterface();
}

const char *cGZXmlBufferWriter::GetText()
{
    return mText.AsInterface()->ToChar();
}

uint32_t cGZXmlBufferWriter::GetLength()
{
    return mText.AsInterface()->Strlen();
}

// ---- cGZXmlFileWriter ----

cGZXmlFileWriter::cGZXmlFileWriter() : cGZXmlWriter(true), mStream(nullptr)
{
}

bool cGZXmlFileWriter::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != cIGZXmlFileWriter::kIid) return cGZXmlWriter::QueryInterface(riid, ppv);
    *ppv = static_cast<cIGZXmlFileWriter *>(this);
    AddRef();
    return true;
}

uint32_t cGZXmlFileWriter::AddRef()
{
    return cGZXmlWriter::AddRef();
}

uint32_t cGZXmlFileWriter::Release()
{
    return cGZXmlWriter::Release();
}

bool cGZXmlFileWriter::Write(const char *text, uint32_t length)
{
    return mStream->Write(text, length);
}

void cGZXmlFileWriter::SetStream(cIGZUnknown *stream, bool indent)
{
    // The stream is a file (the interface's contract; never queried), counted as the original's RZUnknownSlot::Assign
    // 0x142080 does.
    mStream.Assign(static_cast<cIGZFile *>(stream));
    mIndent = indent;
}

// ---- adapters ----

cGZXmlBufferWriter *__cdecl cGZXmlWriterAdapters::CreateBufferWriter()
{
    return new (std::nothrow) cGZXmlBufferWriter;
}

cGZXmlFileWriter *__cdecl cGZXmlWriterAdapters::CreateFileWriter()
{
    return new (std::nothrow) cGZXmlFileWriter;
}

cGZXmlBufferWriter *__fastcall cGZXmlWriterAdapters::ConstructBufferWriter(void *memory, void *)
{
    return ::new (memory) cGZXmlBufferWriter;
}

cGZXmlFileWriter *__fastcall cGZXmlWriterAdapters::ConstructFileWriter(void *memory, void *)
{
    return ::new (memory) cGZXmlFileWriter;
}
