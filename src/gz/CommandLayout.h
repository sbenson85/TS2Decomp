#pragma once
// INTERIM: the command bases as plain layouts (no virtual functions), for the game's command families our code still
// builds in place with Construct() and a stored table: the effect, lighting, particle, light-attribute, config, LOD,
// light-rig and camera, lighting state, camera state and lot-imposter commands (gz/EffectCommands.h and the others that
// include this). Each command layout has the
// field layout of its real base in gz/CommandBase.h (gzcmd), and each member runs the real base's body on it (a
// qualified call, so the object's own table is kept for the slots the body calls). Construct runs the real constructor
// (which stores our compiler's table; the family's Construct then stores its own). This header goes when the last of those families is a real class on the gzcmd bases. RVAs are 1.18.0.187.
#include "gz/CommandBase.h"

#include <cstddef>
#include <cstdint>

namespace nGZCommandParser {

// cCommand (12 bytes, the game's table 0xe7d72c).
class cCommand {
public:
    static constexpr uint32_t kVTable = 0xe7d72c;

    cCommand *Construct();                         // 0xaf7820
    void Destruct();                               // 0xaf7990
    cCommand *DeletingDestructor(uint32_t flags);  // slot 9, 0xaf7a00 (12 bytes freed)

    bool QueryInterface(uint32_t iid, void **out); // slot 0, 0xaf7c30
    uint32_t AddRef();                             // slot 1, 0x145260
    uint32_t Release();                            // slot 2, 0x1d0be0: the last reference deletes through slot 9
    void SetContext(void *parser, void *state);    // slot 3, 0x1d0b40: the parser kept
    uint32_t GetHelpDefault(uint32_t index);       // slot 6, 0x12e40: 0
    bool ReturnsFalse();                           // slot 7, 0x147480
    uint32_t ReturnsZero();                        // slot 8, 0x6c6b0

    gzcmd::cCommand *Command() { return reinterpret_cast<gzcmd::cCommand *>(this); }

    const void *mVTable; // +0
    void *mParser;       // +4 cIBaseParser *
    int32_t mRefCount;   // +8
};

// cCommandT<State> (16 bytes): the state's parser kept. The families' states are parsers: their cState is 4 bytes in.
class cCommandT : public cCommand {
public:
    void SetContextAdjusted(void *parser, void *state); // slot 3, 0x24c810
    cCommandT *DeletingDestructor(uint32_t flags); // slot 9, 0x247a60 (16 bytes freed)

    void *mState; // +0xc
};

// cMetaCommand (8 bytes, the game's table 0xe7d790).
class cMetaCommand {
public:
    static constexpr uint32_t kVTable = 0xe7d790;

    cMetaCommand *Construct();                        // 0xaf7860
    void Destruct();                                  // 0xaf79b0
    cMetaCommand *DeletingDestructor(uint32_t flags); // slot 11, 0xaf7a60 (8 bytes freed)

    bool QueryInterface(uint32_t iid, void **out); // slot 0, 0xaf7ca0
    uint32_t AddRef();                             // slot 1, 0x148fb0
    uint32_t Release();                            // slot 2, 0x153f70: the last reference deletes through slot 11
    void SetContext(void *parser, void *state);    // slot 3, 0x1b9a50: nothing

    gzcmd::cMetaCommand *Command() { return reinterpret_cast<gzcmd::cMetaCommand *>(this); }

    const void *mVTable; // +0
    int32_t mRefCount;   // +4
};

// cMetaCommandT<State> (12 bytes).
class cMetaCommandT : public cMetaCommand {
public:
    void SetContextAdjusted(void *parser, void *state); // slot 3, 0x24c860
    cMetaCommandT *DeletingDestructor(uint32_t flags);  // slot 11, 0xacfdc0 (12 bytes freed)

    void *mState; // +8
};

// cBlockCommand (0x40 bytes, the game's table 0xe7d758).
class cBlockCommandBase {
public:
    static constexpr uint32_t kVTable = 0xe7d758;

