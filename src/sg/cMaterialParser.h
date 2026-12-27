#pragma once
// nGZSceneGraph::cMaterialParser (lanes RH, RM, 261202a; scenegraph M1b): the parser that reads the game's material
// definition text (the "MaterialDefinition", "Material", "DefaultState", "ShaderProgram" blocks and the device-capability
// functions). RVAs are 1.18.0.187.
//
// A real class since lane 261202a, shaped as cConfigParserState (src/sg/cConfigParserState.h): a cBaseParser
// (src/gz/cBaseParser.h) that also implements cIMaterialParser, a pure interface on a virtual cIBaseParser. The compiler
// puts the virtual faces after the members, each after its vtordisp word; the layout and tables are the original's:
//   +0x000 the cBaseParser part (0..0x1ac; its vbptr at +8 is this class's own, 0xe79f4c {-8, 0x2e0, 0x2e8, 0x2f4})
//   +0x1ac .. +0x2e4 the members (below)
//   +0x2e4 the cIGZUnknown face's vtordisp, +0x2e8 its vtable (0xe79e48, 3 slots)
//   +0x2ec the cIBaseParser face's vtordisp, +0x2f0 its vtable (0xe79e58, 51 slots)
//   +0x2f4 its vbptr (0xe79f5c {-4, -0xc}), +0x2f8 the cIMaterialParser face's vtordisp, +0x2fc its vtable (0xe79f28,
//   9 slots), +0x300 that face's vbptr (0xe79f64 {-4, -0x18, -0x10})
// The primary vtable 0xe79e30 is cBaseParser's five slots (the deleting destructor first). Where this differs from
// cConfigParserState: the third face (cIMaterialParser) and so a third vtordisp. The faces' slots in the game are the
// compiler's vtordisp thunks: `sub ecx, [ecx-4]; sub ecx, 0x138; jmp body` into cBaseParser's bodies and `sub ecx,
// [ecx-4]; jmp body` into this class's own. They are not hook points: the constructor and destructor are hooked
// (src/hook/tables/cMaterialParser.cpp) and cSceneGraphSystem (ours) is the only maker, so every live parser carries our
// tables; the image's bodies are trapped.
//
// Not yet real: the expression functions (sg/MaterialParserFunctions.h) reach the members through bytes.
#include "gz/MaterialCommands.h" // UnknownRef, OutputVertexElement
#include "gz/cBaseParser.h"
#include "gz/cIBaseParser.h"
#include "rz/StaticGetters2.h" // ServiceCell
#include "sg/cShader.h"         // ShaderKey

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

// C4250: cBaseParser's overrides of cIBaseParser's slots reach the cIMaterialParser face "via dominance", which is the intent.
#pragma warning(disable : 4250)

// The compiler's constructor and destructor under C names (the hooks of 0xacec90 and 0xacf040; a member pointer of a
// class with virtual bases carries no plain address).
extern "C" const uint8_t AN_cMaterialParser_Constructor, AN_cMaterialParser_Destructor;

