#include "ts/cTSProductPartitionParser.h"

#include "gz/CommandBase.h"
#include "gz/cArguments.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/StringKeyParser.h"
#include "std/StdInstances.h"
#include "ts/cTSProductPartition.h"

#include <limits>

// The compiler's constructors and destructors for the hook table and the tests.
#pragma comment(linker, "/alternatename:_AN_cTSProductPartitionParser_Constructor=??0cTSProductPartitionParser@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductPartitionParser_Destructor=??1cTSProductPartitionParser@@UAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductWallParser_Constructor=??0cTSProductWallParser@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductWallParser_Destructor=??1cTSProductWallParser@@UAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductFenceParser_Constructor=??0cTSProductFenceParser@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductFenceParser_Destructor=??1cTSProductFenceParser@@UAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductFenceArchParser_Constructor=??0cTSProductFenceArchParser@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductFenceArchParser_Destructor=??1cTSProductFenceArchParser@@UAE@XZ")

namespace {

using nGZCommandParser::cIArguments;

// ---- the words of the sets ----

constexpr uint32_t Value(VerticalSpan span) { return static_cast<uint32_t>(span); }
constexpr uint32_t Value(WallThickness thickness) { return static_cast<uint32_t>(thickness); }

const NameValueEntry kVerticalSpans[] = { // 0xe96a00
    {"floortofloor", Value(VerticalSpan::FloorToFloor)},
    {"floortoroof", Value(VerticalSpan::FloorToRoof)},
    {"fixedheight", Value(VerticalSpan::FixedHeight)},
    {"floortostairs", Value(VerticalSpan::FloorToStairs)},
    {"floortofloorbasedceiling", Value(VerticalSpan::FloorToFloorBasedCeiling)},
    {nullptr, 0},
};
const NameValueEntry kDeleteTools[] = { // 0xe96a30
    {"partition", DeleteTools::kPartition},
    {"roof", DeleteTools::kRoof},
    {"levelroom", DeleteTools::kLevelRoom},
    {"modularstairs", DeleteTools::kModularStairs},
    {nullptr, 0},
};
const NameValueEntry kThicknesses[] = { // 0xe942b8
    {"standard", Value(WallThickness::Standard)},
    {"none", Value(WallThickness::None)},
    {nullptr, 0},
};

nGZCommandParser::EnumTable TableOf(const NameValueEntry *words)
{
    NameValueTable sorted;
    sorted.Construct(words);
    nGZCommandParser::EnumTable table;
    for (const auto &[name, value] : sorted.mEntries) table.entries.push_back({name, static_cast<int32_t>(value)});
    return table;
}

cRZString LowerCased(const char *word)
{
    cRZString text(word);
    rzstring::LowerCase(text);
    return text;
}

// ---- the commands ----

// The base of the commands: they run in a parser of the class they are made for.
template <class TParser> class cProductCommand : public gzcmd::cCommandT {
protected:
    TParser *Parser() const { return static_cast<TParser *>(mState); }

    // The product the script is describing: the last one added.
    template <class TProduct> cRZAutoRefCount<TProduct> LastProduct() const
    {
        cRZAutoRefCount<TProduct> product;
        TParser *const parser = Parser();
        parser->GetProductAt(parser->GetProductCount() - 1, TProduct::kIid, product.AsPPVoid());
        return product;
    }
    template <class TProduct> void SetName(cIArguments *arguments, void (TProduct::*set)(const char *)) const
    {
        const char *const *const words = arguments->PositionalExactly(1);
        (LastProduct<TProduct>().Get()->*set)(words[0]);
    }

    // Adds a new product with the id the script gives it.
    template <class TProduct> void AddProductWithId(cIArguments *arguments, const char *duplicateError) const
    {
        const char *const *const words = arguments->PositionalExactly(1);
        const cRZAutoRefCount<TProduct> product(new TProduct);
        TParser *const parser = Parser();
        const uint32_t id = parser->EvalUint(words[0]);
        product->SetGuid(id);
        product->SetPartitionId(id);
        // DEVIATION(ub-fix): 0xc19e8b, 0xc1a6fc, 0xc1aeb2 give the number itself to the error's "%s", which reads its text
        // from that address; here it is the script's word.
        if (!parser->AddProduct(product.Get())) throw nGZCommandParser::cError(duplicateError, words[0]);
    }
};

class cPartitionCommand : public cProductCommand<cTSProductPartitionParser> {
protected:
    void SetFlag(cIArguments *arguments, void (cITSProductPartition::*set)(bool)) const
    {
        const char *const *const words = arguments->PositionalExactly(1);
        const auto product = LastProduct<cITSProductPartition>();
        (product.Get()->*set)(Parser()->EvalBool(words[0]));
    }
};

class cMayChangeSurfaceCommand : public cPartitionCommand {
public:
    void Execute(cIArguments *arguments) override { SetFlag(arguments, &cITSProductPartition::SetMayChangeSurface); } // 0xc21aec
    const char *GetName() override { return "mayChangeSurface"; }                                                     // 0xc224c5
};

class cMayAttachObjectsCommand : public cPartitionCommand {
public:
    void Execute(cIArguments *arguments) override { SetFlag(arguments, &cITSProductPartition::SetMayAttachObjects); } // 0xc21a5d
    const char *GetName() override { return "mayAttachObjects"; }                                                     // 0xc224bf
};

class cMayCutAwayCommand : public cPartitionCommand {
public:
    void Execute(cIArguments *arguments) override { SetFlag(arguments, &cITSProductPartition::SetMayCutAway); } // 0xc21b7b
    const char *GetName() override { return "mayCutAway"; }                                                     // 0xc224cb
};

class cRequiresFlatBottomCommand : public cPartitionCommand {
public:
    void Execute(cIArguments *arguments) override { SetFlag(arguments, &cITSProductPartition::SetRequiresFlatBottom); } // 0xc21d01
    const char *GetName() override { return "requiresFlatBottom"; }                                                     // 0xc224dd
};

class cRequiresFlatTopCommand : public cPartitionCommand {
public:
    void Execute(cIArguments *arguments) override { SetFlag(arguments, &cITSProductPartition::SetRequiresFlatTop); } // 0xc21d90
    const char *GetName() override { return "requiresFlatTop"; }                                                     // 0xc224e3
};

class cSubmersibleCommand : public cPartitionCommand {
public:
    void Execute(cIArguments *arguments) override { SetFlag(arguments, &cITSProductPartition::SetSubmersible); } // 0xc21eaa
    const char *GetName() override { return "submersible"; }                                                     // 0xc224ef
};

class cMayPlaceDiagonallyCommand : public cPartitionCommand {
public:
    void Execute(cIArguments *arguments) override { SetFlag(arguments, &cITSProductPartition::SetMayPlaceDiagonally); } // 0xc21c0a
    const char *GetName() override { return "mayPlaceDiagonally"; }                                                     // 0xc224d1
};

class cVerticalSpanCommand : public cPartitionCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc21f39
    {
        const char *const *const words = arguments->PositionalExactly(1);
        const VerticalSpan span = Parser()->GetVerticalSpan(LowerCased(words[0]).ToChar());
        LastProduct<cITSProductPartition>()->SetVerticalSpan(span);
    }
    const char *GetName() override { return "verticalSpan"; } // 0xc224f5
};

