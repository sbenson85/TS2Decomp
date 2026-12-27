// nGZCommandParser::cBaseParser: the run path (lane IH): running a file, the files a wildcard names, a text and a
// line (cIBaseParser slots 12, 13, 14, 15) and stripping a line's comments; setting up the built-in commands (slot
// 0); setting a variable (primary slot 1).
// RVAs are 1.18.0.187. The class is hook-shaped (cBaseParser.h): `this` is the whole parser, the adapters take the face.
#include "gz/cBaseParser.h"

#include "game/game.h"

#include "gz/cGZDBSegmentPackedFile.h" // GZServiceAllocator
#include "gz/cICommand.h"
#include "gz/cIGZString.h"
#include "gz/ParserFunctions.h"
#include "gz/cParserTexts.h"
#include "gz/cIGZOStream.h"
#include "rz/DirectoryScan.h"
#include "rz/cRZFileName.h"

#include <cmath>
#include <cstring>
#include <new>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace nGZCommandParser {

namespace {

constexpr const char *kHashCloseWithoutOpen = ts2_rva_e7f458;  // "'#>' without matching '#<'"
constexpr const char *kUnknownCommand = ts2_rva_e7f2a4;        // "Unknown command"
constexpr const char *kErrorInCommand = ts2_rva_e7f2b4;        // "%s\n      in command '%s'. OnErrorClearParserTempState called."
constexpr const char *kUnknownErrorInCommand = ts2_rva_e7f2f4; // "%s (unknown exception type)\n      in command '%s'"

// The blanks of the game's character table (0xe7d528, bit 1): tab, line feed, carriage return and space.
inline bool IsBlank(unsigned char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }

} // namespace

bool cBaseParser::AppendUncommented(const char *text, std::string *out)
{
    const char *begin = text;
    const char *end = text + std::strlen(text);
    if (mCommentDepth == 0) {
        while (begin < end && IsBlank(*begin)) ++begin;
        if (begin < end)
            while (IsBlank(end[-1])) {
                --end;
                if (end <= begin) break;
            }
    }
    const char *hash = static_cast<const char *>(std::memchr(begin, '#', end - begin));
    for (;;) {
        const char *stop = end;
        if (hash) {
            const char *next = hash + 1;
            stop = hash;
            if (next != end && (*next == '<' || *next == '>')) {
                if (*next == '<') {
                    // Only the text before the outermost "#<" is kept (`begin` stays: the text after a "#<" inside a
                    // comment is not).
                    if (mCommentDepth == 0 && begin < hash) out->append(begin, hash - begin);
                    ++mCommentDepth;
                } else {
                    if (mCommentDepth == 0) throw cError(kHashCloseWithoutOpen);
                    if (--mCommentDepth == 0) begin = next = hash + 2;
                }
                hash = static_cast<const char *>(std::memchr(next, '#', end - next));
                continue;
            }
        }
        // A plain '#' (or the end): the rest is a comment.
        if (mCommentDepth == 0 && stop != begin) out->append(begin, stop - begin);
        return out->size() != 0;
    }
}

void cBaseParser::RunLine(const char *text)
{
    mCommandDepth = static_cast<uint32_t>(-1);
    // Both handlers end the same way: the blocks reset, then a cError naming the line. ORIGINAL-BUG: the message is the
    // new error's format string (a '%' in the line or the error's text is read as a conversion again).
    auto rethrow = [&](const char *format, const cIGZExceptionBase *error) {
        ResetBlocks();
        const char *message = error->GetText();
        mText.AsInterface()->Sprintf(format, message, text);
        throw cError(mText.mString.c_str());
    };
    try {
        if (mSpareLines.empty()) {
            ListItem spare;
            mSpareLines.push_back(spare);
        }
        mRunningLines.splice(mRunningLines.begin(), mSpareLines, mSpareLines.begin());
        const auto node = mRunningLines.begin();
        ListItem &item = *node;
        try {
            item.text.mString.clear();
            if (mPendingCalls.empty()) AppendUncommented(text, &item.text.mString);
            else item.text.mString.assign(text); // inside a call being recorded: kept as it is
            if (!item.text.mString.empty() &&
                (mMetaBlocks.empty() ||
                 static_cast<cIMetaCommand *>(mMetaBlocks.back())->HandleLine(item.text.AsInterface(), mConditions.back().active))) {
                ExpandVariables(item.text.AsInterface(), true);
                cArguments &arguments = item.arguments;
                arguments.Parse(item.text.mString.c_str(), 1, mCaseSensitive);
                if (arguments.Count() != 0) {
                    const int32_t length = arguments.ArgumentLength(0);
                    const char *name = arguments.Argument(0);
                    cICommand *command = FindCommand(name, static_cast<uint32_t>(length));
                    ThrowIfNull(command, kUnknownCommand);
                    const int32_t depth = static_cast<int32_t>(mConditions.size());
                    mCommandDepth = static_cast<uint32_t>(depth + static_cast<int32_t>(command->GetLevelOffset()));
                    command->Execute(&arguments);
                    if (command->ChecksSwitches()) arguments.CheckSwitchesUsed();
                }
            }
        } catch (...) {
            mSpareLines.splice(mSpareLines.begin(), mRunningLines, node);
            throw;
        }
        mSpareLines.splice(mSpareLines.begin(), mRunningLines, node);
    } catch (const cError &error) {
        rethrow(kErrorInCommand, &error);
    } catch (const cIGZExceptionBase &error) {
        rethrow(kUnknownErrorInCommand, &error);
    }
}

