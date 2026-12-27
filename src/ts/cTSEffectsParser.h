#pragma once
// cTSEffectsParser (lanes WU, 261202a; rendering E12): the parser that reads the effects text (the effectID/textureID...
// lookups, the `effect`, `resource`, `timeline` and `effectGroup` blocks and the particle, camera, water and screen blocks
// the other command files register). The effects manager makes it through the framework (class 0xa956ad14, kIID) and hands
// it itself, its effect collection and the resource manager. RVAs are 1.18.0.187.
//
// A real class since lane 261202a, shaped as cConfigParserState (src/sg/cConfigParserState.h) and cMaterialParser
// (src/sg/cMaterialParser.h): a cBaseParser (src/gz/cBaseParser.h) that also implements cITSEffectsParser, a pure interface
// on a virtual cIBaseParser. The compiler puts the virtual faces after the members, each after its vtordisp word; the
// layout and tables are the original's:
//   +0x000 the cBaseParser part (0..0x1ac; its vbptr at +8 is this class's own, 0xe8dca0 {-8, 0x29c, 0x2a4, 0x2b0})
//   +0x1ac .. +0x2a0 the members (below)
//   +0x2a0 the cIGZUnknown face's vtordisp, +0x2a4 its vtable (0xe8dba4, 3 slots)
//   +0x2a8 the cIBaseParser face's vtordisp, +0x2ac its vtable (0xe8dbb4, 51 slots)
//   +0x2b0 its vbptr (0xe8dcb0 {-4, -0xc}), +0x2b4 the cITSEffectsParser face's vtordisp, +0x2b8 its vtable (0xe8dc84,
//   7 slots), +0x2bc that face's vbptr (0xe8dcb8 {-4, -0x18, -0x10})
// The primary vtable 0xe8db8c is cBaseParser's five slots (the deleting destructor first). Where this differs from
// cConfigParserState: the third face (cITSEffectsParser) and so a third vtordisp, as cMaterialParser. The faces' slots in
// the game are the compiler's vtordisp thunks (`sub ecx, [ecx-4]; sub ecx, 0xf4; jmp body` into cBaseParser's bodies,
// `sub ecx, [ecx-4]; jmp body` into this class's own); they are not hook points. The constructor and destructor are
// hooked (src/hook/tables/cTSEffectsParser.cpp), so every live parser carries our tables; the image's bodies are trapped.
//
// The commands that work on the parser itself (the lookups, `effect` and the others) are in ts/cTSEffectsParserCommands.h.
#include "gz/cBaseParser.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIBaseParser.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "gz/cArguments.h"
#include "ts/CountedRef.h"
#include "ts/cTSEffectsCollection.h"
#include "ts/cTSEffectCurve.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

// C4250: cBaseParser's overrides of cIBaseParser's slots reach the cITSEffectsParser face "via dominance", which is the intent.
#pragma warning(disable : 4250)

// The compiler's constructor and destructor under C names (the hooks of 0xbcce40 and 0xbcd2e0; a member pointer of a
// class with virtual bases carries no plain address).
extern "C" const uint8_t AN_cTSEffectsParser_Constructor, AN_cTSEffectsParser_Destructor;

class cIGZPersistDBSegment;
class cIGZPersistResourceManager;
class cITSEffectsManager;
class cITSEffectsResource;
class cITSVisualEffect;

// What `setPriority` said about the effects of a name: the effect's own `-priority` is replaced, and so is its name when a new
// one was given.
struct EffectRemap {
    int32_t mPriority;
    std::string mNewName; // empty: the name stays
    bool mUsed;           // an effect of the name has been read
};
static_assert(sizeof(std::pair<const std::string, EffectRemap>) == 0x38);

// The effects parser's own interface (its table in the parser is 0xe8dc84). The effects manager asks the framework for it.
class cITSEffectsParser : public virtual nGZCommandParser::cIBaseParser {
public:
    static constexpr uint32_t kIID = 0x6956babc;

    // Slots 0..3: a counted object kept (the new one counted, the old one released).
    virtual void SetManager(cIGZUnknown *manager) = 0;         // 0: the effects manager (and the location flag cleared)
    virtual void SetDescriptions(cIGZUnknown *descriptions) = 0; // 1: the effect collection (the commands' descriptions)
    virtual void SetResourceManager(cIGZUnknown *resources) = 0; // 2: the resource manager (the save cheat sets it, then null)
    virtual void SetTargetSegment(cIGZUnknown *segment) = 0;   // 3: the segment `resource` blocks are saved to
    virtual void SetFlag1d0(uint8_t value) = 0;                // 4: the manager's bit 1 (the locations are looked up only then)
    // 5: the source location ("file:line") recorded for the lower-cased "name:variant" key, null when there is none.
    virtual const char *FindLocation(const char *name, int32_t variant) = 0;
    virtual void Apply() = 0; // 6: the effects `testEffect` made are started
};