namespace nGZSceneGraph {

struct ShaderBufferTable;

// A service cell that closes itself (ServiceCell::Close, 0xaeb760) when it goes: the element type of the parser's
// containers. Ordered by the handle, unsigned.
struct OwnedCell {
    ServiceCell cell;
    OwnedCell() { cell.mValue = 0xffffffffu; }
    explicit OwnedCell(uint32_t handle) { cell.mValue = handle; }
    OwnedCell(const OwnedCell &other);            // 0xaeb6f0: the same handle, counted again
    OwnedCell &operator=(const OwnedCell &other); // ServiceCell::Assign: the new handle counted, the old one dropped
    ~OwnedCell() { cell.Close(); }
};
static_assert(sizeof(OwnedCell) == 4, "OwnedCell layout");

// The maps' order: the handle, unsigned. Transparent, so a lookup by handle makes no cell (a cell closes when it goes).
struct CellLess {
    using is_transparent = void;
    bool operator()(const OwnedCell &a, const OwnedCell &b) const { return a.cell.mValue < b.cell.mValue; }
    bool operator()(const OwnedCell &a, uint32_t b) const { return a.cell.mValue < b; }
    bool operator()(uint32_t a, const OwnedCell &b) const { return a < b.cell.mValue; }
};

struct CellPair {
    OwnedCell first, second;
};
static_assert(sizeof(CellPair) == 8, "CellPair layout");

// The elements of the light list at +0x1ec: 0x34 bytes (slot 4 counts them so); their fields are not known yet.
struct Record34 {
    uint32_t words[13];
};
static_assert(sizeof(Record34) == 0x34, "Record34 layout");

// What material slot 4 fills in (0x18 bytes; the last three bytes are left as they were).
struct MaterialDefinitionInfo {
    void *definition;          // +0x00 the attributes object (not counted)
    uint32_t count1e0;         // +0x04 the viewer render types
    const uint32_t *list1e0;   // +0x08 null when empty
    uint32_t count1ec;         // +0x0c the lights
    const Record34 *list1ec;   // +0x10 null when empty
    uint8_t deformations;      // +0x14 the deformations flag
};
static_assert(sizeof(MaterialDefinitionInfo) == 0x18, "MaterialDefinitionInfo layout");

class cIMaterialDefinition; // sg/cMaterialDefinition.h (which needs OwnedCell from here)

// The material parser's own interface (its table in the parser is 0xe79f28; its own pure table 0xe79d10). The scene
// graph system hands it out for kIID.
class cIMaterialParser : public virtual nGZCommandParser::cIBaseParser {
public:
    static constexpr uint32_t kIID = 0x4959875c;

    // The cell lists: the sorted vectors of (name, value) cells, the list of group `group` (a name; the group 0 is the
    // unnamed list), the other groups in a map (a missing group is made).
    virtual void SetPair(const char *group, const char *name, const char *value) = 0; // 0: the value of `name` set or added
    virtual void RemovePair(const char *group, const char *name) = 0;              // 1: `name` removed (0: the list emptied)
    virtual void SetAlias(const char *from, const char *to) = 0;                   // 2: the alias of material `from` set to `to`
    virtual void EraseCell(const char *name) = 0;                             // 3: the alias of the named material removed
    // 4: the definition's script run in the materialDefinition block and what it built handed back (`out`, returned).
    virtual MaterialDefinitionInfo *ParseDefinition(MaterialDefinitionInfo *out, cIMaterialDefinition *definition) = 0;
    virtual void ResetState() = 0; // 5: the open block cleared, the attributes dropped, the two lists emptied
    // 6: the material's shader for a render shader context (0 built, counted in `*out`; 1 failed validation; 2 no
    // text; 3 nothing built).
    virtual uint32_t BuildShader(void **out, cIMaterialDefinition *definition, const ShaderBufferTable *context, const ShaderKey *data) = 0;
    // 7: the error visualisation shader for `reason` (1..4), counted in `*out`.
    virtual void BuildErrorShader(void **out, cIMaterialDefinition *definition, const ShaderBufferTable *context, const ShaderKey *data,
                                  int32_t reason) = 0;
    virtual bool IsStateOne() = 0; // 8: the materialDefinition block is open
};

class cMaterialParser : public nGZCommandParser::cBaseParser, public virtual cIMaterialParser {
public:
    static constexpr uint32_t kSize = 0x304;
    static constexpr uint32_t kVTable = 0xe79e30;            // primary (slot 0 the deleting destructor)
    static constexpr uint32_t kUnknownVTable = 0xe79e48;     // the cIGZUnknown face
    static constexpr uint32_t kParserVTable = 0xe79e58;      // the cIBaseParser face
    static constexpr uint32_t kMaterialVTable = 0xe79f28;    // the cIMaterialParser face
    static constexpr uint32_t kVbTable = 0xe79f4c;           // {-8, 0x2e0, 0x2e8, 0x2f4}
    static constexpr uint32_t kFace2VbTable = 0xe79f5c;      // {-4, -0xc}
    static constexpr uint32_t kMaterialFaceVbTable = 0xe79f64; // {-4, -0x18, -0x10}
    // cIMaterialParser's own tables (what its constructor stores when this is the most derived class).
    static constexpr uint32_t kMaterialBaseVTable = 0xe79d10;        // at +0x2fc
    static constexpr uint32_t kMaterialBaseUnknownVTable = 0xe79d38; // its view of the cIGZUnknown (at +0x2e8)
    static constexpr uint32_t kMaterialBaseParserVTable = 0xe79d48;  // its view of the cIBaseParser (at +0x2f0)
    static constexpr uint32_t kMaterialIID = cIMaterialParser::kIID;

