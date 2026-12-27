#pragma once
// The command parser's command bases as real C++ classes (lanes 261128e, 261202c), and the table a block keeps its
// commands in. Every command our code builds derives from one of them; the game's own command classes (not converted
// yet) build them in place through gz/CommandLayout.h. Namespace gzcmd: the hook-shaped layouts of the same names keep
// nGZCommandParser until the last of them goes. Nothing in the image reads RTTI. RVAs are 1.18.0.187.
//
// cCommand (12 bytes, the game's vtable 0xe7d72c): +0 the vtable (cICommand's slots 0-8, then the deleting destructor
// at slot 9), +4 the parser it runs in (SetContext stores it), +8 the reference count. cCommandT adds +0xc, the
// parser's state object.
//
// cBlockCommand (0x40 bytes, the game's vtable 0xe7d758): cIBlockCommand's slots 0-11 and the deleting destructor at
// slot 12. A block is not a cCommand: the two share no body below slot 1, and a block's slot 9 is EndBlock where a
// command's is its destructor. +4 the parser, +8 the count, +0xc the value its commands are given (SetContext's
// state), +0x10 its commands by name, +0x30 the pool their folded names are copied into, +0x3c the parser's case flag.
// cBlockCommandT adds +0x40, the parser's state object.
//
// The game's bodies: cCommand constructor 0xaf7820, destructor 0xaf7990, deleting destructor 0xaf7a00, QueryInterface
// 0xaf7c30, AddRef 0x145260 (folded), Release 0x1d0be0, SetContext 0x1d0b40 (folded), GetHelp 0x12e40, slot 7
// 0x147480, slot 8 0x6c6b0 (all folded); cCommandT SetContext 0x24c810 and its deleting destructor 0x247a60 (both
// folded); cBlockCommand constructor 0xaf7750, destructor 0xaf7970, deleting destructor 0xaf79c0, QueryInterface
// 0xaf7c00, Release 0x313300 (folded), SetContext 0xaf7bd0, EndBlock 0x140fe0 (folded), AddCommand 0xaf7cd0,
// FindCommand 0xaf7a90; cBlockCommandT SetContext 0x2c3c40 and its deleting destructor 0x2c2160 (folded). The hooked
// ones run the adapters below (src/hook/tables/CommandParser.cpp).
#include "gz/cICommand.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nGZCommandParser {

class cBaseParser;

// ---- the table of a block's commands -----------------------------------------------------------------------------------
//
// The block keeps the commands defined inside it in a hash table by name, with the names copied into a pool of 4 KB
// chunks. When the block is case insensitive, names are folded to upper case. The parser keeps its own commands in a
// table of the same kind.

// A command in the table: a node of a circular doubly linked list (0x14 bytes). `key` points at the name's characters
// (in the pool, or in the command itself when the block is case sensitive).
struct CommandNode {
    CommandNode *next;   // +0
    CommandNode *prev;   // +4
    const char *key;     // +8
    uint32_t keyLength;  // +0xc
    void *value;         // +0x10 the command (cICommand *): AddRef'd while it is in the table
};
static_assert(sizeof(CommandNode) == 0x14, "CommandNode layout");

struct KeyView {
    const char *ptr;
    uint32_t length;
};

struct FindResult {
    CommandNode *position; // where an insert goes (before this node), or the node after a match
    CommandNode *found;    // the matching node, or null
};

struct InsertResult {
    CommandNode *node;
    uint8_t inserted; // false when the key was already there
};

// The hash of a name: the sum of its bytes (as signed chars) in 32 bits, adding the carry back in.
uint32_t HashName(const char *name, uint32_t length);

// A hash table of commands, the layout of the standard library's hash table of the time (0x20 bytes): the list of
// nodes (a sentinel `head`), the bucket vector (two list pointers per bucket: the first and the last node of the
// bucket, both `head` when it is empty), and the sizes.
struct CommandTable {
    float maxLoad;                      // +0 (1.0)
    CommandNode *head;                  // +4 sentinel of the circular node list
    uint32_t size;                      // +8 number of nodes
    std::vector<CommandNode *> buckets; // +0xc
    uint32_t mask;                      // +0x18 bucketCount - 1
    uint32_t bucketCount;               // +0x1c a power of two