class cTSEffectsParser : public nGZCommandParser::cBaseParser, public virtual cITSEffectsParser {
public:
    static constexpr uint32_t kSize = 0x2c0;
    static constexpr uint32_t kVTable = 0xe8db8c;            // primary (slot 0 the deleting destructor)
    static constexpr uint32_t kUnknownVTable = 0xe8dba4;     // the cIGZUnknown face
    static constexpr uint32_t kParserVTable = 0xe8dbb4;      // the cIBaseParser face
    static constexpr uint32_t kEffectsVTable = 0xe8dc84;     // the cITSEffectsParser face
    static constexpr uint32_t kVbTable = 0xe8dca0;           // {-8, 0x29c, 0x2a4, 0x2b0}
    static constexpr uint32_t kFace2VbTable = 0xe8dcb0;      // {-4, -0xc}
    static constexpr uint32_t kEffectsFaceVbTable = 0xe8dcb8; // {-4, -0x18, -0x10}
    static constexpr uint32_t kEffectsIID = cITSEffectsParser::kIID;

    // 0xbcce40: cBaseParser's constructor, then the members (the maps' head nodes allocated).
    cTSEffectsParser();
    // 0xbcd2e0 (0xbcd7e0 the deleting form, 0x2c0 bytes): the members in reverse order, then cBaseParser's destructor.
    ~cTSEffectsParser() noexcept override; // noexcept as the base's (cRZAutoRefCount's is noexcept(false))

    // 0xbcf7a0 (__cdecl): COM factory; allocates and constructs a cTSEffectsParser and returns its cIGZUnknown face (null on allocation failure).
    static cIGZUnknown *__cdecl Create();

    // cIGZUnknown 0, 0xbd19b0: the effects face for kIID (counted), else the parser's.
    bool QueryInterface(uint32_t iid, void **out) override;
    // cIBaseParser 0, 0xbcf820: the parser's (false stops it), versions 1..0x16, the 14 commands and the blocks' registrars.
    bool Initialise(uint8_t caseSensitive) override;
    void Reset() override; // cIBaseParser 9, 0xbcdb10: the parser's, then the per-run state emptied

    void SetManager(cIGZUnknown *manager) override;           // 0xbd1db0
    void SetDescriptions(cIGZUnknown *descriptions) override; // 0xbd1d50
    void SetResourceManager(cIGZUnknown *resources) override; // 0xbd1e10
    void SetTargetSegment(cIGZUnknown *segment) override;     // 0xbd1e50
    void SetFlag1d0(uint8_t value) override { mTrackLocations = value; } // 0xbd1d85 (thunk and body in one)
    const char *FindLocation(const char *name, int32_t variant) override; // 0xbcdc70
    void Apply() override;                                    // 0xbd1f10

    // The group commands' component handling (thiscall on the parser's state; the components end up in mEffect).
    // 0xbd0820 (ret 8): the component's switches read from `args`: the placement (offset, the rotations, scale), the
    // detail range (lodRange, lod; the range 1..5 when neither is given), the blend scales, prob, timeScale and the flag
    // switches. Throws a cError for a LOD or a prob in the wrong group and for a flag number past 0x1f.
    void ParseComponent(nGZCommandParser::cIArguments *args, EffectComponent &component);
    // 0xbcd940 (ret 0x10): a component of `kind` named after the current namespace and `name` (the description must exist,
    // or a cError); the select word and the flag bytes taken, the switches parsed, the component kept.
    void AddGroupEffect(nGZCommandParser::cIArguments *args, const char *name, int32_t kind, bool ignoreLength);
    // 0xbcd810 (ret 0xc): the same for a description made by the command (added to the collection without a name; its
    // type is the component's).
    void AddGroupObject(nGZCommandParser::cIArguments *args, cITSComponentDescription *description, bool ignoreLength);
    // The last step of both, and all of it for another effect as a component (`visualEffect`): the switches parsed, the
    // component kept.
    void AddComponent(nGZCommandParser::cIArguments *args, EffectComponent &component);

