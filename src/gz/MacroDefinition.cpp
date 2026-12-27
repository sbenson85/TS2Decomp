// The command parser's macro definitions (lane NV). See gz/MacroDefinition.h.
#include "gz/MacroDefinition.h"

// Our vtable under a C name (OwnVTable, vt_pairs).
#pragma comment(linker, "/alternatename:_ts2_cMacroDefinition_vftable=??_7cMacroDefinition@nGZCommandParser@@6B@")

#include "game/game.h"
#include "gz/cBaseParser.h"
#include "gz/cIGZString.h"
#include "gz/cParserTexts.h"
#include "gz/cIGZOStream.h"

#include <algorithm>
#include <cstring>
#include <new>
#include <string_view>

namespace nGZCommandParser {

namespace {

// The game's texts (gz/cParserTexts.h), by role.
constexpr const char *kDefineInsideDefinition = ts2_rva_e7e718; // message: define inside a definition
constexpr const char *kNameDefinedAlready = ts2_rva_e7e72c;     // message: the name is defined already
constexpr const char *kSpace = ts2_rva_da4ca4;                  // " "
constexpr const char *kOpenParen = ts2_rva_db12b4;              // "("
constexpr const char *kCloseParen = ts2_rva_db12b0;             // ")"
constexpr const char *kNewline = ts2_rva_d9e644;                // a newline
constexpr const char *kIndent = ts2_rva_dfd044;                 // "   ": the echo's indent
constexpr const char *kEndDef = ts2_rva_e7e73c;                 // "enddef"
constexpr const char *kMissingParameterName = ts2_rva_e7f474;   // message: '&' or "&{" ends the text
constexpr const char *kBadParameterName = ts2_rva_e7f48c;       // message: the name after '&' starts badly
constexpr const char *kMissingBrace = ts2_rva_e7f3f4;           // "missing '}'"
constexpr const char *kUnknownParameter = ts2_rva_e7f4a0;       // message; the parameter's name is appended

// The length of "enddef", which the image's static initialisers set.
uint32_t EndDefLength() { return ts2_rva_10749a0; }

// The parser's character classes (the game's table at 0xe7d528: bit 2 letters, bit 4 digits; bytes from 0x80 up are in
// none).
bool IsDigit(unsigned char c) { return c >= '0' && c <= '9'; }
bool IsLetterOrDigit(unsigned char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || IsDigit(c); }
bool IsNameChar(unsigned char c) { return IsLetterOrDigit(c) || c == '_'; }

cIGZOStream *Output(cBaseParser *parser) { return parser->mOutput; }
void Write(cBaseParser *parser, const char *text) { Output(parser)->SetRZCharStr(text); }

// The parameter names of a held definition and a pending call's arguments, as the interface the original calls them
// through.
cIArguments *Parameters(const DefinitionRef &definition) { return &definition->mParameters; }
cIArguments *CallArguments(PendingCall &call) { return &call.arguments; }

} // namespace

// ---- cMacroDefinition -----------------------------------------------------------------------------------------------

cMacroDefinition::~cMacroDefinition() = default;

void __fastcall cMacroDefinitionAdapters::Destruct(cMacroDefinition *self)
{
    [[msvc::forceinline_calls]] self->cMacroDefinition::~cMacroDefinition();
}

cMacroDefinition *__fastcall cMacroDefinitionAdapters::DeletingDestructor(cMacroDefinition *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cMacroDefinition::~cMacroDefinition();
    if (flags & 1) ::operator delete(self, sizeof(cMacroDefinition));
    return self;
}

// ---- held definitions -------------------------------------------------------------------------------------------------

DefinitionRef::DefinitionRef(cMacroDefinition *definition) : mDefinition(definition)
{
    if (mDefinition) mDefinition->AddRef();
}

DefinitionRef::DefinitionRef(const DefinitionRef &other) : mDefinition(other.mDefinition)
{
    if (mDefinition) mDefinition->AddRef();
}

void DefinitionRef::Reset(cMacroDefinition *definition)
{
    if (mDefinition == definition) return;
    if (definition) definition->AddRef();
    cMacroDefinition *old = mDefinition;
    mDefinition = definition;
    if (old) old->Release();
}

DefinitionRef &DefinitionRef::operator=(const DefinitionRef &other)
{
    if (this != &other) Reset(other.mDefinition);
    return *this;
}

DefinitionRef::~DefinitionRef()
{
    if (mDefinition) mDefinition->Release();
}

DefinitionRef **DefinitionVector::Insert(DefinitionRef **out, DefinitionRef *where, const DefinitionRef *value)
{
    *out = &*mVector.emplace(mVector.begin() + (where - mVector.data()), *value);
    return out;
}

DefinitionRef *DefinitionVector::EmplaceReallocate(DefinitionRef *where, const DefinitionRef *value)
{
    // Precondition (Insert's, the only caller): size() == capacity(), so emplace takes the reallocating path.
    return &*mVector.emplace(mVector.begin() + (where - mVector.data()), *value);
}

DefinitionRef *__cdecl CopyDefinitions(const DefinitionRef *first, const DefinitionRef *last, DefinitionRef *dest, void * /*allocator*/)
{
    DefinitionRef *copied = dest;
    try {
        for (; first != last; ++first, ++copied) new (copied) DefinitionRef(*first);
    } catch (...) {
        for (DefinitionRef *p = dest; p != copied; ++p) p->~DefinitionRef();
        throw;
    }
    return copied;
}

// ---- the definition searches ------------------------------------------------------------------------------------------

bool NameBefore(const char *aBegin, const char *aEnd, const char *bBegin, const char *bEnd)
{
    if (aEnd - aBegin != bEnd - bBegin) return static_cast<size_t>(aEnd - aBegin) < static_cast<size_t>(bEnd - bBegin);
    while (aEnd != aBegin) {
        const signed char x = *--aEnd, y = *--bEnd;
        if (x < y) return true;
        if (x > y) return false;
    }
    return false;
}

bool DefinitionKey::DefinitionBefore(const DefinitionRef *entry, uint32_t /*unused*/) const
{
    const std::string &name = entry->Name();
    return NameBefore(name.data(), name.data() + name.size(), begin, end);
}

bool DefinitionKey::BeforeDefinition(uint32_t /*unused*/, const DefinitionRef *entry) const
{
    const std::string &name = entry->Name();
    return NameBefore(begin, end, name.data(), name.data() + name.size());
}

DefinitionRef *__cdecl LowerBoundDefinition(DefinitionRef *first, DefinitionRef *last, const void * /*keyWord*/, const DefinitionKey *key)
{
    return std::lower_bound(first, last, *key,
                            [](const DefinitionRef &entry, const DefinitionKey &k) { return k.DefinitionBefore(&entry, 0); });
}

DefinitionRange *__cdecl EqualRangeDefinitions(DefinitionRange *out, DefinitionRef *first, DefinitionRef *last, const void * /*keyWord*/,
                                               DefinitionKey key)
{
    struct Order {
        bool operator()(const DefinitionRef &entry, const DefinitionKey &k) const { return k.DefinitionBefore(&entry, 0); }
        bool operator()(const DefinitionKey &k, const DefinitionRef &entry) const { return k.BeforeDefinition(0, &entry); }
    };
    const auto found = std::equal_range(first, last, key, Order{});
    out->first = found.first;
    out->last = found.second;
    return out;
}

// ---- define -----------------------------------------------------------------------------------------------------------

void cDefineCommand::Execute(cIArguments *args)
{
    // define name "parameters": starts recording a definition (not inside another one, not under a name defined
    // already). This command becomes the innermost meta block, so the lines up to enddef come to HandleLine.
    args->CheckSwitchesUsed();
    ThrowUnless(mState->mPendingCalls.empty(), kDefineInsideDefinition);
    const char *const *a = args->PositionalExactly(2);
    const DefinitionKey key{a[0] + std::strlen(a[0]), a[0]};
    DefinitionVector &definitions = mState->mDefinitions;
    DefinitionRef *last = definitions.mVector.data() + definitions.mVector.size();
    DefinitionRef *place = LowerBoundDefinition(definitions.mVector.data(), last, a, &key);
    // The first argument is not used (the original happens to push the name pointer there).
    if (place != last && !key.BeforeDefinition(0, place))
        throw cError(kNameDefinedAlready);
    mState->PushMetaBlock(this);
    if (mState->mTraceDefinitions) {
        // Echo: the command's name, then name(parameters).
        cIGZOStream *output = Output(mState);
        output->SetRZCharStr(args->Argument(0));
        output->SetRZCharStr(kSpace);
        output->SetRZCharStr(a[0]);
        output->SetRZCharStr(kOpenParen);
        output->SetRZCharStr(a[1]);
        output->SetRZCharStr(kCloseParen);
        output->SetRZCharStr(kNewline);
    }
    // The new definition becomes the one being recorded (a held pointer's assignment: the new one referenced, then the
    // old one dropped).
    mState->mCurrentDefinition.Reset(new cMacroDefinition());
    DefinitionRef &current = mState->mCurrentDefinition;
    current->mName.assign(a[0], std::strlen(a[0]));
    Parameters(current)->Parse(a[1], 0, 1);
    if (&current->mFile != &mState->mFileName) current->mFile.assign(mState->mFileName.data(), mState->mFileName.size());
    current->mFirstLine = static_cast<int32_t>(mState->mLine);
    current->mLevel = static_cast<int32_t>(mState->mDefinitionLevel);
}

bool cDefineCommand::HandleLine(cIGZString *text, uint32_t running)
{
    // Every line while the definition records: "enddef" (the first word) ends it: the line runs when the text around
    // it runs (the enddef command files the definition); otherwise the recording is dropped here. Any other line with
    // a word is added to the body when the text runs, and echoed when the parser echoes.
    uint32_t length;
    const char *word = NextToken(&length, text->ToChar());
    if (word && length == EndDefLength() && std::strncmp(word, kEndDef, length) == 0) {
        if (running) return true;
        mState->PopMetaBlock();
        return false;
    }
    if (running && word) {
        cMacroDefinition *definition = mState->mCurrentDefinition.Get();
        const char *chars = text->ToChar();
        definition->mLines.push_back(MacroLine{static_cast<int32_t>(mState->mLine), MacroLine::kNotRun});
        const uint32_t size = text->Strlen();
        definition->mBody.insert(definition->mBody.end(), chars, chars + size + 1);
        if (mState->mTraceDefinitions) {
            Write(mState, kIndent);
            Write(mState, chars);
            Write(mState, kNewline);
        }
    }
    return false;
}

// ---- parameter substitution -------------------------------------------------------------------------------------------

void __fastcall cBaseParserAdapters::ExpandParameters(cBaseParser *self, void *, std::string *text)
{
    [[msvc::forceinline_calls]] self->cBaseParser::ExpandParameters(text);
}

void cBaseParser::ExpandParameters(std::string *text)
{
    PendingCallVector &calls = mPendingCalls;
    if (calls.empty()) return;
    constexpr size_t npos = std::string::npos;
    size_t amp = text->size() ? text->find('&') : npos;
    if (amp == npos) return;
    std::string result;
    size_t start = 0;
    for (;;) {
        // The text up to the '&' (or the rest of it) is copied as it is.
        result.append(text->data() + start, std::min(amp - start, text->size() - start));
        if (amp == npos) break;
        size_t at = amp + 1;
        size_t next, searchFrom;
        if (text->data()[at] == '&') {
            // "&&": the second '&' starts the next copy.
            next = at;
            searchFrom = at + 1;
        } else {
            const bool braced = text->data()[at] == '{';
            if (braced) ++at;
            const size_t size = text->size();
            if (at >= size) throw cError(kMissingParameterName);
            const unsigned char first = static_cast<unsigned char>(text->data()[at]);
            if (!IsNameChar(first) || IsDigit(first)) throw cError(kBadParameterName);
            size_t end = at + 1;
            while (end < size && IsNameChar(static_cast<unsigned char>(text->data()[end]))) ++end;
            if (braced && (end >= size || text->data()[end] != '}')) throw cError(kMissingBrace);
            // The parameter's index among the definition's parameter names; the call's argument of that index.
            PendingCall &call = calls.back();
            cIArguments *names = Parameters(call.held);
            const std::string_view name(text->data() + at, end - at);
            uint32_t index = 0;
            if (names->Count() != 0) {
                for (;;) {
                    if (name == names->Argument(index)) {
                        if (!braced) result.push_back('(');
                        result.append(CallArguments(call)->Argument(index));
                        if (!braced) result.push_back(')');
                        break;
                    }
                    ++index;
                    if (index >= static_cast<uint32_t>(names->Count())) break;
                }
            }
            if (index == static_cast<uint32_t>(names->Count())) {
                // ORIGINAL-BUG: the original passes the message as the error's format string; ours formats it with
                // "%s", so a '%' could never be read as a conversion.
                std::string message(kUnknownParameter);
                message.append(*text, at, end - at);
                throw cError("%s", message.c_str());
            }
            if (braced) ++end;
            next = end;
            searchFrom = end;
        }
        const size_t size = text->size();
        amp = searchFrom < size ? text->find('&', searchFrom) : npos;
        if (next >= size) break;
        start = next;
    }
    if (text != &result) text->assign(result.data(), result.size());
}

} // namespace nGZCommandParser