class cBlocksLocomotionCommand : public cPartitionCommand {
public:
    void Execute(cIArguments *arguments) override { SetFlag(arguments, &cITSProductPartition::SetBlocksLocomotion); } // 0xc2171a
    const char *GetName() override { return "blocksLocomotion"; }                                                     // 0xc224a1
};

class cBlocksPlacementCommand : public cPartitionCommand {
public:
    void Execute(cIArguments *arguments) override { SetFlag(arguments, &cITSProductPartition::SetBlocksPlacement); } // 0xc217a9
    const char *GetName() override { return "blocksPlacement"; }                                                     // 0xc224a7
};

class cBearsLoadCommand : public cPartitionCommand {
public:
    void Execute(cIArguments *arguments) override { SetFlag(arguments, &cITSProductPartition::SetBearsLoad); } // 0xc215fc
    const char *GetName() override { return "bearsLoad"; }                                                     // 0xc22495
};

class cBlocksLightCommand : public cPartitionCommand {
public:
    void Execute(cIArguments *arguments) override { SetFlag(arguments, &cITSProductPartition::SetBlocksLight); } // 0xc2168b
    const char *GetName() override { return "blocksLight"; }                                                     // 0xc2249b
};

class cHasLightMapCommand : public cPartitionCommand {
public:
    void Execute(cIArguments *arguments) override { SetFlag(arguments, &cITSProductPartition::SetHasLightMap); } // 0xc219ce
    const char *GetName() override { return "hasLightMap"; }                                                     // 0xc224b9
};