namespace {

constexpr const char *kLinePrefix = ts2_rva_e7f1fc;       // "%s(%d): error: "
constexpr const char *kUnbalancedBlock = ts2_rva_e7f20c;  // "Unbalanced block command in '%s': too many or two few 'end's.\n"
constexpr const char *kUnbalancedMeta = ts2_rva_e7f250;   // "Unbalanced meta command in '%s': look for missing close tag ..."
constexpr const char *kPathNotSupported = ts2_rva_e7f1a4; // "Path type not supported: %s"
constexpr const char *kFileNotFound = ts2_rva_e7f1c0;     // "File not found"
constexpr const char *kQuote = ts2_rva_dddf9c;            // "'"
constexpr const char *kQuoteEquals = ts2_rva_e7eb00;      // "' = '"
constexpr const char *kQuoteLine = ts2_rva_d9f86c;        // "'\n"


// A cRZString local, built and destroyed by the game's bodies (Construct / Destruct) as the original's are.
struct LocalString {
    union {
        cRZString value;
    };
    LocalString() { value.Construct(); }
    explicit LocalString(const char *text) { value.Construct(text); }
    // Built by a game function that constructs its out argument (e.g. cRZFileName::GetDrivePath).
    template <class Build> LocalString(std::in_place_t, Build build) { build(&value); }
    ~LocalString() { value.Destruct(); }
    LocalString(const LocalString &) = delete;
    LocalString &operator=(const LocalString &) = delete;
};

// The pieces of slot 13 (RunFiles).
constexpr const char *kErrorsParsingFiles = ts2_rva_e7f1d0; // "Errors parsing files!\n"
constexpr const char *kNewline = ts2_rva_d9e644;            // "\n"
constexpr const char *kNewlineTab = ts2_rva_df7240;         // "\n\t"
constexpr const char *kUnknownException = ts2_rva_e7f1e8;   // "\n\tUnknown exception"

// A directory scan on the stack (our ::DirectoryScan, src/rz/DirectoryScan.h; lane LY switched it from the original
// callees): built for a directory, it finds the entries matching a name pattern; the matches are then listed by name,
// or by full path (with the directories below it). Built and destroyed through the class's adapters, the addressable
// entry points tests stand in for.
class FileScan {
public:
    // Built for the file name's drive and directory (a copy of them, gone again once the scan is built).
    explicit FileScan(cRZFileName *fileName)
    {
        LocalString directory(std::in_place, [&](cRZString *out) { fileName->GetDrivePath(out); });
        mScan = DirectoryScanAdapters::Construct(mRaw, nullptr, &directory.value, false, false, false);
    }
    ~FileScan() { DirectoryScanAdapters::Destruct(mScan, nullptr); }
    FileScan(const FileScan &) = delete;
    FileScan &operator=(const FileScan &) = delete;
    void Find(cRZString *pattern) { mScan->SetPattern(pattern, true); }
    void ListNames(dscan::PathList *out) { mScan->ListFiles(out); }
    void ListPaths(const cRZString *directory, dscan::PathList *out) { mScan->ListFilesBelow(directory, out, true); }

private:
    alignas(::DirectoryScan) unsigned char mRaw[sizeof(::DirectoryScan)];
    ::DirectoryScan *mScan;
};

// Memory from operator new handed to a constructor body: freed again if the body throws.
template <class Body> void *ConstructIn(uint32_t size, Body body)
{
    void *raw = ::operator new(size);
    try {
        body(raw);
    } catch (...) {
        ::operator delete(raw, size);
        throw;
    }
    return raw;
}

} // namespace

