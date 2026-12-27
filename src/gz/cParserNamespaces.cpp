// nGZCommandParser::cBaseParser's namespaces and its destructor (lane HU): the namespace tree (each namespace keeps
// its child namespaces in a table of the command table's layout, values ParserNamespace *), slots 20 and 22 of the
// cIBaseParser face that open and purge namespaces, the helpers that tear namespaces and the variable tables down,
// and the destructor with its deleting form. RVAs are 1.18.0.187.
#include "gz/cBaseParser.h"
#include "gz/cIGZUnknown.h"
#include "gz/cParserTexts.h"

#include "game/game.h"
#include "game/vtable.h"

#include <algorithm>
#include <cstring>
#include <memory>
#include "gz/cIGZOStream.h"

// The destructor's address for the hook table.
#pragma comment(linker, "/alternatename:_AN_ParserNamespace_Destructor=??1ParserNamespace@nGZCommandParser@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cBaseParser_Destructor=??1cBaseParser@nGZCommandParser@@UAE@XZ")

namespace nGZCommandParser {

namespace {

inline void Uncount(void *counted) { static_cast<cIGZUnknown *>(counted)->Release(); }
inline void Write(cIGZOStream *output, const char *text) { output->SetRZCharStr(text); }

constexpr const char *kEnteringNamespace = ts2_rva_e7f34c; // "entering namespace '"
constexpr const char *kPurgingNamespace = ts2_rva_e7f378;  // "purging namespace '"
constexpr const char *kQuoteNewline = ts2_rva_d9f86c;      // the closing quote and the line end
constexpr const char *kPathSeparator = ts2_rva_da9e7c;     // ":"

// A node leaves its table: out of its bucket (the bucket's first and last node move past it), the count drops and
// the list closes over it. The node itself is not freed.
template <class Table, class Node> void UnlinkNode(Table &table, Node *node)
{
    Node **bucket = table.buckets.data() + 2 * (HashName(node->key, node->keyLength) & table.mask);
    if (bucket[1] == node) {
        if (bucket[0] == node) {
            bucket[0] = table.head;
            bucket[1] = table.head;
        } else {
            bucket[1] = node->prev;
        }
    } else if (bucket[0] == node) {
        bucket[0] = node->next;
    }
    Node *next = node->next;
    --table.size;
    node->prev->next = next;
    next->prev = node->prev;
}

// The child table's own teardown (the shared instantiation 0x472280, not hooked: ten callers elsewhere) frees every
// node without touching the namespaces they point at (Clear has dealt with them). Ours frees the nodes here and links
// the sentinel to itself, so the table's destructor frees only the sentinel and the bucket storage. The count is left
// as it was (as the original leaves it): the table is about to go.
void FreeChildNodes(CommandTable &table)
{
    CommandNode *head = table.head;
    head->prev->next = nullptr;
    for (CommandNode *node = head->next; node;) {
        CommandNode *next = node->next;
        ::operator delete(node, sizeof(CommandNode));
        node = next;
    }
    head->next = head;
    head->prev = head;
}

ParserNamespace *ChildOf(CommandNode *node) { return static_cast<ParserNamespace *>(node->value); }

} // namespace

// ---- the variable table and the name pool ----

void __cdecl VariableTable::ClearNodes(void *, VariableNode *head)
{
    head->prev->next = nullptr;
    for (VariableNode *node = head->next; node;) {
        VariableNode *next = node->next;
        std::destroy_at(&node->value);
        ::operator delete(node, sizeof(VariableNode));
        node = next;
    }
}

CommandNode **EraseChildNode(CommandTable *table, CommandNode **out, CommandNode *node)
{
    UnlinkNode(*table, node);
    CommandNode *next = node->next;
    ::operator delete(node, sizeof(CommandNode));
    *out = next;
    return out;
}

// ---- the namespace ----

void ParserNamespace::Clear(bool all)
{
    CommandNode *head = mCommands.head;
    for (CommandNode *node = head->next; node != head;) {
        ParserNamespace *child = ChildOf(node);
        if (!all && child->mUseCount != 0) {
            // Still open on the parser's stack: emptied, kept.
            child->Clear(false);
            node = node->next;
            continue;
        }
        delete child;
        CommandNode *next = node->next;
        UnlinkNode(mCommands, node);
        ::operator delete(node, sizeof(CommandNode));
        node = next;
    }
    if (mVariables.size != 0) {
        VariableTable::ClearNodes(&mVariables.head, mVariables.head);
        mVariables.head->next = mVariables.head;
        mVariables.head->prev = mVariables.head;
        mVariables.size = 0;
        std::fill(mVariables.buckets.begin(), mVariables.buckets.end(), mVariables.head);
    }
    mNames.Clear();
}

ParserNamespace::~ParserNamespace()
{
    // ORIGINAL-BUG: Clear(false) keeps the children still open on the parser's stack; the child table's teardown
    // below then frees their nodes but not them (each such namespace, its tables and pool leak). It happens when a
    // parser is destroyed with namespaces open.
    Clear(false);
    FreeChildNodes(mCommands);
    // Then the members: the pool, the child table's sentinel, the variable table (the original frees the pool first).
}

NamespaceLookup *ParserNamespace::FindPath(NamespaceLookup *out, const std::string &path)
{
    const size_t colon = path.find(':');
    const std::string first(path.data(), std::min(colon, path.size()));
    const KeyView key{first.c_str(), static_cast<uint32_t>(first.size())};
    FindResult found;
    mCommands.Find(&found, &key, HashName(key.ptr, key.length));
    CommandNode *node = found.found ? found.found : mCommands.head;
    if (node == mCommands.head) {
        out->owner = nullptr;
        out->node = node;
        return out;
    }
    if (colon >= path.size() - 1) { // the last name of the path (a ':' at its end ends it too)
        out->owner = this;
        out->node = node;
        return out;
    }
    const std::string rest(path.data() + colon + 1, path.size() - (colon + 1));
    return ChildOf(node)->FindPath(out, rest);
}

// ---- slots 20 and 22 ----

void cBaseParser::PushNamespace(const char *name)
{
    if (mTraceNamespaces) {
        cIGZOStream *output = mOutput;
        Write(output, kEnteringNamespace);
        Write(output, name);
        Write(output, kQuoteNewline);
    }
    ParserNamespace *child;
    {
        const std::string text(name);
        ParserNamespace *current = mNamespaces.back();
        const KeyView key{text.c_str(), static_cast<uint32_t>(text.size())};
        KeyView stored;
        // The name goes into the pool on every visit, also when the namespace exists already.
        current->mNames.Store(&stored, &key);
        InsertResult inserted;
        current->mCommands.Insert(&inserted, &stored);
        child = ChildOf(inserted.node);
        if (!child) {
            child = new ParserNamespace;
            inserted.node->value = child;
        }
    }
    mNamespaces.push_back(child);
    ++child->mUseCount;
    mNamespaceLengths.push_back(static_cast<uint32_t>(mNamespacePath.size()));
    mNamespacePath.append(name);
    mNamespacePath.append(kPathSeparator, 1);
}

void cBaseParser::PurgeNamespace(const char *name)
{
    if (mTraceNamespaces) {
        cIGZOStream *output = mOutput;
        Write(output, kPurgingNamespace);
        Write(output, name);
        Write(output, kQuoteNewline);
    }
    const std::string path(name);
    NamespaceLookup found;
    mGlobalNamespace.FindPath(&found, path);
    if (!found.owner) return;
    ParserNamespace *child = ChildOf(found.node);
    if (child->mUseCount != 0) {
        child->Clear(false); // open on the stack: emptied only
        return;
    }
    delete child;
    CommandNode *next;
    EraseChildNode(&found.owner->mCommands, &next, found.node);
}

// ---- the pending calls ----

void __cdecl DestroyPendingCalls(PendingCall *first, PendingCall *last, void *)
{
    for (; first != last; ++first) std::destroy_at(first); // the arguments, then the definition released
}

namespace {

// 0xafe000: the pending calls' vector destroyed (std::vector's teardown): the elements in order, then the storage, the
// pointers null.
void DestroyPendingCallVector(PendingCallVector *calls)
{
    calls->clear();
    calls->shrink_to_fit();
}

} // namespace

// ---- the destructor ----

cBaseParser::~cBaseParser()
{
    if (mInitialised) Shutdown();
    // The members in reverse order. The held objects are let go here, in the original's order (the command lists, the
    // definition being recorded, the pending calls, the definitions, then the source, handler and output below); the
    // emptied containers and the other members go after this body (the compiler's destructors: the text, the
    // namespace vectors and path, the conditions and blocks, the file name, the global namespace, the bucket vectors
    // and the evaluator's table). Only memory is freed in a different order.
    mMetaCommands.Destroy();
    mCommandList.Destroy();
    mCurrentDefinition.Reset(nullptr);
    DestroyPendingCallVector(&mPendingCalls);
    mDefinitions.mVector.clear(); // each released (slot 1)
    mDefinitions.mVector.shrink_to_fit();
    mNames.Clear();
    mCommands.Clear(); // each released (slot 2)
    if (mSource) mSource->Release();
    if (mHandler) Uncount(mHandler);
    if (mOutput) mOutput->Release();
}

// ---- adapters ----

void __fastcall cBaseParserAdapters::PushNamespace(void *face, void *, const char *name)
{
    [[msvc::forceinline_calls]] cBaseParser::FromParserFace(face)->cBaseParser::PushNamespace(name);
}
void __fastcall cBaseParserAdapters::PurgeNamespace(void *face, void *, const char *name)
{
    [[msvc::forceinline_calls]] cBaseParser::FromParserFace(face)->cBaseParser::PurgeNamespace(name);
}
cBaseParser *__fastcall cBaseParserAdapters::DeletingDestructor(cBaseParser *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cBaseParser::~cBaseParser();
    if (flags & 1) ::operator delete(self, sizeof(cBaseParser));
    return self;
}
void __fastcall cBaseParserAdapters::ResetNamePool(NamePool *pool, void *) { pool->Clear(); }
CommandNode **__fastcall cBaseParserAdapters::EraseChildNode(CommandTable *table, void *, CommandNode **out, CommandNode *node)
{
    return nGZCommandParser::EraseChildNode(table, out, node);
}
InsertResult *__fastcall cBaseParserAdapters::InsertChild(CommandTable *table, void *, InsertResult *out, const KeyView *key)
{
    return table->Insert(out, key);
}
void __fastcall cBaseParserAdapters::RehashChildren(CommandTable *table, void *, uint32_t n) { table->Rehash(n); }
void __fastcall cBaseParserAdapters::DestroyPendingCallVector(PendingCallVector *calls, void *)
{
    nGZCommandParser::DestroyPendingCallVector(calls);
}

} // namespace nGZCommandParser
