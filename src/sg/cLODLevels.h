#pragma once
// nGZSceneGraph's level-of-detail table (lane QS, scenegraph D3 part 3): which LOD level a model of a given on-screen size
// gets. RVAs are 1.18.0.187.
//
// cLODLevelsTable (0x1cc bytes) is a cBaseParser (src/gz/cBaseParser.h) with one command, "LOD <level> <size>", that
// collects {size, level} pairs. A real class since lane 261202a, shaped as cConfigParserState (src/sg/cConfigParserState.h);
// the compiler's layout and tables are the original's:
//   +0x000 the cBaseParser part (0..0x1ac; its vbptr at +8, the vbtable 0xe768ac {-8, 0x1b4, 0x1bc})
//   +0x1ac mLevels   std::vector<LODLevel> (our toolchain's; nothing else touches it)
//   +0x1b8 the cIGZUnknown face's vtordisp, +0x1bc its vtable (0xe767d0, 3 slots)
//   +0x1c0 the cIBaseParser face's vtordisp, +0x1c4 its vtable (0xe767e0, 51 slots), +0x1c8 its vbptr (0xe768b8 {-4, -0xc})
// The primary vtable is 0xe767b8 (cBaseParser's five slots, slot 0 the deleting destructor). The faces' slots are the
// compiler's vtordisp thunks: 11-byte `sub ecx, [ecx-4]; sub ecx, 0xc; jmp body` into cBaseParser's bodies, 8-byte
// `sub ecx, [ecx-4]; jmp body` into this class's overrides (Initialise, Shutdown, Reset). The thunks are not hook points:
// the constructor is hooked (src/hook/tables/cLODLevels.cpp), so every table carries our tables. Unlike
// cConfigParserState the original has no plain destructor of its own (the deleting destructor 0xab6c50 holds it inline),
// so only the constructor is hooked, and the class's one command keeps an owned vtable (an image-free build makes tables).
//
// cLODLevelsStore (0x1c bytes; COM class 0x2c674b2c, interface 0x2c674b25, made by the director's factory 0xab6f40)
// owns a table and the cFileParser that runs the LOD file through it, and answers LOD queries; it watches two settings
// ("useLODs", "lodOverride") as a cIGZMessageTarget2. Standalone shape (docs/standalone-shape.md): the factory is hooked
// to Create, so our vtables are on every store.
#include "gz/CommandParser.h"
#include "gz/cBaseParser.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nGZCommandParser {
class cIFileParser;
class cIArguments;
} // namespace nGZCommandParser

// The compiler's constructor under a C name (the hook of 0xab6b00; sg/cLODLevels.cpp).
extern "C" const uint8_t AN_cLODLevelsTable_Constructor;

namespace nGZSceneGraph {

// One row of the table: models whose size key is at most `size` get `level`.
struct LODLevel {
    int32_t size;  // +0 the sort key
    int32_t level; // +4 at most 30
};
static_assert(sizeof(LODLevel) == 8, "LODLevel layout");

class cLODLevelsTable : public nGZCommandParser::cBaseParser {
public:
    static constexpr uint32_t kSize = 0x1cc;
    static constexpr uint32_t kVTable = 0xe767b8;           // primary (slot 0 the deleting destructor)
    static constexpr uint32_t kUnknownVTable = 0xe767d0;    // the cIGZUnknown face
    static constexpr uint32_t kParserVTable = 0xe767e0;     // the cIBaseParser face
    static constexpr uint32_t kVbTable = 0xe768ac;          // {-8, 0x1b4, 0x1bc}
    static constexpr uint32_t kParserFaceVbTable = 0xe768b8; // {-4, -0xc}
    static constexpr int32_t kLevelLimit = 30;              // the LOD command's largest level

    // 0xab6b00 (ret 4, the most-derived flag): cBaseParser's constructor and an empty vector. (The original also stores the
    // virtual bases' own vtables when most derived, which the stores after cBaseParser's constructor overwrite before
    // anything reads them; ours does not.)
    cLODLevelsTable();
    // Inline in the deleting destructor 0xab6c50 (primary slot 0, 0x1cc bytes): the vector freed, then cBaseParser's.
    ~cLODLevelsTable() override = default;

    // 0xab6fa0 (__cdecl, the factory's entry): a new table's cIGZUnknown face (null when the allocation fails).
    static void *__cdecl Create();

    // ---- cIBaseParser (+0x1c4). ----
    bool Initialise(uint8_t caseSensitive) override; // 0, 0xab7210: the parser's (result ignored), then the LOD command
    bool Shutdown() override;                        // 1, 0xab7960: the parser's (result ignored), then the levels emptied
    void Reset() override;                           // 9, 0xab6d10: the parser's, then the levels emptied