class cNotRenderedCommand : public cPartitionCommand {
public:
    void Execute(cIArguments *) override { LastProduct<cITSProductPartition>()->SetRendered(false); } // 0xc21c99
    const char *GetName() override { return "notRendered"; }                                          // 0xc224d7
};

class cDeleteToolCommand : public cPartitionCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc21838
    {
        const char *const *const words = arguments->PositionalExactly(1);
        const uint32_t tool = Parser()->GetDeleteTool(LowerCased(words[0]).ToChar());
        LastProduct<cITSProductPartition>()->AddDeleteTools(tool);
    }
    const char *GetName() override { return "deleteTool"; } // 0xc224ad
};

class cDeleteToolsCommand : public cPartitionCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc218f0
    {
        constexpr uint32_t kAnyNumber = std::numeric_limits<int32_t>::max();
        uint32_t count;
        const char *const *const words = arguments->Positional(&count, 0, kAnyNumber);
        const auto product = LastProduct<cITSProductPartition>();
        for (uint32_t i = 0; i < count; ++i) product->AddDeleteTools(Parser()->GetDeleteTool(LowerCased(words[i]).ToChar()));
    }
    const char *GetName() override { return "deleteTools"; } // 0xc224b3
};

class cRequiresSupportUnderneathCommand : public cPartitionCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc21e1f
    {
        const char *const *const words = arguments->PositionalExactly(1);
        const bool required = Parser()->EvalBool(words[0]);
        LastProduct<cITSProductPartition>()->SetRequiresSupportUnderneath(required);
    }
    const char *GetName() override { return "requiresSupportUnderneath"; } // 0xc224e9
};

using cWallCommand = cProductCommand<cTSProductWallParser>;

class cWallIDCommand : public cWallCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc19da1
    {
        AddProductWithId<cTSProductWall>(arguments, "Same wall ID \"%s\" used twice in the same wall product file.\n");
    }
    const char *GetName() override { return "wall"; } // 0xc1a257
};

class cDefaultPatternNameCommand : public cWallCommand {
public:
    void Execute(cIArguments *arguments) override { SetName(arguments, &cITSProductWall::SetDefaultPatternName); } // 0xc19d2d
    const char *GetName() override { return "defaultPattern"; }                                                    // 0xc1a251
};

class cWallThicknessCommand : public cWallCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc19ec4
    {
        const char *const *const words = arguments->PositionalExactly(1);
        const WallThickness thickness = Parser()->GetThickness(LowerCased(words[0]).ToChar());
        LastProduct<cITSProductWall>()->SetThickness(thickness);
    }
    const char *GetName() override { return "wallThickness"; } // 0xc1a25d
};

class cWallTypeInvisibleCommand : public cWallCommand {
public:
    void Execute(cIArguments *) override // 0xc19f7c
    {
        const auto wall = LastProduct<cITSProductWall>();
        wall->SetKind(PartitionKind::InvisibleWall);
        wall->SetUnidentifiedBits(0x10);
    }
    const char *GetName() override { return "invisibleLightBlocking"; } // 0xc1a263
};

