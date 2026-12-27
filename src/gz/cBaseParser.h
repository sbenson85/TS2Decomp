#pragma once
// nGZCommandParser::cBaseParser, the command parser's base class (the cheat console, the log configuration and the
// other text parsers derive from it). RVAs are 1.18.0.187.
//
// RTTI: cBaseParser derives from cParserIsState (with its cState at +4: a type id) and, virtually, from cIBaseParser
// (which itself derives virtually from cIGZUnknown). The compiler lays it out as the image does: the primary vtable at
// +0 (5 slots), the cState id at +4, the virtual base table pointer at +8, the fields, then the virtual bases, each
// preceded by a vtordisp word: cIGZUnknown at +0x1b0 (3 slots) and cIBaseParser at +0x1b8 (51 slots; its own vbptr at
// +0x1bc). In a derived parser the virtual bases sit further out.
#include "game/owned.h"
#include "gz/CommandParser.h"
#include "gz/cArguments.h"
#include "gz/EvalFunctionTable.h"
#include "gz/MacroDefinition.h"
#include "gz/cFileSource.h"
#include "misc/UtilitiesC.h"
#include "rz/cRZString.h"
#include "simantics/cTSBehaviorTree.h" // RefPtrVector
#include "game/game.h"
#include "game/vtable.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <new>
#include <string>
#include <vector>
#include "gz/cIBaseParser.h"
#include "gz/cICommand.h"
#include "gz/cIGZOStream.h"
#include "gz/cState.h"
#include "ifaces/cRZRefCount.h"

namespace nGZCommandParser {

// A node of the namespace's variable table: the list links, the name (in the namespace's NamePool) and the value.
struct VariableNode {
    VariableNode *next;   // +0
    VariableNode *prev;   // +4
    const char *key;      // +8
    uint32_t keyLength;   // +0xc
    std::string value;    // +0x10
};
static_assert(sizeof(VariableNode) == 0x28, "VariableNode layout");

// The variable table: the same hash table layout as CommandTable, with VariableNode nodes.
struct VariableTable {
    float maxLoad;                       // +0 (1.0)
    VariableNode *head;                  // +4 sentinel of the circular node list
    uint32_t size;                       // +8
    std::vector<VariableNode *> buckets; // +0xc two list pointers per bucket
    uint32_t mask;                       // +0x18 bucketCount - 1
    uint32_t bucketCount;                // +0x1c

    // 0xafcb90 (__cdecl; the first argument, the list's allocator, unused): frees every node after the sentinel
    //  (each value string destroyed), the circle broken first at the last node. The sentinel stays, unlinked.
    static void __cdecl ClearNodes(void *unused, VariableNode *head);

    // The empty table, as CommandTable's constructor builds it (inline in 0xafdc40; the sentinel's string is never
    // constructed: only its links are set).
    VariableTable();
    // As the library's container destructor 0xafdda0 (a std::unordered_map instantiation): the nodes, then the
    // sentinel (the bucket vector is a member).
    ~VariableTable();
    VariableTable(const VariableTable &) = delete;
    VariableTable &operator=(const VariableTable &) = delete;

    struct InsertResult {
        VariableNode *node;
        uint8_t inserted; // false when the name was already there
    };
    // 0xafd050 (__thiscall, ret 8, returns out; only SetVariable calls it): finds the name or adds a node for it with
    // an empty value: CommandTable::Insert's algorithm on this layout (CommandTable's Find and Rehash), the limit
    // 0x6666666 nodes ("unordered_map/set too long").
    InsertResult *Insert(InsertResult *out, const KeyView *key);
};
static_assert(sizeof(VariableTable) == 0x20, "VariableTable layout");

struct ParserNamespace;
// Where a namespace path leads (0xb036d0): the namespace whose child table holds the last name, and that node; the
// owner null (and the node the table's sentinel) when a name on the way is missing.
struct NamespaceLookup {
    ParserNamespace *owner;
    CommandNode *node;
};

// A namespace of the parser (0x50 bytes): the global one is a member of the parser (+0x78), and the parser's
// "namespace" command (cIBaseParser slot 20, 0xb05770) makes one per block it opens. Variables, commands, the pool
// their names are copied into, and a word the constructor clears.
struct ParserNamespace {
    VariableTable mVariables; // +0
    CommandTable mCommands;   // +0x20
    NamePool mNames;          // +0x40
    uint32_t mUseCount;       // +0x4c (0): how many times it is open on the parser's namespace stack
    // mCommands holds the child namespaces: the nodes' values are ParserNamespace * (owned).

