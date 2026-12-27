#pragma once
#include <cstdint>

class XPrimParam;
class cEdithLanguage;
class cIGZString;
class cITSObjectSelector;

// More descriptions of behaviour nodes for the debugger (Edith), next to those of ts/cEdithLanguageFormattersL0.h: these
// primitives have operands that are variables, which the language names (cEdithLanguage::DescribeOperand). Each appends
// what the node does to the text it is given. cEdithLanguage::DescribeNode (0x44a280, still the game's) picks one by opcode
// through 0x444450. RVAs are 1.18.0.187.
//
// `object` is whose tree the node is in, and `treeId` the tree: the names of its parameters and locals are the tree's. The
// game's callers pass the language in ecx and the rest on the stack (src/hook/tables/cEdithLanguageL1A.cpp).
namespace edith {

using OperandDescriber = void(cEdithLanguage &language, const XPrimParam *param, cITSObjectSelector *object, cIGZString *out,
                              uint32_t treeId);

OperandDescriber DescribeDistanceTo;      // 0x0b, 0x43e250
OperandDescriber DescribePushInteraction; // 0x0d, 0x4462e0
OperandDescriber DescribeAlterBudget;     // 0x19, 0x43acf0
OperandDescriber DescribeNewRelationship; // 0x1a, 0x443da0
OperandDescriber DescribeSetMotiveDelta;  // 0x1d, 0x446ed0
OperandDescriber DescribeSetToNext;       // 0x1f, 0x447080
OperandDescriber DescribeTestObjectType;  // 0x20, 0x4482f0
OperandDescriber DescribeMakeActionString; // 0x32, 0x440910
OperandDescriber DescribeManageInventory; // 0x33, 0x441480
OperandDescriber DescribeAnimateSim;      // 0x6a, 0x4395a0
OperandDescriber DescribeLookAt;          // 0x6e, 0x440470
OperandDescriber DescribeChangeLight;     // 0x6f, 0x43c070
OperandDescriber DescribeEffect;          // 0x70, 0x43b820
OperandDescriber DescribeNewReach;        // 0x74, 0x4435d0: in place of the text it is given
OperandDescriber DescribeMessage;         // 0x77, 0x443290
OperandDescriber DescribeChangeOutfit;    // 0x79, 0x43c3c0
OperandDescriber DescribeCinematic;       // 0x7b, 0x43c7c0
OperandDescriber DescribeSatisfyWant;     // 0x7c, 0x4495b0
OperandDescriber DescribeFollowSim;       // 0x7d, 0x43f580
OperandDescriber DescribeLuaScript;       // 0x7e, 0x446ae0

} // namespace edith