    // The empty table, as the original's constructors build it inline (0xaf7750, 0xafdc40): the sentinel linked to
    // itself, 8 buckets (16 list ends, every one the sentinel, in a block of exactly 16 words), load 1.0.
    CommandTable();
    // 0xaf7870: frees the bucket storage, then releases every command and frees the nodes and the sentinel.
    ~CommandTable();
    CommandTable(const CommandTable &) = delete;
    CommandTable &operator=(const CommandTable &) = delete;
    // Releases every command and frees the nodes, leaving the table empty (the sentinel and buckets kept).
    void Clear();

    // 0xaf7420 (__thiscall, ret 0xc): looks for `key` (whose hash is `hash`) in its bucket. Returns `out` (game
    // callers read eax, e.g. 0xaf76d5).
    FindResult *Find(FindResult *out, const KeyView *key, uint32_t hash) const;
    // 0xaf7560 (__thiscall, ret 8): finds the key or adds a node for it (the value null), growing the table first when
    // the load would pass maxLoad. Returns `out`.
    InsertResult *Insert(InsertResult *out, const KeyView *key);
    // 0xaf7da0 (__thiscall, ret 4): rebuilds the buckets for at least n of them (a power of two), regrouping nodes with
    // equal keys.
    void Rehash(uint32_t n);
    // 0xaf74e0 (__cdecl, two arguments, the first not used): releases the command of every node after the sentinel
    // `head`, and frees the nodes.
    static void __cdecl ClearNodes(void *unused, CommandNode *head);
};
static_assert(sizeof(CommandTable) == 0x20, "CommandTable layout");

// The pool the names are copied into: a circular list of chunk records (0xc bytes: next, prev, the chunk's 4 KB block),
// the number of chunks, and how much of the last block is used. A new pool starts with `used` at 0x1000, so that the
// first copy takes a block.
struct NamePool {
    struct Chunk {
        Chunk *next;
        Chunk *prev;
        uint8_t *block;
    };
    Chunk *head;    // +0 sentinel
    uint32_t count; // +4
    uint32_t used;  // +8

    NamePool();  // 0xaf66b0: the sentinel linked to itself, no chunk
    ~NamePool(); // 0xaf6770: Clear(), then the sentinel freed
    NamePool(const NamePool &) = delete;
    NamePool &operator=(const NamePool &) = delete;
    // 0xaf6960: frees every chunk, last first, and sets `used` to 0x1000 (the next name takes a new block).
    void Clear();
    // 0xaf69b0 (__thiscall, ret 8): copies key into the pool and gives the copy in *out. A key longer than 0x1000 bytes
    // gets a block of its own length (ORIGINAL-BUG: the original's overruns its 4 KB block). An empty key (as the first
    // one) gives a pointer made from an uninitialised word: names are not empty.
    KeyView *Store(KeyView *out, const KeyView *key);
};
static_assert(sizeof(NamePool) == 0xc, "NamePool layout");

// 0xaf6be0 (__cdecl): clears bit 5 of every character of the name (folds a-z to A-Z).
void __cdecl FoldName(KeyView *key);

// The bucket vector filled as the original (a vector helper, 0x15fdc0) does it: when it already has n elements or more
// they are all set to `value` and its size does not change; otherwise a block of exactly n elements replaces it.
void FillBuckets(std::vector<CommandNode *> &buckets, size_t n, CommandNode *value);

// The lookup the blocks and the parser share: the key (folded to upper case first when `fold`) is searched in the table;
// a hit gives its command, which is AddRef'd and released again (a smart pointer's pair of calls), a miss null. A folding
// lookup of 0x80 bytes or more finds nothing.
cICommand *LookupCommand(CommandTable &table, const char *name, uint32_t length, bool fold);

} // namespace nGZCommandParser

namespace gzcmd {

using nGZCommandParser::cBaseParser;
using nGZCommandParser::cIArguments;
using nGZCommandParser::cIBaseParser;
using nGZCommandParser::cIBlockCommand;
using nGZCommandParser::cICommand;

class cCommand : public cICommand {
public:
    cCommand(); // 0xaf7820
    cCommand(const cCommand &) = delete;
    cCommand &operator=(const cCommand &) = delete;

    bool QueryInterface(uint32_t iid, void **out) override;        // 0: 0xaf7c30
    uint32_t AddRef() override;                                     // 1: 0x145260
    uint32_t Release() override;                                    // 2: 0x1d0be0, the last reference deletes through slot 9
    void SetContext(cIBaseParser *parser, void *state) override;    // 3: 0x1d0b40, the parser kept
    const char *GetHelp(uint32_t index) override;                   // 6: 0x12e40, none
    bool ChecksSwitches() override;                                 // 7: 0x147480
    uint32_t GetLevelOffset() override;                             // 8: 0x6c6b0
    virtual ~cCommand();                                            // 9: 0xaf7a00 (the body 0xaf7990)