    // 0xafdc40: two empty tables (a self-linked sentinel, 8 buckets, load 1.0), an empty pool and the use count
    // cleared.
    ParserNamespace();
    // 0xafe800: Clear(false), the pool, the child table (the shared 0x472280: nodes and buckets freed, the values
    // not), the variable table.
    ~ParserNamespace();
    ParserNamespace(const ParserNamespace &) = delete;
    ParserNamespace &operator=(const ParserNamespace &) = delete;
    // The constructor and destructor on storage the caller owns (the tests' and the game's raw blocks).
    ParserNamespace *Construct() { return ::new (this) ParserNamespace; }
    void Destruct() { this->~ParserNamespace(); }
    // 0xb05d70 (__thiscall, ret 4): empties the namespace: each child namespace destroyed and its node removed, or,
    // when `all` is false and the child is open on the stack (use count not 0), only emptied the same way; then the
    // variables freed and the name pool emptied.
    void Clear(bool all);
    // 0xb036d0 (__thiscall, ret 8, returns out): follows a path of names separated by ':' through the child tables
    // ("a:b:c"; a ':' at the end ends the path).
    NamespaceLookup *FindPath(NamespaceLookup *out, const std::string &path);
};
static_assert(sizeof(ParserNamespace) == 0x50, "ParserNamespace layout");

// 0xafd700 (__thiscall on a namespace's child table, ret 8, returns out): the node removed from its bucket and the
// list and freed (its value is not touched); *out = the node after it.
CommandNode **EraseChildNode(CommandTable *table, CommandNode **out, CommandNode *node);

// An element of the parser's pending calls (+0x11c; 0x34 bytes; the create command's frames): a macro definition
// (held) and the arguments of the call. A copy holds the definition, then copies the arguments (cArguments' copy
// constructor); destruction destroys the arguments, then releases the definition. The vector is a
// std::vector<PendingCall> (no move: its growth, 0xafc6c0, copies the elements, then destroys the old ones).
struct PendingCall {
    DefinitionRef held;   // +0
    cArguments arguments; // +4
};
static_assert(sizeof(PendingCall) == 0x34 && offsetof(PendingCall, arguments) == 4, "PendingCall layout");
using PendingCallVector = std::vector<PendingCall>;
static_assert(sizeof(PendingCallVector) == 0xc, "a std::vector");

// 0xafc470 (__cdecl (first, last, allocator)): destroys the pending calls: each one's arguments (cArguments'
// destructor), then its definition released.
void __cdecl DestroyPendingCalls(PendingCall *first, PendingCall *last, void *allocator);

// The parser's own state base: a cState with the parser's type id (the state commands get when no other was handed
// over, slot 3).
struct cParserIsState : cState {
    static constexpr uint32_t kTypeId = 0x8ba83acb;
    cParserIsState() : cState(kTypeId) {}
};

class cBaseParser : public cParserIsState, public virtual cIBaseParser {
public:
    static constexpr uint32_t kVTable = 0xe7db24;           // primary (5 slots)
    static constexpr uint32_t kUnknownVTable = 0xe7db3c;    // the cIGZUnknown face (3 slots)
    static constexpr uint32_t kParserVTable = 0xe7db4c;     // the cIBaseParser face (51 slots)
    static constexpr uint32_t kVbTable = 0xe7dc18;          // {-8, 0x1a8, 0x1b0}
    static constexpr uint32_t kParserFaceVbTable = 0xe7dc24; // cIBaseParser's own: {-4, -12}
    // What the virtual bases' own constructors store when this is the most derived class.
    static constexpr uint32_t kIGZUnknownVTable = 0xd9b428;    // cIGZUnknown's (all _purecall)
    static constexpr uint32_t kIBaseParserVTable = 0xdb574c;   // cIBaseParser's (all _purecall)
    static constexpr uint32_t kIBaseParserUnknownVTable = 0xdb581c; // cIBaseParser's view of its cIGZUnknown
    static constexpr uint32_t kStateId = cParserIsState::kTypeId; // cState's type id at +4
    // The two virtual bases' offsets from the vbptr at +8 when this is the most derived class.
    static constexpr int32_t kUnknownOffset = 0x1a8, kParserOffset = 0x1b0;

    // The pure tables of the virtual bases, for the derived parsers that are still built by hand (their constructors
    // store them before cBaseParser's runs; cBaseParserTables.cpp; standalone/owned_statics.cpp aliases the owned
    // statics below to them in an image-free program).
    static const void *const kOwnPureUnknownVTable[3];  // kIGZUnknownVTable and kIBaseParserUnknownVTable: _purecall
    static const void *const kOwnPureParserVTable[51];  // kIBaseParserVTable: _purecall

