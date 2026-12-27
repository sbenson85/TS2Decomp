#pragma once
// The command parser's macro definitions (lane NV): the definition object `define` records (cMacroDefinition), the
// parser's sorted vector of held definitions and its searches, and the parameter substitution `create` runs on each
// line. RVAs are 1.18.0.187.
//
// A script defines a macro with
//     define name "param1 param2 ..."
//         lines, where &param1 or &{param1} stands for the call's argument
//     enddef
// and runs it with `create name "arg1 arg2 ..."` (gz/CommandParser.cpp). While a definition records, cDefineCommand is
// the innermost meta block (face slot 17): every line goes to its HandleLine, which appends the line to the body until
// the line starting with "enddef" runs the enddef command (which files the definition, gz/CommandParser.cpp).
//
// cMacroDefinition is a real cRZRefCount subclass: our constructor makes every definition, so each carries our
// compiler's vtable (the game's 0xe7db0c has the same 5 slots: the deleting destructor, then cRZRefCount's Release,
// AddRef, RemoveRef and count; slots 1-4 are cRZRefCount's bodies, folded with other classes' in the image).
#include "gz/CommandParser.h"
#include "gz/cArguments.h"
#include "game/owned.h"
#include "rz/cRZRefCount.h"

#include <cstdint>
#include <string>
#include <vector>

class cIGZString;

namespace nGZCommandParser {

class cBaseParser;

// A recorded line of a definition: the line number it came from (the parser's +0xe0 then) and the condition depth
// create last ran it at (-1000 until it has run).
struct MacroLine {
    static constexpr int32_t kNotRun = -1000;
    int32_t number; // +0
    int32_t depth;  // +4
};
static_assert(sizeof(MacroLine) == 8, "MacroLine layout");

// nGZCommandParser::cBaseParser::cMacroDefinition (0x88 bytes, a cRZRefCount; a struct in the original).
class cMacroDefinition : public cRZRefCount {
public:
    static constexpr uint32_t kVTable = 0xe7db0c;
    static constexpr uint32_t kSize = 0x88;
    static const void *OwnVTable(); // our vtable (vt_pairs)

    // What define's inline constructor builds: count 0, empty strings, vectors and parameter list. The level and the
    // first line are not set (define sets them).
    cMacroDefinition() = default;
    // 0xafe6c0: the members in reverse order, then cRZRefCount's destructor; slot 0 (0xaff0d0) is its deleting form.
    ~cMacroDefinition() override;

    std::string mName;             // +0x08
    cArguments mParameters;        // +0x20 the parameter names (define parses them case-sensitively)
    std::vector<char> mBody;       // +0x50 the lines, each with its terminating zero
    std::vector<MacroLine> mLines; // +0x5c one per line of the body
    int32_t mLevel;                // +0x68 the parser's +0x158 when it was defined (face slot 4 drops a level's)
    std::string mFile;             // +0x6c the file it was defined in
    int32_t mFirstLine;            // +0x84 the line of the define command (0: not from a file)
};
static_assert(offsetof(cMacroDefinition, mName) == 0x08 && offsetof(cMacroDefinition, mParameters) == 0x20 &&
                  offsetof(cMacroDefinition, mBody) == 0x50 && offsetof(cMacroDefinition, mLines) == 0x5c &&
                  offsetof(cMacroDefinition, mLevel) == 0x68 && offsetof(cMacroDefinition, mFile) == 0x6c &&
                  offsetof(cMacroDefinition, mFirstLine) == 0x84 && sizeof(cMacroDefinition) == 0x88,
              "cMacroDefinition layout");

// A held definition (the original's cRZAutoRefCount<cMacroDefinition>): a copy takes a reference (slot 2), destruction
// and assignment release one (slot 1). Assignment does nothing for the same object or the same pointer.
class DefinitionRef {
public:
    DefinitionRef() = default;
    explicit DefinitionRef(cMacroDefinition *definition);
    DefinitionRef(const DefinitionRef &other);
    DefinitionRef &operator=(const DefinitionRef &other);
    ~DefinitionRef();