    cIBaseParser *mParser = nullptr; // +4
    uint32_t mRefCount = 0;          // +8
};
static_assert(sizeof(cCommand) == 0xc, "cCommand layout");

// cCommandT<State>: the parser's state kept. SetContext gets the state's cState (4 bytes into the parser); the
// parsers the game's commands run in all derive from cBaseParser.
class cCommandT : public cCommand {
public:
    void SetContext(cIBaseParser *parser, void *state) override; // 3: 0x24c810
    ~cCommandT() override = default;                             // 9: 0x247a60

    cBaseParser *mState = nullptr; // +0xc
};
static_assert(sizeof(cCommandT) == 0x10, "cCommandT layout");

class cBlockCommand : public cIBlockCommand {
public:
    cBlockCommand(); // 0xaf7750
    cBlockCommand(const cBlockCommand &) = delete;
    cBlockCommand &operator=(const cBlockCommand &) = delete;

    bool QueryInterface(uint32_t iid, void **out) override; // 0: 0xaf7c00 (the block's id too)
    uint32_t AddRef() override;                              // 1: 0x145260
    uint32_t Release() override;                             // 2: 0x313300, the last reference deletes through slot 12
    // 3: 0xaf7bd0: the value and the parser kept, and the parser's case flag.
    void SetContext(cIBaseParser *parser, void *state) override;
    const char *GetHelp(uint32_t index) override; // 6: 0x12e40
    bool ChecksSwitches() override;               // 7: 0x147480
    uint32_t GetLevelOffset() override;           // 8: 0x6c6b0
    void EndBlock() override;                     // 9: 0x140fe0, nothing
    // 10: 0xaf7cd0: the command filed under its name (a copy folded to upper case when the block is not case
    // sensitive), counted (the one it replaces released), and given this block's parser and value.
    void AddCommand(cICommand *command) override;
    // 11: 0xaf7a90: the command called `name`, or null (a case-insensitive block finds no name of 0x80 bytes or more).
    cICommand *FindCommand(const char *name, uint32_t length) override;
    virtual ~cBlockCommand(); // 12: 0xaf79c0 (the body 0xaf7970: the pool, then the table)

    cIBaseParser *mParser = nullptr; // +4
    uint32_t mRefCount = 0;          // +8
    void *mValue = nullptr;          // +0xc
    nGZCommandParser::CommandTable mCommands; // +0x10
    nGZCommandParser::NamePool mNames;        // +0x30
    uint8_t mCaseSensitive;            // +0x3c the parser's case flag: SetContext sets it (the constructor leaves it)
};
static_assert(sizeof(cBlockCommand) == 0x40, "cBlockCommand layout");

// cBlockCommandT<State>.
class cBlockCommandT : public cBlockCommand {
public:
    void SetContext(cIBaseParser *parser, void *state) override; // 3: 0x2c3c40
    ~cBlockCommandT() override = default;                        // 12: 0x2c2160

    cBaseParser *mState = nullptr; // +0x40
};
static_assert(sizeof(cBlockCommandT) == 0x44, "cBlockCommandT layout");

// cMetaCommand (8 bytes, the game's vtable 0xe7d790): cIMetaCommand's slots 0-10 and the deleting destructor at slot
// 11. +4 the reference count; the parser is not kept. Constructor 0xaf7860, destructor 0xaf79b0, QueryInterface
// 0xaf7ca0, AddRef 0x148fb0 (folded), Release 0x153f70 (folded), SetContext 0x1b9a50 (folded, nothing), GetHelp
// 0x12e40, slot 7 0x147480, slot 8 0x6c6b0, the deleting destructor 0xaf7a60. Execute, GetName, Open and HandleLine
// are the command's own (pure in the game's base).
class cMetaCommand : public nGZCommandParser::cIMetaCommand {
public:
    cMetaCommand(); // 0xaf7860
    cMetaCommand(const cMetaCommand &) = delete;
    cMetaCommand &operator=(const cMetaCommand &) = delete;