    // The parser's condition stack entry (the if / elseif / else / endif commands): `level` is how many entries
    // the matching endif removes, `active` whether the current branch's text runs.
    struct Condition {
        int32_t level;
        uint8_t active;
        uint8_t elseSeen;
        uint8_t pad[2]; // left as stack bytes by the original's constructor; zero here
    };
    static_assert(sizeof(Condition) == 8, "Condition layout");

    // An element of the two lists at +0x19c and +0x1a4 (0x50 bytes; nodes of 0x58): a line being run (slot 15
    // takes one from the free list +0x1a4 to the front of the in-use list +0x19c, and gives it back after) and its
    // parsed arguments. Destruction destroys the arguments, then the text (0xafe660).
    struct ListItem {
        cRZString text;       // +0
        cArguments arguments; // +0x20
        ListItem() = default;
        // The copy the free list's push_back makes: the text copied (refcount 0), then the arguments.
        ListItem(const ListItem &other) : text(), arguments((CopyText(other.text), other.arguments)) {}
        ListItem &operator=(const ListItem &) = delete;

    private:
        void CopyText(const cRZString &from) { text.mString.assign(from.mString.c_str(), from.mString.size()); }
    };

    // 0xafd800: the members, a new file source (one reference), an empty command table and pool, the version range
    // and version -1, and the condition of the text outside any if.
    cBaseParser();
    // 0xafe1b0 (0xaff070 the deleting form, 0x1c0 bytes): Shutdown when initialised, then the members in reverse
    // order (cParserNamespaces.cpp).
    virtual ~cBaseParser();
    cBaseParser(const cBaseParser &) = delete;
    cBaseParser &operator=(const cBaseParser &) = delete;

    // A new text source as the constructor and SetSource make one (operator new, then its constructor inline: our
    // cFileSource, src/gz/cFileSource.h). No reference taken.
    static cFileSource *NewFileSource();
    // The constructor's: a new one with one reference (the first member it builds, before the function table).
    static cIParserSource *NewSource();

    // ---- The primary vtable (+0), after the destructor. ----

    // 1, 0xb06450 (name, value): sets a variable. "a:b:name" goes through (and makes) the child namespaces a and a:b
    // of the innermost open namespace; the name is copied into the namespace's pool when it is new. With +0xea set the
    // assignment is written to the output first ('path' = 'value').
    virtual void SetVariable(const char *name, const char *value);
    // 2 and 3: the level new macro definitions get (the image folds both bodies with other classes', 0x960960 and
    // 0x5b1920).
    virtual void SetDefinitionLevel(uint32_t level) { mDefinitionLevel = level; }
    virtual uint32_t GetDefinitionLevel() { return mDefinitionLevel; }
    // 4, 0xb05c80: removes the definitions whose +0x68 is `level`.
    virtual void DropDefinitionsOfLevel(int32_t level);

    // ---- cIGZUnknown (+0x1b0). cParserSlots.cpp. ----
    bool QueryInterface(uint32_t iid, void **out) override; // 0xb05940: 1 -> the cIGZUnknown face, 0x95035f4 -> cIBaseParser
    uint32_t AddRef() override;                              // 0xaff100: the count at +0xc
    uint32_t Release() override;                             // 0xb05c50: deleted at zero

    // ---- cIBaseParser (+0x1b8). ----