class cWallTypeStageCommand : public cWallCommand {
public:
    void Execute(cIArguments *) override // 0xc1a004
    {
        const auto wall = LastProduct<cITSProductWall>();
        wall->SetKind(PartitionKind::StageWall);
        wall->SetUnidentifiedBits(0x20);
        wall->SetVerticalSpan(VerticalSpan::Stage);
    }
    const char *GetName() override { return "stageWall"; } // 0xc1a269
};

using cFenceCommand = cProductCommand<cTSProductFenceParser>;

class cFenceIDCommand : public cFenceCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc1a612
    {
        AddProductWithId<cTSProductFence>(arguments, "Same fence ID \"%s\" used twice in the same fence product file.\n");
    }
    const char *GetName() override { return "fence"; } // 0xc1a98d
};

class cRailModelNameCommand : public cFenceCommand {
public:
    void Execute(cIArguments *arguments) override { SetName(arguments, &cITSProductFence::SetRailModelName); } // 0xc1a7aa
    const char *GetName() override { return "railModel"; }                                                     // 0xc1a999
};

class cDiagRailModelNameCommand : public cFenceCommand {
public:
    void Execute(cIArguments *arguments) override { SetName(arguments, &cITSProductFence::SetDiagRailModelName); } // 0xc1a59d
    const char *GetName() override { return "diagRailModel"; }                                                     // 0xc1a987
};

class cPostModelNameCommand : public cFenceCommand {
public:
    void Execute(cIArguments *arguments) override { SetName(arguments, &cITSProductFence::SetPostModelName); } // 0xc1a735
    const char *GetName() override { return "postModel"; }                                                     // 0xc1a993
};

using cFenceArchCommand = cProductCommand<cTSProductFenceArchParser>;

class cFenceArchIDCommand : public cFenceArchCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc1adc8
    {
        AddProductWithId<cTSProductFenceArch>(arguments, "Same FenceArch ID \"%s\" used twice in the same FenceArch product file.\n");
    }
    const char *GetName() override { return "fenceArch"; } // 0xc1b0f3
};

class cCenterModelNameCommand : public cFenceArchCommand {
public:
    void Execute(cIArguments *arguments) override { SetName(arguments, &cITSProductFenceArch::SetCenterModelName); } // 0xc1acdf
    const char *GetName() override { return "archCenterModel"; }                                                     // 0xc1b0e7
};

class cEastModelNameCommand : public cFenceArchCommand {
public:
    void Execute(cIArguments *arguments) override { SetName(arguments, &cITSProductFenceArch::SetEastModelName); } // 0xc1ad53
    const char *GetName() override { return "archEastModel"; }                                                     // 0xc1b0ed
};

class cWestModelNameCommand : public cFenceArchCommand {
public:
    void Execute(cIArguments *arguments) override { SetName(arguments, &cITSProductFenceArch::SetWestModelName); } // 0xc1aeeb
    const char *GetName() override { return "archWestModel"; }                                                     // 0xc1b0f9
};

class cArchPostModelNameCommand : public cFenceArchCommand {
public:
    void Execute(cIArguments *arguments) override { SetName(arguments, &cITSProductFenceArch::SetArchPostModelName); } // 0xc1ac6a
    const char *GetName() override { return "archPostModel"; }                                                         // 0xc1b0e1
};

} // namespace

// ---- cTSProductPartitionParser ----

cTSProductPartitionParser::cTSProductPartitionParser() // 0xc2149a
    : mVerticalSpans(TableOf(kVerticalSpans)), mDeleteTools(TableOf(kDeleteTools))
{
}

cTSProductPartitionParser::~cTSProductPartitionParser() noexcept { cBaseParser::Shutdown(); } // 0xc2156c