void cBaseParser::RunText(char *text, uint32_t /*size*/, const char *fileName)
{
    const std::string saved(mFileName);
    mFileName.assign(fileName);
    const size_t openBlocks = mOpenBlocks.size();
    const size_t metaBlocks = mMetaBlocks.size();
    mFileName.assign(fileName); // the original assigns it twice
    for (uint32_t line = 1; text; ++line) {
        char *start = text;
        char *lineBreak = std::strchr(text, '\r');
        char *lineFeed = std::strchr(text, '\n');
        if (!lineBreak || (lineFeed && lineFeed < lineBreak)) lineBreak = lineFeed;
        if (!lineBreak) {
            text = nullptr;
        } else {
            const char c = *lineBreak;
            text = lineBreak + 1;
            *lineBreak = 0;
            if (*text == static_cast<char>(c ^ 7)) text = lineBreak + 2; // "\r\n" or "\n\r": one break
        }
        try {
            mLine = line;
            RunLine(start);
        } catch (const cIGZExceptionBase &) {
            if (!mErrorPrefixed) {
                LocalString prefix;
                prefix.value.Sprintf(kLinePrefix, fileName, line);
                mText.mString.insert(0, prefix.value.mString);
            }
            if (!mIgnoreErrors) {
                mErrorPrefixed = 1;
                // ORIGINAL-BUG: the text is the new cError's format string (a '%' in it is read as a conversion).
                throw cError(mText.mString.c_str());
            }
        }
    }
    if (mOpenBlocks.size() != openBlocks) throw cError(kUnbalancedBlock, fileName);
    if (mMetaBlocks.size() != metaBlocks) throw cError(kUnbalancedMeta, fileName);
    mFileName = saved;
}

void cBaseParser::RunFile(const char *path, uint32_t flags)
{
    LocalString resolved(path);
    if (flags & 1) mSource->ResolvePath(path, mFileName.c_str(), resolved.value.AsInterface());
    if (!mSource->AcceptsPath(resolved.value.mString.c_str())) {
        mText.AsInterface()->Sprintf(kPathNotSupported, path);
        // ORIGINAL-BUG: the message is the new cError's format string (a '%' in the path is read as a conversion).
        throw cError(mText.mString.c_str());
    }
    FileData data;
    if (mSource->ReadFile(resolved.value.mString.c_str(), &data))
        RunText(data.data(), static_cast<uint32_t>(data.size()) - 1, resolved.value.mString.c_str());
    else if (!(flags & 2))
        throw cError(kFileNotFound);
}

void cBaseParser::RunFiles(const char *pattern, uint32_t flags)
{
    LocalString resolved(pattern);
    if (flags & 1) mSource->ResolvePath(pattern, mFileName.c_str(), resolved.value.AsInterface());
    flags &= ~1u;
    cRZFileName fileName(resolved.value);
    LocalString directory(std::in_place, [&](cRZString *out) { fileName.GetDrivePath(out); });
    FileScan files(&fileName);
    dscan::PathList list;
    {
        // The name and extension (0x1c8804: Assemble(0xc), then a copy of the assembled path).
        LocalString spec(std::in_place, [&](cRZString *out) {
            fileName.Assemble(0xc);
            out->Construct(fileName.mFull, 0, 0xFFFFFFFF);
        });
        files.Find(&spec.value);
    }
    const bool fullPaths = (flags & 4) != 0;
    if (fullPaths) files.ListPaths(&directory.value, &list);
    else files.ListNames(&list);

    LocalString errors;
    const auto noteFailure = [&](const std::string &path) {
        if (errors.value.mString.empty()) errors.value.mString.assign(kErrorsParsingFiles);
        errors.value.mString.append(kNewline);
        errors.value.mString.append(path);
    };
    for (const dscan::Path &node : list) {
        LocalString item;
        if (fullPaths) item.value.mString = node.s.mString;
        else item.value.mString = directory.value.mString + node.s.mString;
        try {
            RunFile(item.value.mString.c_str(), flags);
        } catch (const cIGZExceptionBase &error) {
            // The original has a cError handler and a cIGZExceptionBase one doing the same (cError is one).
            noteFailure(item.value.mString);
            errors.value.mString.append(kNewlineTab);
            errors.value.mString.append(error.GetText());
        } catch (...) {
            noteFailure(item.value.mString);
            errors.value.mString.append(kUnknownException);
        }
    }
    // ORIGINAL-BUG: the collected text is the new cError's format string (a '%' in a path or message is a conversion).
    if (!errors.value.mString.empty()) throw cError(errors.value.mString.c_str());
}