    // 0, 0xb02880: once (+0x10): slot 8 (restart), the case flag (+0x2c), no output (slot 24), then the 36 built-in
    // commands registered through slot 4 and the 6 evaluator functions through slot 7. True the first time.
    bool Initialise(uint8_t caseSensitive) override;
    bool Shutdown() override;                                       // 1, 0xb06760
    void SetVersionRange(int32_t lowest, int32_t highest) override; // 2, 0xb06110
    void SetContextState(void *state) override;                     // 3, 0xb06230
    void RegisterCommand(void *command) override;                   // 4, 0xb059e0
    bool UnregisterCommand(const char *name) override;              // 5, 0xb072f0
    bool UnregisterCommandObject(void *command) override;           // 6, 0xb072b0: slot 5 with the command's name
    void RegisterMetaCommand(void *command) override;               // 7, 0xb05b50
    void RestartViaReset() override;                                // 8, 0xb05ea0: slot 9 (a tail call)
    void Reset() override;                                          // 9, 0xaff120
    void ResetBlocks() override;                                    // 10, 0xb03e50
    void NoOp() override {}                                         // 11 (the image's folded bare `ret` 0x140fe0)
    // 12, 0xb04490 (path, flags): runs a file of the parser's source (+0x1c): with flags bit 0 the source resolves
    // the path against the current file first (its slot 6); its slot 3 must accept the path ("Path type not
    // supported"), its slot 5 reads the file into a vector ("File not found" unless flags bit 1), whose text goes to
    // slot 14.
    void RunFile(const char *path, uint32_t flags) override;
    // 13, 0xb04940 (pattern, flags): runs every file a wildcard path names: with flags bit 0 the source resolves the
    // pattern first (as slot 12). A directory scan of the pattern's drive and directory lists the files matching its
    // name and extension: the names (each run as directory + name), or with flags bit 2 the full paths of the
    // matches in that directory and the ones below it. Each runs through slot 12 (flags without bit 0); an error is
    // collected ("Errors parsing files!\n" then, per failing file, "\n" path "\n\t" and the error's text or
    // "\n\tUnknown exception") and the next file runs. Collected errors are thrown as one cError afterwards.
    void RunFiles(const char *pattern, uint32_t flags) override;
    // 14, 0xb046b0 (text, size (unused), file name): runs a text line by line ("\r", "\n", "\r\n" and "\n\r" end a
    // line; the text is written to: each break becomes a 0) through slot 15, with +0xe0 the line number and +0xc8 the
    // file name (restored after). An error from a line gets "file(line): error: " put before the parser's text
    // (+0x178; once: +0x198 set when it is rethrown) and is rethrown as a cError of that text, unless errors are
    // ignored (+0xe8): then the next line runs. After the text, the open block and meta block counts must be what
    // they were (cErrors otherwise; the file name is then not restored).
    void RunText(char *text, uint32_t size, const char *fileName) override;
    // 15, 0xb03fa0: runs one line. A line item moves from the free list (+0x1a4; one is made when it is empty) to the
    // front of the in-use list (+0x19c) for the run and back after it (also when the run throws). The text, without
    // its comments (AppendUncommented; as it is while a pending call is open), is skipped when empty or when the
    // innermost meta block (its slot 10, given the text and whether the current branch runs) declines it; otherwise
    // its variables are expanded (slot 29), it is parsed (skipping the name, the parser's case flag) and the command
    // named by the first word runs: found by FindCommand ("Unknown command" when missing); +0xe4 = the condition
    // depth plus the command's slot 8; its slot 4 with the arguments; when its slot 7 says so, the arguments' slot 15
    // (unused switches). Errors are caught: the blocks reset (slot 10) and a cError thrown naming the line (the
    // cError's text, or "unknown exception type" for other cIGZExceptionBase errors).
    void RunLine(const char *text) override;
    void PushOpenBlock(cIBlockCommand *block) override;                       // 16, 0xb068b0
    void PushMetaBlock(void *block) override;                       // 17, 0xb068f0
    void PopMetaBlock() override;                                   // 18, 0xaff880
    void RunExpandedText(const char *name, const char *text) override; // 19, 0xb06350: variable `name` = `text` expanded
    void PushNamespace(const char *name) override;                  // 20, 0xb05770
    void PopNamespace() override;                                   // 21, 0xb055b0
    void PurgeNamespace(const char *name) override;                 // 22, 0xb05640
    EvalFunctionTable *GetFunctions() override;                     // 23, 0xb02440
    void SetOutput(cIGZOStream *output) override;                   // 24, 0xb06250
    void SetHandler(void *handler) override;                        // 25, 0xb06310
    void SetSource(void *source) override;                          // 26, 0xb06140
    const char *FindVariable(const char *name) override;            // 27, 0xb07520: the value's text, or null
    const char *GetNamespacePath() override;                        // 28, 0xaff4d0
    void ExpandVariables(cIGZString *text, bool parenthesize) override; // 29, 0xb06fb0: $name and ${name} in a cIGZString
    bool EvalBool(const char *text) override;                       // 30, 0xb03f30
    float EvalFloat(const char *text) override;                     // 31, 0xb050c0
    int32_t EvalInt(const char *text) override;                     // 32, 0xb05120
    // 33: the image's slot is EvalInt's body (0xb05120): the same evaluation, whatever a derived class does to 32.
    uint32_t EvalUint(const char *text) override { return static_cast<uint32_t>(cBaseParser::EvalInt(text)); }
    // Slots 34..39 return `out` (the lighting script's commands copy the values from the returned pointer).
    float *EvalVector2(float *out, const char *text, uint32_t minimum) override; // 34, 0xb052e0
    float *EvalVector3(float *out, const char *text, uint32_t minimum) override; // 35, 0xb05370
    float *EvalVector4(float *out, const char *text, uint32_t minimum) override; // 36, 0xb05410
    float *EvalColorRGBA(float *out, const char *text) override;      // 37, 0xb05190
    float *EvalColorARGB(float *out, const char *text) override;      // 38, 0xb05200: slot 37, alpha moved first
    float *EvalColorRGB(float *out, const char *text) override;       // 39, 0xb05260
    uint32_t CommandCount() override;                               // 40, 0xb03e20
    void *CommandAt(uint32_t index) override;                       // 41, 0xaff2e0
    uint8_t IsInitialised() override;                               // 42, 0xb035b0
    uint8_t IsCaseSensitive() override;                             // 43, 0xb035a0
    const char *GetText() override;                                 // 44, 0xb035c0
    int32_t GetVersion() override { return mVersion; }             // 45 (the image's folded 0x9d6630)
    const char *GetFileName() override;                             // 46, 0xb04680
    uint32_t GetLine() override;                                    // 47, 0xb04670
    bool HasDefinition(const char *name) override;                  // 48, 0xaff4f0
    bool HasCommand(const char *name) override;                     // 49, 0xaff300
    void *GetSource() override;                                     // 50, 0xb068a0