VerticalSpan cTSProductPartitionParser::GetVerticalSpan(const char *word) // 0xc1c205
{
    return static_cast<VerticalSpan>(mVerticalSpans.Lookup(word));
}

uint32_t cTSProductPartitionParser::GetDeleteTool(const char *word) // 0xc224fb
{
    return static_cast<uint32_t>(mDeleteTools.Lookup(word));
}

bool cTSProductPartitionParser::Initialise(uint8_t caseSensitive) // 0xc21ff9
{
    cTSProductParser::Initialise(caseSensitive);
    RegisterCommand(new cMayChangeSurfaceCommand);
    RegisterCommand(new cMayAttachObjectsCommand);
    RegisterCommand(new cMayCutAwayCommand);
    RegisterCommand(new cRequiresFlatBottomCommand);
    RegisterCommand(new cRequiresFlatTopCommand);
    RegisterCommand(new cSubmersibleCommand);
    RegisterCommand(new cMayPlaceDiagonallyCommand);
    RegisterCommand(new cVerticalSpanCommand);
    RegisterCommand(new cBlocksLocomotionCommand);
    RegisterCommand(new cBlocksPlacementCommand);
    RegisterCommand(new cBearsLoadCommand);
    RegisterCommand(new cBlocksLightCommand);
    RegisterCommand(new cHasLightMapCommand);
    RegisterCommand(new cNotRenderedCommand);
    RegisterCommand(new cDeleteToolCommand);
    RegisterCommand(new cDeleteToolsCommand);
    RegisterCommand(new cRequiresSupportUnderneathCommand);
    return true;
}

// ---- cTSProductWallParser ----

cTSProductWallParser::cTSProductWallParser() : mThicknesses(TableOf(kThicknesses)) {} // 0xc19b92

cTSProductWallParser::~cTSProductWallParser() noexcept { cBaseParser::Shutdown(); } // 0xc19c50

WallThickness cTSProductWallParser::GetThickness(const char *word) // 0xc1a309
{
    return static_cast<WallThickness>(mThicknesses.Lookup(word));
}

bool cTSProductWallParser::Initialise(uint8_t caseSensitive) // 0xc1a0b4
{
    cTSProductPartitionParser::Initialise(caseSensitive);
    RegisterCommand(new cWallIDCommand);
    RegisterCommand(new cDefaultPatternNameCommand);
    RegisterCommand(new cWallThicknessCommand);
    RegisterCommand(new cWallTypeInvisibleCommand);
    RegisterCommand(new cWallTypeStageCommand);
    return true;
}

// ---- cTSProductFenceParser ----

cTSProductFenceParser::cTSProductFenceParser() {} // 0xc1a432

cTSProductFenceParser::~cTSProductFenceParser() noexcept { cBaseParser::Shutdown(); } // 0xc1a4cb

bool cTSProductFenceParser::Initialise(uint8_t caseSensitive) // 0xc1a831
{
    cTSProductPartitionParser::Initialise(caseSensitive);
    RegisterCommand(new cFenceIDCommand);
    RegisterCommand(new cRailModelNameCommand);
    RegisterCommand(new cDiagRailModelNameCommand);
    RegisterCommand(new cPostModelNameCommand);
    return true;
}

// ---- cTSProductFenceArchParser ----

cTSProductFenceArchParser::cTSProductFenceArchParser() {} // 0xc1ab57

cTSProductFenceArchParser::~cTSProductFenceArchParser() noexcept { cBaseParser::Shutdown(); } // 0xc1abf0

bool cTSProductFenceArchParser::Initialise(uint8_t caseSensitive) // 0xc1af68
{
    cTSProductPartitionParser::Initialise(caseSensitive);
    RegisterCommand(new cFenceArchIDCommand);
    RegisterCommand(new cCenterModelNameCommand);
    RegisterCommand(new cEastModelNameCommand);
    RegisterCommand(new cWestModelNameCommand);
    RegisterCommand(new cArchPostModelNameCommand);
    return true;
}