    cBlockCommandBase *Construct();                         // 0xaf7750
    bool QueryInterface(uint32_t iid, void **out);          // slot 0, 0xaf7c00
    uint32_t AddRef();                                      // slot 1, 0x145260
    uint32_t Release();                                     // slot 2, 0x313300: the last reference deletes through slot 12
    void SetContext(void *parser, void *state);             // slot 3, 0xaf7bd0
    void EndBlock();                                        // slot 9, 0x140fe0: nothing
    void AddCommand(void *command);                         // slot 10, 0xaf7cd0
    void *FindCommand(const char *name, uint32_t length);   // slot 11, 0xaf7a90
    void Destruct();                                        // 0xaf7970
    cBlockCommandBase *DeletingDestructor(uint32_t flags);  // slot 12, 0xaf79c0 (0x40 bytes freed)

    gzcmd::cBlockCommand *Command() { return reinterpret_cast<gzcmd::cBlockCommand *>(this); }

    const void *mVTable;    // +0
    void *mParser;          // +4
    int32_t mRefCount;      // +8
    void *mValue;           // +0xc
    CommandTable mCommands; // +0x10
    NamePool mNames;        // +0x30
    uint8_t mFlag;          // +0x3c the parser's case flag
    uint8_t mPad[3];
};

// cBlockCommandT<State> (0x44 bytes).
class cBlockCommandT : public cBlockCommandBase {
public:
    void SetContextAdjusted(void *parser, void *state); // slot 3, 0x2c3c40
    cBlockCommandT *DeletingDestructor(uint32_t flags); // slot 12, 0x2c2160 (0x44 bytes freed)

    void *mState; // +0x40
};

static_assert(sizeof(cCommand) == sizeof(gzcmd::cCommand) && offsetof(cCommand, mParser) == offsetof(gzcmd::cCommand, mParser)
                  && offsetof(cCommand, mRefCount) == offsetof(gzcmd::cCommand, mRefCount),
              "cCommand layout");
static_assert(sizeof(cCommandT) == sizeof(gzcmd::cCommandT) && offsetof(cCommandT, mState) == offsetof(gzcmd::cCommandT, mState),
              "cCommandT layout");
static_assert(sizeof(cMetaCommand) == sizeof(gzcmd::cMetaCommand)
                  && offsetof(cMetaCommand, mRefCount) == offsetof(gzcmd::cMetaCommand, mRefCount),
              "cMetaCommand layout");
static_assert(sizeof(cMetaCommandT) == sizeof(gzcmd::cMetaCommandT)
                  && offsetof(cMetaCommandT, mState) == offsetof(gzcmd::cMetaCommandT, mState),
              "cMetaCommandT layout");
static_assert(sizeof(cBlockCommandBase) == sizeof(gzcmd::cBlockCommand)
                  && offsetof(cBlockCommandBase, mParser) == offsetof(gzcmd::cBlockCommand, mParser)
                  && offsetof(cBlockCommandBase, mRefCount) == offsetof(gzcmd::cBlockCommand, mRefCount)
                  && offsetof(cBlockCommandBase, mValue) == offsetof(gzcmd::cBlockCommand, mValue)
                  && offsetof(cBlockCommandBase, mCommands) == offsetof(gzcmd::cBlockCommand, mCommands)
                  && offsetof(cBlockCommandBase, mNames) == offsetof(gzcmd::cBlockCommand, mNames)
                  && offsetof(cBlockCommandBase, mFlag) == offsetof(gzcmd::cBlockCommand, mCaseSensitive),
              "cBlockCommand layout");
static_assert(sizeof(cBlockCommandT) == sizeof(gzcmd::cBlockCommandT)
                  && offsetof(cBlockCommandT, mState) == offsetof(gzcmd::cBlockCommandT, mState),
              "cBlockCommandT layout");

} // namespace nGZCommandParser