    // 0xaff340: the command `name` (`length` characters) names: the open blocks' own commands first, innermost first,
    // then the parser's.
    cICommand *FindCommand(const char *name, uint32_t length);

    // 0xb02450 (__thiscall, ret 8): appends `text` without its comments to *out; true when *out is not empty after.
    // Outside a block comment (+0xf4 is the "#<" ... "#>" depth) the text is trimmed of blanks first. A '#' not
    // followed by '<' or '>' ends the text; "#<" opens a block comment (the text before it appended when outside one),
    // "#>" closes one ("'#>' without matching '#<'" when none is open), the text going on after it at depth 0.
    bool AppendUncommented(const char *text, std::string *out);

    // 0xb06920 (__thiscall, ret 4; gz/MacroDefinition.cpp): the parameters of the innermost pending call (create's
    // frame, mPendingCalls) substituted in `text`: "&name" becomes "(value)", "&{name}" the value itself, "&&" a single
    // '&'. A name starts with a letter or '_' and goes on with letters, digits and '_'. Errors: "missing parameter
    // name" ('&' or "&{" at the end), "bad parameter name", "missing '}'", "Unknown parameter: name". Nothing changes
    // without a pending call or a '&'.
    void ExpandParameters(std::string *text);

    // The parser from a face pointer the game's vtables hand over (the face's offset in a whole cBaseParser; the
    // game's thunks for derived parsers subtract the difference before they get here).
    static cBaseParser *FromParserFace(void *face)
    {
        return reinterpret_cast<cBaseParser *>(static_cast<char *>(face) - (8 + kParserOffset));
    }
    static cBaseParser *FromUnknownFace(void *face)
    {
        return reinterpret_cast<cBaseParser *>(static_cast<char *>(face) - (8 + kUnknownOffset));
    }

