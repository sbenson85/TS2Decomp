#pragma once
#include <cstdint>

class XPrimParam;
class cEdithLanguage;
class cIGZString;
class cITSObjectSelector;

// More descriptions of behaviour nodes the debugger (Edith) shows, by primitive (see ts/cEdithLanguageFormattersL0.h): those
// that name variables, which takes the language. Each appends the meaning of the node's operands, in parentheses, to the text
// it is given; `object` is whose tree the node is in, `treeId` that tree. An object without a behaviour gets no description
// (0x444450 sees to it). RVAs are 1.18.0.187.
namespace edith {

using NodeDescriber = void(cEdithLanguage &language, const XPrimParam &param, cITSObjectSelector *object, cIGZString *out,
                           uint32_t treeId);

NodeDescriber DescribeExpression;           // 0x02, 0x43e3d0
NodeDescriber DescribeDirectionTo;          // 0x0c, 0x43e0d0
NodeDescriber DescribeFindFunctionalObject; // 0x0e, 0x43edd0
NodeDescriber DescribeFindGoodLocation;     // 0x10, 0x43f060
NodeDescriber DescribeMakeNewCharacter;     // 0x13, 0x440f30
NodeDescriber DescribeCallNamedTree;        // 0x1c, 0x43b340
NodeDescriber DescribeUIEffect;             // 0x22, 0x448940
NodeDescriber DescribeDialog;               // 0x24, 0x43d2d0
NodeDescriber DescribeCreateObject;         // 0x2a, 0x43ca60
NodeDescriber DescribeGotoRoutingSlot;      // 0x2d, 0x43fe10
NodeDescriber DescribeAnimateObject;        // 0x69, 0x438500
NodeDescriber DescribeAnimateOverlay;       // 0x6b, 0x438b70
NodeDescriber DescribeAnimateStop;          // 0x6c, 0x439fc0
NodeDescriber DescribeMaterialChange;       // 0x6d, 0x4428e0
NodeDescriber DescribeSnapInto;             // 0x71, 0x4475a0
NodeDescriber DescribeDebug;                // 0x73, 0x43ceb0
NodeDescriber DescribeArrayOperation;       // 0x76, 0x43a780
NodeDescriber DescribeRayTrace;             // 0x78, 0x4467f0
NodeDescriber DescribeOnTimer;              // 0x7a, 0x445c20

// 0x447ac0: what a call of the tree `opcode` passes to its parameters. A primitive nobody describes has an opcode below 0x100:
// its operands are shown as numbers.
void DescribeTreeCall(cEdithLanguage &language, const XPrimParam &param, cITSObjectSelector *object, cIGZString *out,
                      uint16_t opcode, uint32_t treeId);

// The describers at the game's addresses: methods of the language there.
struct DescriberAdapters {
    template <NodeDescriber &Describe>
    static void __fastcall Call(cEdithLanguage *language, void *, const XPrimParam *param, cITSObjectSelector *object,
                                cIGZString *out, uint32_t treeId)
    {
        Describe(*language, *param, object, out, treeId);
    }
    static void __fastcall TreeCall(cEdithLanguage *language, void *, const XPrimParam *param, cITSObjectSelector *object,
                                    cIGZString *out, uint16_t opcode, uint32_t treeId)
    {
        DescribeTreeCall(*language, *param, object, out, opcode, treeId);
    }
};

} // namespace edith