    bool QueryInterface(uint32_t iid, void **out) override;     // 0: 0xaf7ca0 (the meta id too)
    uint32_t AddRef() override;                                  // 1: 0x148fb0
    uint32_t Release() override;                                 // 2: 0x153f70, the last reference deletes through slot 11
    void SetContext(cIBaseParser *parser, void *state) override; // 3: 0x1b9a50, nothing kept
    const char *GetHelp(uint32_t index) override;                // 6: 0x12e40
    bool ChecksSwitches() override;                              // 7: 0x147480
    uint32_t GetLevelOffset() override;                          // 8: 0x6c6b0
    virtual ~cMetaCommand();                                     // 11: 0xaf7a60 (the body 0xaf79b0)

    uint32_t mRefCount = 0; // +4
};
static_assert(sizeof(cMetaCommand) == 8, "cMetaCommand layout");

// cMetaCommandT<State>: the parser's state kept (vtables like 0xe7b2f0, the shader source command's).
class cMetaCommandT : public cMetaCommand {
public:
    void SetContext(cIBaseParser *parser, void *state) override; // 3: 0x24c860
    ~cMetaCommandT() override = default;                         // 11: the deleting destructor (0xacfdc0 for shaderSource)

    cBaseParser *mState = nullptr; // +8
};
static_assert(sizeof(cMetaCommandT) == 0xc, "cMetaCommandT layout");

// The hook rows' entry points (__thiscall bodies as __fastcall with the unused edx): each runs our member on the object
// it is given, the game's or a hand-built subclass's (the qualified call keeps the object's own table for the slots the
// body calls: AddRef, and the deleting destructor of the last Release).
struct cCommandAdapters {
    static cCommand *__fastcall DeletingDestructor(cCommand *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(cCommand *self, void *, uint32_t iid, void **out);
    static uint32_t __fastcall Release(cCommand *self, void *);
};

struct cBlockCommandAdapters {
    static cBlockCommand *__fastcall DeletingDestructor(cBlockCommand *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(cBlockCommand *self, void *, uint32_t iid, void **out);
    static void __fastcall SetContext(cBlockCommand *self, void *, cIBaseParser *parser, void *state);
    static void __fastcall AddCommand(cBlockCommand *self, void *, cICommand *command);
    static cICommand *__fastcall FindCommand(cBlockCommand *self, void *, const char *name, uint32_t length);
};

struct cMetaCommandAdapters {
    static cMetaCommand *__fastcall DeletingDestructor(cMetaCommand *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(cMetaCommand *self, void *, uint32_t iid, void **out);
};

} // namespace gzcmd

// Our vtables and the constructors / destructors under C names (CommandBase.cpp, /alternatename): the hook rows and the
// interim layouts (gz/CommandLayout.h) call them directly.
struct OwnedVTable;
extern "C" const OwnedVTable ts2_gzcmd_cCommand_vftable;       // ??_7cCommand@gzcmd@@6B@
extern "C" const OwnedVTable ts2_gzcmd_cBlockCommand_vftable;  // ??_7cBlockCommand@gzcmd@@6B@
extern "C" const OwnedVTable ts2_gzcmd_cMetaCommand_vftable;   // ??_7cMetaCommand@gzcmd@@6B@
extern "C" const uint8_t gzcmd_cCommand_Constructor;           // ??0cCommand@gzcmd@@QAE@XZ (0xaf7820)
extern "C" const uint8_t gzcmd_cCommand_Destructor;            // ??1cCommand@gzcmd@@UAE@XZ (0xaf7990)
extern "C" const uint8_t gzcmd_cBlockCommand_Constructor;      // ??0cBlockCommand@gzcmd@@QAE@XZ (0xaf7750)
extern "C" const uint8_t gzcmd_cBlockCommand_Destructor;       // ??1cBlockCommand@gzcmd@@UAE@XZ (0xaf7970)
extern "C" const uint8_t gzcmd_cMetaCommand_Constructor;       // ??0cMetaCommand@gzcmd@@QAE@XZ (0xaf7860)
extern "C" const uint8_t gzcmd_cMetaCommand_Destructor;        // ??1cMetaCommand@gzcmd@@UAE@XZ (0xaf79b0)
extern "C" const uint8_t cp_NamePool_Constructor;              // ??0NamePool@nGZCommandParser@@QAE@XZ (0xaf66b0)
extern "C" const uint8_t cp_NamePool_Destructor;               // ??1NamePool@nGZCommandParser@@QAE@XZ (0xaf6770)
extern "C" const uint8_t cp_CommandTable_Destructor;           // ??1CommandTable@nGZCommandParser@@QAE@XZ (0xaf7870)