bool cBaseParser::Initialise(uint8_t caseSensitive)
{
    if (mInitialised) return false;
    mInitialised = 1;
    RestartViaReset();
    mCaseSensitive = caseSensitive;
    SetOutput(nullptr);
    // The built-in commands (gz/CommandParser.h), in the original's order.
    RegisterCommand(new cIncludeCommand);
    RegisterCommand(new cSincludeCommand);
    RegisterCommand(new cWildIncludeCommand);
    RegisterCommand(new cEndCommand);
    RegisterCommand(new cIgnoreErrorsCommand);
    RegisterCommand(new cListCommandsCommand);
    RegisterCommand(new cEvalCommand);
    RegisterCommand(new cAssertCommand);
    RegisterCommand(new cSetCommand);
    RegisterCommand(new cSetECommand);
    RegisterCommand(new cSetBCommand);
    RegisterCommand(new cSetICommand);
    RegisterCommand(new cSetFCommand);
    RegisterCommand(new cSetCCommand);
    RegisterCommand(new cSetV2Command);
    RegisterCommand(new cSetV3Command);
    RegisterCommand(new cSetV4Command);
    RegisterCommand(new cNamespaceCommand);
    RegisterCommand(new cPurgeCommand);
    RegisterCommand(new cIfCommand);
    RegisterCommand(new cElseIfCommand);
    RegisterCommand(new cElseCommand);
    RegisterCommand(new cEndIfCommand);
    RegisterCommand(new cDefineCommand);
    RegisterCommand(new cEndDefCommand);
    RegisterCommand(new cUndefineCommand);
    RegisterCommand(new cCreateCommand);
    RegisterCommand(new cArrayCreateCommand);
    RegisterCommand(new cDumpParserStateCommand);
    RegisterCommand(new cDebugParserCommand);
    RegisterCommand(new cShowArgumentsCommand);
    RegisterCommand(new cDebuggerBreakCommand);
    RegisterCommand(new cVersionCommand);
    RegisterCommand(new cTraceCommand);
    RegisterCommand(new cLogCommand);
    RegisterCommand(new cAliasCommand);
    // The evaluator functions (cFunctionT<cBaseParser>), registered through their cIExpressionFunction face.
    RegisterMetaCommand(static_cast<gzexpr::cIExpressionFunction *>(new cVarExistsFunction));
    RegisterMetaCommand(static_cast<gzexpr::cIExpressionFunction *>(new cDefinitionExistsFunction));
    RegisterMetaCommand(static_cast<gzexpr::cIExpressionFunction *>(new cCommandExistsFunction));
    RegisterMetaCommand(static_cast<gzexpr::cIExpressionFunction *>(new cMinVersionFunction));
    RegisterMetaCommand(static_cast<gzexpr::cIExpressionFunction *>(new cMaxVersionFunction));
    RegisterMetaCommand(static_cast<gzexpr::cIExpressionFunction *>(new cMatchFunction));
    return true;
}

VariableTable::InsertResult *VariableTable::Insert(InsertResult *out, const KeyView *key)
{
    // The same table layout as CommandTable (the nodes share its first four words): its Find and Rehash.
    auto *table = reinterpret_cast<CommandTable *>(this);
    const uint32_t hash = HashName(key->ptr, key->length);
    FindResult where;
    table->Find(&where, key, hash);
    if (where.found) {
        out->node = reinterpret_cast<VariableNode *>(where.found);
        out->inserted = 0;
        return out;
    }
    if (size == 0x6666666) throw std::range_error("unordered_map/set too long");
    auto *node = static_cast<VariableNode *>(::operator new(sizeof(VariableNode)));
    node->key = key->ptr;
    node->keyLength = key->length;
    new (&node->value) std::string();
    CommandNode *position = where.position;
    // Grow first when the new node would pass the load limit (CommandTable::Insert's policy).
    const float afterInsert = static_cast<float>(size + 1);
    if (afterInsert / static_cast<float>(bucketCount) > maxLoad) {
        const float needed = static_cast<float>(std::ceil(static_cast<double>(afterInsert / maxLoad)));
        const uint32_t wanted = static_cast<uint32_t>(static_cast<int64_t>(needed));
        const uint32_t target = wanted > 8 ? wanted : 8;
        uint32_t request;
        if (bucketCount >= target) request = bucketCount;
        else if (bucketCount >= 0x200) request = target;
        else request = (bucketCount << 3) >= target ? (bucketCount << 3) : target;
        try {
            table->Rehash(request);
        } catch (...) {
            node->value.~basic_string();
            ::operator delete(node, sizeof(VariableNode));
            throw;
        }
        const KeyView nodeKey{node->key, node->keyLength};
        FindResult again;
        table->Find(&again, &nodeKey, hash);
        position = again.position;
    }
    auto *linked = reinterpret_cast<CommandNode *>(node);
    CommandNode *previous = position->prev;
    ++size;
    linked->prev = previous;
    linked->next = position;
    previous->next = linked;
    position->prev = linked;
    CommandNode **bucket = table->buckets.data() + 2 * (hash & mask);
    CommandNode *first = bucket[0];
    if (first == table->head) {
        bucket[0] = linked;
        bucket[1] = linked;
    } else if (first == position) {
        bucket[0] = linked;
    } else if (bucket[1] == previous) {
        bucket[1] = linked;
    }
    out->node = node;
    out->inserted = 1;
    return out;
}

