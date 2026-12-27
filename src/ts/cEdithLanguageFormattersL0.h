#pragma once
#include "ts/cTSString.h"

#include <cstdint>

class XPrimParam;
class cIGZString;
class cITSObjectSelector;

// The descriptions of behaviour nodes the debugger (Edith) shows: the parts that call no other description. A primitive's
// describer appends the meaning of the node's operands, in parentheses, to the text it is given. cEdithLanguage::DescribeOperands
// picks one by opcode. RVAs are 1.18.0.187.
namespace edith {

// The string sets of the debugger, by what their entries name. All are in the package's group "behavior".
enum StringSet : uint16_t {
    kBehaviorStrings = 0x80, // among others the three scopes of trees
    kGlobalNames = 0x81,
    kRelativeLocations = 0x82,
    kRelativeDirections = 0x83,
    kDataOwners = 0x84,
    kMotives = 0x86,
    kPrimitives = 0x8b,
    kObjectData = 0x8d,
    kMotiveOwners = 0x99,
    kKillObjectOptions = 0x9c,
    kTreeTypes = 0x9d,
    kMotiveSearchTypes = 0xa5,
    kPersonData = 0xc8,
    kFunctionTableNames = 0xc9,
    kDefinitionData = 0xcc,
    kSnapTargets = 0xcf,
    kUpdateOwners = 0xd3,
    kUpdateKinds = 0xd4,
    kTurnTargets = 0xd8,
    kRoomData = 0xdb,
    kGenericSimCalls = 0xdc,
    kNeighborData = 0xdd,
    kTutorialActions = 0xee,
    kJobData = 0xf3,
    kStackObjectFunctions = 0xf5,
    kNeighborhoodData = 0xf9,
    kTokenProperties = 0xfc,
    kAttributes = 0x100,     // an object's own set, in its group
    kTypeAttributes = 0x103, // likewise
    kObjectArrays = 0x118,   // likewise
    kGosubActions = 0x1fe,
};

// What a string set calls a value: its entries count from 1, the values from 0.
class SetString {
public:
    static constexpr uint32_t kBehaviorGroup = 0x7fe59fd0;

    SetString(uint16_t set, uint32_t value, uint32_t group = kBehaviorGroup)
    {
        mText.Construct(set, static_cast<uint16_t>(value + 1), group, 1, cTSString::kStringTableType);
    }
    SetString(const SetString &) = delete;
    SetString &operator=(const SetString &) = delete;

    bool IsLoaded() const { return mText.mLoaded != 0; }
    const cRZString &Text() const { return mText.mString; }

private:
    cTSString mText;
};

// Appends what the set calls the value, or the quoted number of one it does not know.
void AppendValueName(cIGZString &text, StringSet set, uint32_t value);

// The describers, by the primitive's opcode; `object` is whose tree the node is in. None needs the language, so they
// take their arguments on the stack alone, as the game's callers pass them.
void __stdcall DescribeGenericSimCall(const XPrimParam *param, cITSObjectSelector *object, cIGZString *out);       // 0x01, 0x43f7b0
void __stdcall DescribeFindBestAction(const XPrimParam *param, cITSObjectSelector *object, cIGZString *out);       // 0x03, 0x43eab0
void __stdcall DescribeUpdate(const XPrimParam *param, cITSObjectSelector *object, cIGZString *out);               // 0x07, 0x449100
void __stdcall DescribeTutorial(const XPrimParam *param, cITSObjectSelector *object, cIGZString *out);             // 0x0a, 0x448780
void __stdcall DescribeKillObject(const XPrimParam *param, cITSObjectSelector *object, cIGZString *out);           // 0x12, 0x4400c0
void __stdcall DescribeCallFunctionalTree(const XPrimParam *param, cITSObjectSelector *object, cIGZString *out);   // 0x14, 0x43b130
void __stdcall DescribeTurnTowards(const XPrimParam *param, cITSObjectSelector *object, cIGZString *out);          // 0x16, 0x448590
void __stdcall DescribePlaySound(const XPrimParam *param, cITSObjectSelector *object, cIGZString *out);            // 0x17, 0x445f60
void __stdcall DescribeGotoRelative(const XPrimParam *param, cITSObjectSelector *object, cIGZString *out);         // 0x1b, 0x43fb30
void __stdcall DescribeGosubAction(const XPrimParam *param, cITSObjectSelector *object, cIGZString *out);          // 0x1e, 0x43f970
void __stdcall DescribeFind5WorstMotives(const XPrimParam *param, cITSObjectSelector *object, cIGZString *out);    // 0x21, 0x43e7f0
void __stdcall DescribeSnap(const XPrimParam *param, cITSObjectSelector *object, cIGZString *out);                 // 0x2e, 0x4477d0
// These two are also given the tree's id, which they don't use.
void __stdcall DescribeUserEvent(const XPrimParam *param, cITSObjectSelector *object, cIGZString *out, uint32_t treeId); // 0x23, 0x4493b0
void __stdcall DescribeLoco(const XPrimParam *param, cITSObjectSelector *object, cIGZString *out, uint32_t treeId);      // 0x72, 0x4402c0

// 0x4412a0: the kinds of tokens a ManageInventory node (0x33) asks for, in place of `out`'s text.
void __stdcall DescribeTokenFlags(const XPrimParam *param, cIGZString *out);

} // namespace edith