    std::vector<LODLevel> mLevels; // +0x1ac
};
static_assert(offsetof(cLODLevelsTable, mLevels) == 0x1ac && sizeof(cLODLevelsTable) == cLODLevelsTable::kSize,
              "cLODLevelsTable layout");

// `LOD <level> <size>` (a cCommandT, 16 bytes, vtable 0xe76914; its other slots are cCommandT's shared bodies). Its state
// is the table (SetContextAdjusted takes 4 off the parser's cState at +4).
class cLODCommand : public nGZCommandParser::cCommandT {
public:
    static constexpr uint32_t kVTable = 0xe76914;
    static constexpr uint32_t kName = 0xe6f73c; // "LOD"

    cLODLevelsTable *State() const { return static_cast<cLODLevelsTable *>(mState); }
    // Slot 4, 0xab6e90 (ret 4): both words evaluated as integers (size first), the level capped at 30, the pair appended
    // to the table.
    void Execute(nGZCommandParser::cIArguments *args);
    // Slot 5, 0xab7320: the name, from the game's string data.
    const char *GetName() const;

    // Our copy of the vtable (sg/cLODLevelsTables.cpp; ts2_rva_e76914 in an image-free build): cCommandT's slots around
    // the two above.
    static const void *const kOwnVTable[10];
};
static_assert(sizeof(cLODCommand) == 0x10, "cLODCommand layout");

// cILODLevelsStore (interface 0x2c674b25; the game's vtable 0xe768c4 order).
class cILODLevelsStore : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x2c674b25;

    virtual cIGZMessageTarget2 *GetMessageTarget() = 0;  // 3 (folded 0x1c04e0: this + 4, null stays null)
    virtual cIGZMessageTarget2 *GetMessageTarget2() = 0; // 4 (the same body)
    virtual bool Init() = 0;                             // 5
    virtual bool Shutdown() = 0;                         // 6
    virtual void LoadFile(cIGZString *path) = 0;         // 7: runs the file into the table, sorted by size
    virtual void Update() = 0;                           // 8: reruns the files when the file parser is dirty
    virtual int32_t GetLevel(float width, float height) = 0; // 9: the level for a size (the larger, truncated)
    virtual bool IsEnabled() = 0;                        // 10: LODs on and the table not empty
    virtual int32_t GetOverride() = 0;                   // 11 (folded 0x149cf0: +0x10)
    virtual ~cILODLevelsStore() = default;               // 12: the deleting destructor
    virtual void Refresh() = 0;                          // 13: every scene node told the LOD settings changed
};

class cLODLevelsStore : public cILODLevelsStore, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kClassId = 0x2c674b2c;
    static constexpr uint32_t kUseLODsSetting = 0xcc6887ab;
    static constexpr uint32_t kOverrideSetting = 0x8c7df62a;

    // 0xab6f40 (__cdecl): a new store (uncounted; null when the allocation fails).
    static cILODLevelsStore *__cdecl Create();

    cLODLevelsStore() = default;     // 0xab6aa0
    ~cLODLevelsStore() override;     // 0xab6bc0 (the deleting destructor 0xab6c30)

    bool QueryInterface(uint32_t riid, void **out) override; // 0xab7460
    uint32_t AddRef() override;                              // folded 0x145260
    uint32_t Release() override;                             // folded 0x313300

    cIGZMessageTarget2 *GetMessageTarget() override;
    cIGZMessageTarget2 *GetMessageTarget2() override;
    bool Init() override;                          // 0xab7030
    bool Shutdown() override;                      // 0xab7810
    void LoadFile(cIGZString *path) override;      // 0xab7780
    void Update() override;                        // 0xab7340
    int32_t GetLevel(float width, float height) override; // 0xab72b0
    bool IsEnabled() override;                     // 0xab6ce0
    int32_t GetOverride() override;                // folded 0x149cf0
    void Refresh() override;                       // 0xab74a0

    bool DoMessage(void *message) override;        // 0xab6d60 (the cIGZMessageTarget2 face)

    uint32_t mRefCount = 0;                                // +0x08
    uint8_t mUseLODs = 1;                                  // +0x0c the setting's byte as it came (0 off)
    int32_t mOverride = -1;                                // +0x10
    nGZCommandParser::cIFileParser *mFileParser = nullptr; // +0x14 counted
    cLODLevelsTable *mTable = nullptr;                     // +0x18 counted (through its cIGZUnknown face)

private:
    void SortLevels();
};
static_assert(sizeof(cLODLevelsStore) == 0x1c, "cLODLevelsStore layout");

} // namespace nGZSceneGraph