    // 0xacec90: cBaseParser's constructor, then the members (the two maps' head nodes allocated).
    cMaterialParser();
    // 0xacf040 (0xacfd90 the deleting form, 0x304 bytes): the members in reverse order, then cBaseParser's destructor.
    ~cMaterialParser() noexcept override; // noexcept as the base's (cRZAutoRefCount's is noexcept(false))

    // cIGZUnknown 0, 0xadc800: the material face for kMaterialIID (counted), else the parser's.
    bool QueryInterface(uint32_t iid, void **out) override;
    // cIBaseParser 0, 0xad8ba0: the parser's (result ignored), versions 1..4, 9 commands and 14 functions registered.
    bool Initialise(uint8_t caseSensitive) override;
    void ResetBlocks() override; // cIBaseParser 10, 0xada9d0: the parser's, then the per-run state emptied

    void SetPair(const char *group, const char *name, const char *value) override; // 0xadcb90
    void RemovePair(const char *group, const char *name) override;              // 0xadc930
    void SetAlias(const char *from, const char *to) override;                   // 0xadca70
    void EraseCell(const char *name) override;                             // 0xadc8a0
    // The material builders. `definition` is a material definition: its name, its type (the name of the material script,
    // the "create" call's target), its (name, value) properties, and its resource, whose key's group is kept in
    // mDefinitionGroup. The script runs in the parser with the definition's name pushed as a namespace, its properties,
    // the unnamed cell list and the list of the material's group set as variables, and "create <type>()" run.
    // 0xacfe00: in the materialDefinition block (mBlock 1).
    MaterialDefinitionInfo *ParseDefinition(MaterialDefinitionInfo *out, cIMaterialDefinition *definition) override;
    void ResetState() override; // 0xad13c0
    // 0xad03e0: built for the render shader context (`context`, `data`) in the shader block (mBlock 2); state 6 means the
    // script failed the shader's validation. Without a usable device a stand-in shader is made through the framework.
    uint32_t BuildShader(void **out, cIMaterialDefinition *definition, const ShaderBufferTable *context, const ShaderKey *data) override;
    // 0xad0d90: the error script built in the material's place; the framework's stand-in when that builds nothing.
    void BuildErrorShader(void **out, cIMaterialDefinition *definition, const ShaderBufferTable *context, const ShaderKey *data,
                          int32_t reason) override;
    bool IsStateOne() override { return mBlock == 1; } // 0xad8b80

private:
    std::vector<CellPair> &GroupCells(const char *group); // the list of a group (inlined in SetPair and RemovePair)

public:
    // The material state (what the material commands of gz/MaterialCommands.h work on).
    std::vector<UnknownRef> mDefaultStates;        // +0x1ac shaders by viewer render type
    OwnedCell mDefaultMaterial;                    // +0x1b8 the fallback material (defaultMaterial sets it, flushMaterials clears it)
    OwnedCell mResourceName;                       // +0x1bc the definition's name
    const ShaderBufferTable *mRenderShaderContext = nullptr; // +0x1c0 the context being built for (slots 6, 7)
    ShaderKey mRenderShaderContextData{};          // +0x1c4 its data (w[2] bits 11..14: the viewer render type)
    int32_t mBlock = 0;                            // +0x1d0 the open block: 1 materialDefinition, 2 shader, 0 none
    uint32_t mDefinitionGroup = 0;                 // +0x1d4 the definition's resource group
    UnknownRef mMaterialDefinition;                // +0x1d8
    UnknownRef mAttributes;                        // +0x1dc
    std::vector<uint32_t> mViewerRenderTypes;      // +0x1e0
    std::vector<Record34> mLights;                 // +0x1ec
    uint8_t mDeformations = 0;                     // +0x1f8
    UnknownRef mShader;                            // +0x1fc
    UnknownRef mValidShader;                       // +0x200
    UnknownRef mPixelProgram;                      // +0x204
    std::string mCompileVersion;                   // +0x208
    std::vector<char> mSource;                     // +0x220
    std::string mDumpSourcePath;                   // +0x22c
    std::string mDisassemblyPath;                  // +0x244
    std::vector<OutputVertexElement> mOutputVertexFormat; // +0x25c
    uint8_t mVerboseValidation = 0;                // +0x268
    uint8_t mInShader = 0;                         // +0x269
    uint8_t mInPass = 0;                           // +0x26a
    uint8_t mInStage = 0;                          // +0x26b
    uint8_t mInSampler = 0;                        // +0x26c
    uint8_t mFixedFunctionPass = 0;                // +0x26d
    uint8_t mHasPreprocessProgram = 0;             // +0x26e
    uint8_t mHasVertexProgram = 0;                 // +0x26f
    uint8_t mHasPixelProgram = 0;                  // +0x270
    uint8_t mOptimize = 1;                         // +0x271
    uint8_t mShaderProgramDebugging = 0;           // +0x272
    int32_t mProgramTarget = 4;                    // +0x274
    int32_t mCompileMethod = 4;                    // +0x278
    int32_t mPassIndex = -1;                       // +0x27c
    int32_t mTextureStageCascade = -1;             // +0x280
    uint32_t mSamplerCount = 0;                    // +0x284
    uint32_t mSamplers[16];                        // +0x288 the constructor leaves them
    std::map<OwnedCell, std::vector<CellPair>, CellLess> mGroupCells; // +0x2c8 the named groups' cell lists
    std::vector<CellPair> mCells;                  // +0x2d0 the unnamed cell list
    std::map<OwnedCell, OwnedCell, CellLess> mAliases; // +0x2dc material name -> the script to run
};
static_assert(sizeof(std::map<OwnedCell, OwnedCell, CellLess>) == 8 && sizeof(std::string) == 24 && sizeof(std::vector<uint32_t>) == 12,
              "the toolchain's containers do not have the game's layout");
static_assert(offsetof(cMaterialParser, mDefaultStates) == 0x1ac && offsetof(cMaterialParser, mDefaultMaterial) == 0x1b8 &&
                  offsetof(cMaterialParser, mRenderShaderContext) == 0x1c0 && offsetof(cMaterialParser, mBlock) == 0x1d0 &&
                  offsetof(cMaterialParser, mMaterialDefinition) == 0x1d8 && offsetof(cMaterialParser, mViewerRenderTypes) == 0x1e0 &&
                  offsetof(cMaterialParser, mLights) == 0x1ec && offsetof(cMaterialParser, mDeformations) == 0x1f8 &&
                  offsetof(cMaterialParser, mShader) == 0x1fc && offsetof(cMaterialParser, mCompileVersion) == 0x208 &&
                  offsetof(cMaterialParser, mSource) == 0x220 && offsetof(cMaterialParser, mDumpSourcePath) == 0x22c &&
                  offsetof(cMaterialParser, mDisassemblyPath) == 0x244 && offsetof(cMaterialParser, mOutputVertexFormat) == 0x25c &&
                  offsetof(cMaterialParser, mVerboseValidation) == 0x268 && offsetof(cMaterialParser, mProgramTarget) == 0x274 &&
                  offsetof(cMaterialParser, mSamplerCount) == 0x284 && offsetof(cMaterialParser, mGroupCells) == 0x2c8 &&
                  offsetof(cMaterialParser, mCells) == 0x2d0 && offsetof(cMaterialParser, mAliases) == 0x2dc &&
                  sizeof(cMaterialParser) == 0x304,
              "cMaterialParser layout");
static_assert(offsetof(cMaterialParser, mSamplers) == 0x288, "cMaterialParser samplers");

// The material commands' parser (gz/MaterialCommands.h).
inline cMaterialParser *cMaterialParserCommand::State() const { return static_cast<cMaterialParser *>(mState); }
inline cMaterialParser *cMaterialParserMetaCommand::State() const { return static_cast<cMaterialParser *>(mState); }
inline cMaterialParser *cMaterialParserBlock::State() const { return static_cast<cMaterialParser *>(mState); }

} // namespace nGZSceneGraph