    // Holds `definition` instead (nothing changes when it is the one held): the new one referenced, then the old one
    // released.
    void Reset(cMacroDefinition *definition);

    cMacroDefinition *Get() const { return mDefinition; }
    cMacroDefinition *operator->() const { return mDefinition; }
    explicit operator bool() const { return mDefinition != nullptr; }
    const std::string &Name() const { return mDefinition->mName; }

private:
    cMacroDefinition *mDefinition = nullptr;
};
static_assert(sizeof(DefinitionRef) == 4, "a held pointer");

// The parser's definitions (+0x6c): a std::vector<DefinitionRef>, sorted by name (NameBefore's order).
struct DefinitionVector {
    std::vector<DefinitionRef> mVector;

    // 0xafd3c0 (__thiscall, ret 0xc): std::vector::emplace(where, const T &); the new element's position to *out.
    DefinitionRef **Insert(DefinitionRef **out, DefinitionRef *where, const DefinitionRef *value);
    // 0xafc950 (__thiscall, ret 8): the reallocating emplace (called when the vector is full); returns the new element.
    DefinitionRef *EmplaceReallocate(DefinitionRef *where, const DefinitionRef *value);
};
static_assert(sizeof(DefinitionVector) == 0xc, "a std::vector");

// 0x29a2e0 (__cdecl): the vector's uninitialized copy of held pointers (each copy takes a reference, slot 2); when a
// reference throws, the copies made so far are released. Returns the end of the copies. The fourth argument (the
// vector, as its allocator) is not used.
DefinitionRef *__cdecl CopyDefinitions(const DefinitionRef *first, const DefinitionRef *last, DefinitionRef *dest, void *allocator);

// The name-table order (length first, then the bytes from the last one, as signed chars): true when a sorts before b.
bool NameBefore(const char *aBegin, const char *aEnd, const char *bBegin, const char *bEnd);

// A definition name as the searches take it: its end, then its start (KeyRange's layout).
struct DefinitionKey {
    const char *end;
    const char *begin;

    // 0xafea90 (__thiscall, ret 8; the second argument is not used): true when the definition sorts before the key.
    bool DefinitionBefore(const DefinitionRef *entry, uint32_t unused) const;
    // 0xafeb10 (__thiscall, ret 8; the FIRST argument is not used): true when the key sorts before the definition.
    bool BeforeDefinition(uint32_t unused, const DefinitionRef *entry) const;
};
static_assert(sizeof(DefinitionKey) == 8, "KeyRange layout");

struct DefinitionRange {
    DefinitionRef *first;
    DefinitionRef *last;
};

// 0xafd790 (__cdecl): std::lower_bound of the key over [first, last). The original reads the word `keyWord` points to
// and hands it to the comparison, which ignores it.
DefinitionRef *__cdecl LowerBoundDefinition(DefinitionRef *first, DefinitionRef *last, const void *keyWord, const DefinitionKey *key);
// 0xafd520 (__cdecl, the key by value): std::equal_range of the key over [first, last) into *out; `keyWord` as above.
DefinitionRange *__cdecl EqualRangeDefinitions(DefinitionRange *out, DefinitionRef *first, DefinitionRef *last, const void *keyWord,
                                               DefinitionKey key);

// The RVA hooks' entries (__fastcall with the dummy edx = __thiscall): qualified calls, so objects carrying the game's
// vtable (none once our constructor makes every definition) reach our bodies.
struct cMacroDefinitionAdapters {
    static void __fastcall Destruct(cMacroDefinition *self);                                             // 0xafe6c0
    static cMacroDefinition *__fastcall DeletingDestructor(cMacroDefinition *self, void *, uint32_t flags); // 0xaff0d0
};

} // namespace nGZCommandParser

// The length of "enddef", 6 (game/owned.h; lane RU), which the image's static initialisers set and HandleLine compares
// the first word's length with.
TS2_OWNED_STATIC(uint32_t, 10749a0);

extern "C" const OwnedVTable ts2_cMacroDefinition_vftable;
inline const void *nGZCommandParser::cMacroDefinition::OwnVTable() { return &ts2_cMacroDefinition_vftable; }