    fx::CountedRef<cITSEffectsManager> mManager;          // +0x1ac
    fx::CountedRef<cITSEffectsCollection> mDescriptions;  // +0x1b0 where the commands put descriptions and effects
    fx::CountedRef<cIGZPersistResourceManager> mResourceManager; // +0x1b4
    cRZAutoRefCount<cITSEffectsResource> mOpenResource;   // +0x1b8 the resource of the open `resource` block
    fx::CountedRef<cIGZPersistDBSegment> mTargetSegment;  // +0x1bc null: the segment of the resource's group
    cGZPersistResourceKey mResourceKey = {};              // +0x1c0 the open resource's
    uint8_t mTrackLocations;                              // +0x1d0 (the manager's bit 1; constructor never writes it)
    // The numbers of the resources that descriptions name, by lower-case name.
    std::map<std::string, uint32_t> mTextureIds;          // +0x1d4
    std::map<std::string, uint32_t> mModelIds;            // +0x1dc
    std::map<std::string, uint32_t> mSoundIds;            // +0x1e4
    std::map<std::string, uint32_t> mBrushIds;            // +0x1ec
    // The open `effect` block.
    cRZString mEffectName;                                // +0x1f4 empty: none open
    EffectEntry mEffect;                                  // +0x214
    cRZString mEffectLocation;                            // +0x23c "file:line"
    uint32_t mUnidentified25c[2];                         // UNKNOWN: +0x25c nothing reads or writes them
    uint32_t mEffectGroup;                                // +0x264 the number of the open `effectGroup`
    // The groups the commands are in inside the effect.
    uint32_t mSelectGroup;                                // +0x268 the open `select`'s number, 0: none
    uint32_t mSelectCount;                                // +0x26c
    uint32_t mSelectStart;                                // +0x270 the index of the select's first component
    uint8_t mChainFollowers;                              // +0x274 in `particleSequence`: component flag 2, each one follows the last
    uint8_t mAttachEvents;                                // +0x275 in `states`: component flag 8
    // The open `timeline`'s kind, which is that of the effects in it.
    uint8_t mGameTime;                                    // +0x276
    uint8_t mRealTime;                                    // +0x277
    std::map<std::string, EffectRemap> mRemaps;           // +0x278 `setPriority`'s, by effect name
    std::map<std::string, std::string> mLocations;        // +0x280 lower-cased "name:variant" -> "file:line" (FindLocation's map)
    std::vector<fx::CountedRef<cITSVisualEffect>> mTestEffects; // +0x288 `testEffect`'s, started by Apply and stopped by Reset
    std::vector<uint32_t> mTestEffectStarts;              // +0x294 how Apply starts them (1: hard)
};
static_assert(sizeof(std::map<std::string, uint32_t>) == 8 && sizeof(std::string) == 24 && sizeof(std::vector<uint32_t>) == 12 &&
                  sizeof(fx::CountedRef<cIGZUnknown>) == 4,
              "the toolchain's containers do not have the game's layout");
static_assert(offsetof(cTSEffectsParser, mManager) == 0x1ac && offsetof(cTSEffectsParser, mTargetSegment) == 0x1bc &&
                  offsetof(cTSEffectsParser, mResourceKey) == 0x1c0 && offsetof(cTSEffectsParser, mTrackLocations) == 0x1d0 &&
                  offsetof(cTSEffectsParser, mTextureIds) == 0x1d4 && offsetof(cTSEffectsParser, mBrushIds) == 0x1ec &&
                  offsetof(cTSEffectsParser, mEffectName) == 0x1f4 && offsetof(cTSEffectsParser, mEffect) == 0x214 &&
                  offsetof(cTSEffectsParser, mEffectLocation) == 0x23c && offsetof(cTSEffectsParser, mEffectGroup) == 0x264 &&
                  offsetof(cTSEffectsParser, mSelectStart) == 0x270 && offsetof(cTSEffectsParser, mChainFollowers) == 0x274 &&
                  offsetof(cTSEffectsParser, mGameTime) == 0x276 && offsetof(cTSEffectsParser, mRemaps) == 0x278 &&
                  offsetof(cTSEffectsParser, mLocations) == 0x280 && offsetof(cTSEffectsParser, mTestEffects) == 0x288 &&
                  offsetof(cTSEffectsParser, mTestEffectStarts) == 0x294 && sizeof(cTSEffectsParser) == 0x2c0,
              "cTSEffectsParser layout");

// 0xbd1a50 (__cdecl): the curve's values and kind from the command's arguments: the positional ones, or the ones of the
// switch -sin (the kind 0x81000000, a wave), at least `least` of them, each evaluated by `face`.
void __cdecl ParseEffectCurve(cTSEffectCurve *curve, nGZCommandParser::cIArguments *args, nGZCommandParser::cIBaseParser *face, uint32_t least);
// 0xbd1b70: the same, where no values at all make the constant `fallback`.
void ParseEffectCurveOr(cTSEffectCurve *curve, nGZCommandParser::cIArguments *args, nGZCommandParser::cIBaseParser *face, float fallback);
// 0xbd1be0: the curve's values from `count` words, or the constant `fallback` for none.
void SetEffectCurve(cTSEffectCurve *curve, const char *const *words, uint32_t count, nGZCommandParser::cIBaseParser *face, float fallback);
// 0xbd1ce0: a constant from the command's first positional argument, or `fallback` without one.
void ParseEffectConstantOr(cTSEffectCurve *curve, nGZCommandParser::cIArguments *args, nGZCommandParser::cIBaseParser *face, float fallback);