void cBaseParser::SetVariable(const char *name, const char *value)
{
    if (mTraceAssignments) {
        std::string path(mNamespacePath);
        path.append(name);
        cIGZOStream *output = mOutput;
        output->SetRZCharStr(kQuote);
        output->SetRZCharStr(path.c_str());
        output->SetRZCharStr(kQuoteEquals);
        output->SetRZCharStr(value);
        output->SetRZCharStr(kQuoteLine);
    }
    ParserNamespace *ns = mNamespaces.back();
    // "a:b:name": each name before a ':' is a child namespace, made when missing (its name is copied into the pool
    // every time, as the original does).
    for (const char *colon = std::strchr(name, ':'); colon; colon = std::strchr(name, ':')) {
        const std::string part(name, static_cast<size_t>(colon - name));
        const KeyView partKey{part.c_str(), static_cast<uint32_t>(part.size())};
        KeyView stored;
        ns->mNames.Store(&stored, &partKey);
        InsertResult child;
        ns->mCommands.Insert(&child, &stored);
        auto *&next = reinterpret_cast<ParserNamespace *&>(child.node->value);
        if (!next)
            next = static_cast<ParserNamespace *>(
                ConstructIn(sizeof(ParserNamespace), [](void *raw) { static_cast<ParserNamespace *>(raw)->Construct(); }));
        ns = next;
        name = colon + 1;
    }
    const std::string copy(value);
    const KeyView key{name, static_cast<uint32_t>(std::strlen(name))};
    FindResult found;
    reinterpret_cast<CommandTable *>(&ns->mVariables)->Find(&found, &key, HashName(key.ptr, key.length));
    std::string *target;
    if (found.found && found.found != reinterpret_cast<CommandNode *>(ns->mVariables.head)) {
        target = &reinterpret_cast<VariableNode *>(found.found)->value;
    } else {
        KeyView stored;
        ns->mNames.Store(&stored, &key);
        VariableTable::InsertResult inserted;
        ns->mVariables.Insert(&inserted, &stored);
        target = &inserted.node->value;
    }
    *target = copy;
}

void __fastcall cBaseParserAdapters::RunLine(void *face, void *, const char *text) { [[msvc::forceinline_calls]] cBaseParser::FromParserFace(face)->cBaseParser::RunLine(text); }
void __fastcall cBaseParserAdapters::RunText(void *face, void *, char *text, uint32_t size, const char *fileName)
{
    [[msvc::forceinline_calls]] cBaseParser::FromParserFace(face)->cBaseParser::RunText(text, size, fileName);
}
void __fastcall cBaseParserAdapters::RunFile(void *face, void *, const char *path, uint32_t flags) { [[msvc::forceinline_calls]] cBaseParser::FromParserFace(face)->cBaseParser::RunFile(path, flags); }
void __fastcall cBaseParserAdapters::RunFiles(void *face, void *, const char *pattern, uint32_t flags)
{
    [[msvc::forceinline_calls]] cBaseParser::FromParserFace(face)->cBaseParser::RunFiles(pattern, flags);
}
bool __fastcall cBaseParserAdapters::Initialise(void *face, void *, uint8_t caseSensitive) { [[msvc::forceinline_calls]] return cBaseParser::FromParserFace(face)->cBaseParser::Initialise(caseSensitive); }
void __fastcall cBaseParserAdapters::SetVariable(cBaseParser *self, void *, const char *name, const char *value) { [[msvc::forceinline_calls]] self->cBaseParser::SetVariable(name, value); }
VariableTable::InsertResult *__fastcall cBaseParserAdapters::InsertVariable(VariableTable *table, void *, VariableTable::InsertResult *out, const KeyView *key)
{
    return table->Insert(out, key);
}

bool __fastcall cBaseParserAdapters::AppendUncommented(cBaseParser *self, void *, const char *text, std::string *out)
{
    [[msvc::forceinline_calls]] return self->cBaseParser::AppendUncommented(text, out);
}

} // namespace nGZCommandParser