    uint32_t mRefCount = 0;              // +0x00c
    uint8_t mInitialised = 0;            // +0x010 set once the commands are registered (slot 0), cleared by slot 1
    cIGZOStream *mOutput = nullptr;      // +0x014 where the parser's messages go (counted; written as text)
    void *mHandler = nullptr;            // +0x018 (counted; slot 25)
    cIParserSource *mSource = NewSource(); // +0x01c a new cFileSource, with one reference
    EvalFunctionTable mFunctions;        // +0x020 the evaluator's built-in names
    uint8_t mCaseSensitive;              // +0x02c not written by the constructor; 0: command names are folded
    CommandTable mCommands;              // +0x030 the global commands
    NamePool mNames;                     // +0x050
    uint8_t mVersionRangeSet = 0;        // +0x05c
    int32_t mLowestVersion = -1;         // +0x060
    int32_t mHighestVersion = -1;        // +0x064
    void *mContextState = nullptr;       // +0x068 the state handed to commands (null: the parser's own cState at +4)
    DefinitionVector mDefinitions;       // +0x06c the macro definitions (held), sorted by name
    ParserNamespace mGlobalNamespace;    // +0x078
    std::string mFileName;               // +0x0c8
    uint32_t mLine = 0;                  // +0x0e0
    uint32_t mCommandDepth;              // +0x0e4 not written by the constructor: the running command's condition depth
                                         // plus its slot 8 (-1 between lines); the create command's LastSetLine
    uint8_t mIgnoreErrors = 0;           // +0x0e8 a failing line does not stop RunText
    uint8_t mTraceNamespaces = 0;        // +0x0e9 report entering / leaving namespaces
    uint8_t mTraceAssignments = 0;       // +0x0ea report variable assignments (debug option varAssignment)
    uint8_t mTraceVariables = 0;         // +0x0eb report variable lookups (slot 27)
    uint8_t mTraceConditionals = 0;      // +0x0ec debug option conditionals
    uint8_t mTraceDefinitions = 0;       // +0x0ed report macro definitions (debug option definitions)
    uint8_t mTraceInstantiations = 0;    // +0x0ee report macro calls (debug option instantiations)
    int32_t mVersion = -1;               // +0x0f0
    uint32_t mCommentDepth = 0;          // +0x0f4 the depth of "#<" ... "#>" block comments
    std::vector<void *> mMetaBlocks;     // +0x0f8 the meta command parse blocks (slots 17 and 18)
    std::vector<cIBlockCommand *> mOpenBlocks; // +0x104 the block commands open, innermost last
    std::vector<Condition> mConditions;  // +0x110 one entry {0, active} after the constructor
    PendingCallVector mPendingCalls;     // +0x11c the running definitions' frames (create), innermost last
    std::vector<uint32_t> mNamespaceLengths; // +0x128 the length of mNamespacePath before each namespace opened
    std::string mNamespacePath;          // +0x134
    std::vector<ParserNamespace *> mNamespaces; // +0x14c the open namespaces, innermost last
    uint32_t mDefinitionLevel = 0;       // +0x158 the level new macro definitions get (primary slots 2 and 3)
    DefinitionRef mCurrentDefinition;    // +0x15c the definition being recorded (define ... enddef)
    RefPtrVector mCommandList{};         // +0x160 the registered commands, in order
    RefPtrVector mMetaCommands{};        // +0x16c
    cRZString mText;                     // +0x178
    uint8_t mErrorPrefixed = 0;          // +0x198 the error text has its "file(line): error: " prefix already
    std::list<ListItem> mRunningLines;   // +0x19c the lines being run, innermost first (RunLine)
    std::list<ListItem> mSpareLines;     // +0x1a4 line items free for reuse
    // +0x1ac the vtordisp before cIGZUnknown, +0x1b0 cIGZUnknown, +0x1b4 the vtordisp before cIBaseParser, +0x1b8
    // cIBaseParser (its vbptr at +0x1bc).
};

static_assert(offsetof(cBaseParser, mRefCount) == 0xc && offsetof(cBaseParser, mOutput) == 0x14 &&
                  offsetof(cBaseParser, mCaseSensitive) == 0x2c && offsetof(cBaseParser, mVersionRangeSet) == 0x5c &&
                  offsetof(cBaseParser, mLowestVersion) == 0x60 && offsetof(cBaseParser, mCommandDepth) == 0xe4 &&
                  offsetof(cBaseParser, mIgnoreErrors) == 0xe8 && offsetof(cBaseParser, mTraceInstantiations) == 0xee &&
                  offsetof(cBaseParser, mCommentDepth) == 0xf4 && offsetof(cBaseParser, mErrorPrefixed) == 0x198,
              "cBaseParser layout (the small fields)");
static_assert(offsetof(cBaseParser, mSource) == 0x1c && offsetof(cBaseParser, mFunctions) == 0x20 &&
                  offsetof(cBaseParser, mCommands) == 0x30 && offsetof(cBaseParser, mNames) == 0x50 &&
                  offsetof(cBaseParser, mContextState) == 0x68 && offsetof(cBaseParser, mDefinitions) == 0x6c &&
                  offsetof(cBaseParser, mGlobalNamespace) == 0x78 && offsetof(cBaseParser, mFileName) == 0xc8 &&
                  offsetof(cBaseParser, mLine) == 0xe0 && offsetof(cBaseParser, mTraceNamespaces) == 0xe9 &&
                  offsetof(cBaseParser, mTraceConditionals) == 0xec && offsetof(cBaseParser, mVersion) == 0xf0 &&
                  offsetof(cBaseParser, mMetaBlocks) == 0xf8 && offsetof(cBaseParser, mOpenBlocks) == 0x104 &&
                  offsetof(cBaseParser, mConditions) == 0x110 && offsetof(cBaseParser, mPendingCalls) == 0x11c &&
                  offsetof(cBaseParser, mNamespaceLengths) == 0x128 && offsetof(cBaseParser, mNamespacePath) == 0x134 &&
                  offsetof(cBaseParser, mNamespaces) == 0x14c && offsetof(cBaseParser, mDefinitionLevel) == 0x158 &&
                  offsetof(cBaseParser, mCurrentDefinition) == 0x15c && offsetof(cBaseParser, mCommandList) == 0x160 &&
                  offsetof(cBaseParser, mMetaCommands) == 0x16c && offsetof(cBaseParser, mText) == 0x178 &&
                  offsetof(cBaseParser, mRunningLines) == 0x19c && offsetof(cBaseParser, mSpareLines) == 0x1a4,
              "cBaseParser layout");
static_assert(sizeof(cBaseParser) == 0x1c0, "cBaseParser size");
static_assert(sizeof(cBaseParser::ListItem) == 0x50 && offsetof(cBaseParser::ListItem, arguments) == 0x20, "ListItem layout");

// The entry points the game's vtables (and direct calls) reach: `this` in ecx is the slot's face, as the original's
// bodies receive it (__fastcall with the dummy edx = __thiscall). Each calls the class's own body (a qualified call: no
// virtual dispatch, as the image's direct calls).
struct cBaseParserAdapters {
    static bool __fastcall QueryInterface(void *gzUnknownFace, void *, uint32_t iid, void **out);
    static uint32_t __fastcall AddRef(void *gzUnknownFace, void *);
    static uint32_t __fastcall Release(void *gzUnknownFace, void *);
    static void __fastcall DropDefinitionsOfLevel(cBaseParser *self, void *, int32_t level);
    static bool __fastcall Shutdown(void *face, void *);
    static void __fastcall SetVersionRange(void *face, void *, int32_t lowest, int32_t highest);
    static void __fastcall SetContextState(void *face, void *, void *state);
    static void __fastcall RegisterCommand(void *face, void *, void *command);
    static bool __fastcall UnregisterCommand(void *face, void *, const char *name);
    static bool __fastcall UnregisterCommandObject(void *face, void *, void *command);
    static void __fastcall RegisterMetaCommand(void *face, void *, void *command);
    static void __fastcall RestartViaReset(void *face, void *);
    static void __fastcall Reset(void *face, void *);
    static void __fastcall ResetBlocks(void *face, void *);
    static void __fastcall PushOpenBlock(void *face, void *, cIBlockCommand *block);
    static void __fastcall PushMetaBlock(void *face, void *, void *block);
    static void __fastcall PopMetaBlock(void *face, void *);
    static void __fastcall RunExpandedText(void *face, void *, const char *name, const char *text);
    static void __fastcall PushNamespace(void *face, void *, const char *name);
    static void __fastcall PopNamespace(void *face, void *);
    static void __fastcall PurgeNamespace(void *face, void *, const char *name);
    static EvalFunctionTable *__fastcall GetFunctions(void *face, void *);
    static void __fastcall SetOutput(void *face, void *, cIGZOStream *output);
    static void __fastcall SetHandler(void *face, void *, void *handler);
    static void __fastcall SetSource(void *face, void *, void *source);
    static const char *__fastcall FindVariable(void *face, void *, const char *name);
    static const char *__fastcall GetNamespacePath(void *face, void *);
    static void __fastcall ExpandVariables(void *face, void *, void *text, bool parenthesize);
    static bool __fastcall EvalBool(void *face, void *, const char *text);
    static float __fastcall EvalFloat(void *face, void *, const char *text);
    static int32_t __fastcall EvalInt(void *face, void *, const char *text);
    static float *__fastcall EvalVector2(void *face, void *, float *out, const char *text, uint32_t minimum);
    static float *__fastcall EvalVector3(void *face, void *, float *out, const char *text, uint32_t minimum);
    static float *__fastcall EvalVector4(void *face, void *, float *out, const char *text, uint32_t minimum);
    static float *__fastcall EvalColorRGBA(void *face, void *, float *out, const char *text);
    static float *__fastcall EvalColorARGB(void *face, void *, float *out, const char *text);
    static float *__fastcall EvalColorRGB(void *face, void *, float *out, const char *text);
    static uint32_t __fastcall CommandCount(void *face, void *);
    static void *__fastcall CommandAt(void *face, void *, uint32_t index);
    static uint8_t __fastcall IsInitialised(void *face, void *);
    static uint8_t __fastcall IsCaseSensitive(void *face, void *);
    static const char *__fastcall GetText(void *face, void *);
    static const char *__fastcall GetFileName(void *face, void *);
    static uint32_t __fastcall GetLine(void *face, void *);
    static bool __fastcall HasDefinition(void *face, void *, const char *name);
    static bool __fastcall HasCommand(void *face, void *, const char *name);
    static void *__fastcall GetSource(void *face, void *);
    static void __fastcall RunLine(void *face, void *, const char *text);
    static bool __fastcall AppendUncommented(cBaseParser *self, void *, const char *text, std::string *out);
    static void __fastcall ExpandParameters(cBaseParser *self, void *, std::string *text);
    static void __fastcall RunText(void *face, void *, char *text, uint32_t size, const char *fileName);
    static void __fastcall RunFile(void *face, void *, const char *path, uint32_t flags);
    static void __fastcall RunFiles(void *face, void *, const char *pattern, uint32_t flags);
    static bool __fastcall Initialise(void *face, void *, uint8_t caseSensitive);
    static void __fastcall SetVariable(cBaseParser *self, void *, const char *name, const char *value);
    static VariableTable::InsertResult *__fastcall InsertVariable(VariableTable *table, void *, VariableTable::InsertResult *out,
                                                                 const KeyView *key);
    static void __fastcall InsertEvalFunction(EvalFunctionTable *functions, void *, const char *name, cEvalFunction *function);
    // Helpers the game calls __thiscall on objects that are not ours to give members to.
    static void __fastcall ResetNamePool(NamePool *pool, void *);
    static CommandNode **__fastcall EraseChildNode(CommandTable *table, void *, CommandNode **out, CommandNode *node);
    // 0xafce70: the child table's find-or-add, the same code as CommandTable::Insert (0xaf7560) but for its own
    // rehash 0xb07790, which is the same code as CommandTable::Rehash (0xaf7da0; only the registers differ).
    static InsertResult *__fastcall InsertChild(CommandTable *table, void *, InsertResult *out, const KeyView *key);
    static void __fastcall RehashChildren(CommandTable *table, void *, uint32_t n);
    // 0xafe000: the pending calls' vector destroyed (elements, then the storage; pointers null).
    static void __fastcall DestroyPendingCallVector(PendingCallVector *calls, void *);
    // 0xafe1b0, the destructor of the cBaseParser part (derived parsers' destructors call it), and 0xaff070, primary
    // slot 0: the destructor, then the object freed (0x1c0 bytes) when bit 0 of `flags` is set.
    static cBaseParser *__fastcall DeletingDestructor(cBaseParser *self, void *, uint32_t flags);
    // The image's folded bodies of primary slots 2 and 3 and face slots 11 and 45, for the derived parsers' own tables
    // that still name them (cBaseParserTables.cpp; not hooked: the image's bodies are shared with other classes).
    static void __fastcall SetDefinitionLevel(cBaseParser *self, void *, uint32_t value);
    static uint32_t __fastcall GetDefinitionLevel(cBaseParser *self, void *);
    static void __fastcall NoOp(void *face, void *);
    static int32_t __fastcall GetVersion(void *face, void *);
};

// The constructor's address for the hook table and for the derived parsers still built by hand: the compiler's
// constructor of a class with virtual bases takes the "most derived" flag on the stack (__thiscall, ret 4), as 0xafd800.
extern "C" const uint8_t AN_cBaseParser_Constructor;
// The destructor's address (0xafe1b0, the hook table): the body without the virtual bases (trivial interfaces).
extern "C" const uint8_t AN_cBaseParser_Destructor;
inline cBaseParser *ConstructBaseParser(void *memory, uint32_t mostDerived)
{
    using Ctor = cBaseParser *(__thiscall *)(void *, uint32_t);
    return reinterpret_cast<Ctor>(const_cast<uint8_t *>(&AN_cBaseParser_Constructor))(memory, mostDerived);
}

// 0xb09550 (__thiscall on the evaluator's function table, ret 8): puts (name, function) into the table at its sorted
// place: before the first entry whose name is not below it by strcmp (a full vector grows through 0x14a800). Only
// RegisterMetaCommand calls it.
void InsertEvalFunction(EvalFunctionTable *functions, const char *name, cEvalFunction *function);

// 0xafcc10 (__cdecl): std::move over held definitions: copy-assigns the DefinitionRefs [first, last) over the ones at
// `dest` and returns the end of what was written. In the original it is DefinitionVector's erase helper (the undefine
// command and primary slot 4 close the gap of removed definitions with it); ours get the same from
// std::vector::erase, so this entry only serves the hook at its RVA.
DefinitionRef *__cdecl MoveCountedPointers(DefinitionRef *first, DefinitionRef *last, DefinitionRef *dest);

} // namespace nGZCommandParser

// The virtual bases' pure tables, owned statics (game/owned.h): the image's in the hooked game, ours (the kOwnPure*
// above) in an image-free program. The hand-built derived parsers store them.
TS2_OWNED_STATIC(const OwnedVTable, d9b428);  // kIGZUnknownVTable
TS2_OWNED_STATIC(const OwnedVTable, db574c);  // kIBaseParserVTable
TS2_OWNED_STATIC(const OwnedVTable, db581c);  // kIBaseParserUnknownVTable
