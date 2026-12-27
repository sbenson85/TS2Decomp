#include "ts/cTSProductPatternTerrainParser.h"

#include "gz/CommandBase.h"
#include "gz/CommandParser.h"
#include "gz/cArguments.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/StringKeyParser.h"
#include "ts/cTSProductPatternTerrain.h"

#include <cstring>

// The compiler's constructors and destructors for the hook table and the tests.
#pragma comment(linker, "/alternatename:_AN_cTSProductStringIDParser_Constructor=??0cTSProductStringIDParser@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductStringIDParser_Destructor=??1cTSProductStringIDParser@@UAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductPatternParser_Constructor=??0cTSProductPatternParser@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductPatternParser_Destructor=??1cTSProductPatternParser@@UAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductTerrainPaintParser_Constructor=??0cTSProductTerrainPaintParser@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductTerrainPaintParser_Destructor=??1cTSProductTerrainPaintParser@@UAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductTerrainSculptBrushParser_Constructor=??0cTSProductTerrainSculptBrushParser@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductTerrainSculptBrushParser_Destructor=??1cTSProductTerrainSculptBrushParser@@UAE@XZ")

namespace {

using nGZCommandParser::cIArguments;
using nTSCatalogProducts::cITSProductTerrainPaint;

// ---- the commands ----

// The base of the commands: they work on the parser they run in, on products of one interface.
template <class TProduct> class cProductCommand : public gzcmd::cCommandT {
protected:
    cTSProductParser *Parser() const { return static_cast<cTSProductParser *>(mState); }

    // The product the script is describing: the last one added.
    cRZAutoRefCount<TProduct> LastProduct() const
    {
        cRZAutoRefCount<TProduct> product;
        cTSProductParser *const parser = Parser();
        parser->GetProductAt(parser->GetProductCount() - 1, TProduct::kIid, product.AsPPVoid());
        return product;
    }
    void SetText(cIArguments *arguments, void (TProduct::*set)(const char *)) const
    {
        const char *const *const words = arguments->PositionalExactly(1);
        (LastProduct().Get()->*set)(words[0]);
    }
    void SetFloat(cIArguments *arguments, void (TProduct::*set)(float)) const
    {
        const char *const *const words = arguments->PositionalExactly(1);
        const auto product = LastProduct();
        (product.Get()->*set)(Parser()->EvalFloat(words[0]));
    }
    void AddProduct(TProduct *product, const char *name, const char *duplicateError) const
    {
        // DEVIATION(ub-fix): 0xc18d33, 0xc18fbd, 0xc199b0, 0xc19583 give the finished text to cError as its format, which reads
        // arguments that are not there for a '%' in the name; here the name is an argument.
        if (!Parser()->AddProduct(product)) throw nGZCommandParser::cError(duplicateError, name);
    }
};

class cPatternCommand : public cProductCommand<cITSProductPattern> {
protected:
    void AddPattern(cIArguments *arguments, PatternType type, const char *duplicateError) const
    {
        const char *const *const words = arguments->PositionalExactly(1);
        const cRZAutoRefCount<cITSProductPattern> pattern(new cTSProductPattern);
        pattern->SetPatternName(words[0]);
        pattern->SetPatternType(type);
        AddProduct(pattern.Get(), words[0], duplicateError);
    }
};

class cFloorPatternNameCommand : public cPatternCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc18c40
    {
        AddPattern(arguments, PatternType::Floor, "Same pattern \"%s\" used twice in the same floor pattern file.\n");
    }
    const char *GetName() override { return "floorPattern"; } // 0xc1919d
};

class cWallPatternNameCommand : public cPatternCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc18eca
    {
        AddPattern(arguments, PatternType::Wall, "Same pattern \"%s\" used twice in the same wall pattern file.\n");
    }
    const char *GetName() override { return "wallPattern"; } // 0xc191af
};

class cMaterialNameCommand : public cPatternCommand {
public:
    void Execute(cIArguments *arguments) override { SetText(arguments, &cITSProductPattern::SetMaterialName); } // 0xc18d49
    const char *GetName() override { return "material"; }                                                       // 0xad9710
};

class cSurfaceTypeCommand : public cPatternCommand {
public:
    void Execute(cIArguments *arguments) override { SetText(arguments, &cITSProductPattern::SetSurfaceType); } // 0xc18e55
    const char *GetName() override { return "surfaceType"; }                                                   // 0xc191a9
};

class cRoutingCostCommand : public cPatternCommand {
public:
    void Execute(cIArguments *arguments) override { SetFloat(arguments, &cITSProductPattern::SetRoutingCost); } // 0xc18dbe
    const char *GetName() override { return "routingCost"; }                                                    // 0xc191a3
};

class cCrapScoreCommand : public cPatternCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc18b9e
    {
        const char *const *const words = arguments->PositionalExactly(1);
        const auto pattern = LastProduct();
        pattern->SetScoreBase(Parser()->EvalFloat(words[0]));
    }
    const char *GetName() override { return "crapScore"; } // 0xc19197
};

using cTerrainPaintCommand = cProductCommand<cITSProductTerrainPaint>;

class cTerrainPaintNameCommand : public cTerrainPaintCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc198ce
    {
        const char *const *const words = arguments->PositionalExactly(1);
        const cRZAutoRefCount<cITSProductTerrainPaint> paint(new cTSProductTerrainPaint);
        paint->SetName(words[0]);
        AddProduct(paint.Get(), words[0], "Paint name %s used twice in the terrain paint catalog file.\n");
    }
    const char *GetName() override { return "terrainPaint"; } // 0xc19b86
};

class cBrushWidthCommand : public cTerrainPaintCommand {
public:
    void Execute(cIArguments *arguments) override { SetFloat(arguments, &cITSProductTerrainPaint::SetBrushWidth); } // 0xc197d1
    const char *GetName() override { return "brushWidth"; }                                                         // 0xc19b7a
};

class cIsWildSurfaceTypeCommand : public cTerrainPaintCommand {
public:
    void Execute(cIArguments *) override { LastProduct()->SetFlags(TerrainPaintFlag::kWildSurfaceType); } // 0xc19868
    const char *GetName() override { return "isWildSurfaceType"; }                                        // 0xc19b80
};

class cTerrainTypeSoundSuffixCommand : public cTerrainPaintCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc199c6
    {
        const char *const *const words = arguments->PositionalExactly(1);
        const auto paint = LastProduct();
        paint->SetSoundSuffix(words[0]);
        paint->SetFlags(TerrainPaintFlag::kHasSoundSuffix);
    }
    const char *GetName() override { return "terrainTypeSoundSuffix"; } // 0xc19b8c
};

using cSculptBrushCommand = cProductCommand<cITSProductTerrainSculptBrush>;

class cTerrainSculptBrushNameCommand : public cSculptBrushCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc194a1
    {
        const char *const *const words = arguments->PositionalExactly(1);
        const cRZAutoRefCount<cITSProductTerrainSculptBrush> brush(new cTSProductTerrainSculptBrush);
        brush->SetName(words[0]);
        AddProduct(brush.Get(), words[0], "SculptBrush name %s used twice in the terrain paint catalog file.\n");
    }
    const char *GetName() override { return "sculptBrush"; } // 0xc19773
};

class cProfileTextureIDCommand : public cSculptBrushCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc192f7
    {
        const char *const *const words = arguments->PositionalExactly(1);
        const auto brush = LastProduct();
        brush->SetProfileTextureId(StringKeyParser::ParseNumber(words[0]));
    }
    const char *GetName() override { return "profileTextureID"; } // 0xc19761
};

class cOperationNameCommand : public cSculptBrushCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc19282
    {
        SetText(arguments, &cITSProductTerrainSculptBrush::SetOperationName);
    }
    const char *GetName() override { return "operationName"; } // 0xc1975b
};

class cCursorNameCommand : public cSculptBrushCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc1920d
    {
        SetText(arguments, &cITSProductTerrainSculptBrush::SetCursorName);
    }
    const char *GetName() override { return "cursorName"; } // 0xc19755
};

class cSculptBrushWidthCommand : public cSculptBrushCommand {
public:
    void Execute(cIArguments *arguments) override { SetFloat(arguments, &cITSProductTerrainSculptBrush::SetWidth); } // 0xc1940a
    const char *GetName() override { return "sculptBrushWidth"; }                                                    // 0xc1976d
};

class cSculptBrushStrengthCommand : public cSculptBrushCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc19373
    {
        SetFloat(arguments, &cITSProductTerrainSculptBrush::SetStrength);
    }
    const char *GetName() override { return "sculptBrushStrength"; } // 0xc19767
};

} // namespace

// ---- cTSProductStringIDParser ----

cTSProductStringIDParser::cTSProductStringIDParser() {} // 0xc187ad

cTSProductStringIDParser::~cTSProductStringIDParser() noexcept { cBaseParser::Shutdown(); } // 0xc18846

bool cTSProductStringIDParser::HasProduct(cITSProduct *product) // 0xc189ae
{
    cRZAutoRefCount<cITSProductStringID> candidate, other;
    product->QueryInterface(cITSProductStringID::kIid, candidate.AsPPVoid());
    const char *const id = candidate->GetStringId();
    const int32_t count = GetProductCount();
    for (int32_t i = 0; i < count; ++i) {
        GetProductAt(i, cITSProductStringID::kIid, other.AsPPVoid());
        if (_stricmp(id, other->GetStringId()) == 0) return true;
    }
    return false;
}

bool cTSProductStringIDParser::HasDuplicateProducts() // 0xc188c0
{
    cRZAutoRefCount<cITSProductStringID> first, second;
    const int32_t count = GetProductCount();
    for (int32_t i = 0; i < count; ++i) {
        GetProductAt(i, cITSProductStringID::kIid, first.AsPPVoid());
        const char *const id = first->GetStringId();
        for (int32_t j = 0; j < count; ++j) {
            if (i == j) continue;
            GetProductAt(j, cITSProductStringID::kIid, second.AsPPVoid());
            if (_stricmp(id, second->GetStringId()) == 0) return true;
        }
    }
    return false;
}

// ---- cTSProductPatternParser ----

cTSProductPatternParser::cTSProductPatternParser() {} // 0xc18a8b

cTSProductPatternParser::~cTSProductPatternParser() noexcept { cBaseParser::Shutdown(); } // 0xc18b24

bool cTSProductPatternParser::Initialise(uint8_t caseSensitive) // 0xc18fdb
{
    cTSProductParser::Initialise(caseSensitive);
    RegisterCommand(new cFloorPatternNameCommand);
    RegisterCommand(new cWallPatternNameCommand);
    RegisterCommand(new cMaterialNameCommand);
    RegisterCommand(new cSurfaceTypeCommand);
    RegisterCommand(new cRoutingCostCommand);
    RegisterCommand(new cCrapScoreCommand);
    return true;
}

// ---- cTSProductTerrainPaintParser ----

cTSProductTerrainPaintParser::cTSProductTerrainPaintParser() {} // 0xc0e8f2

cTSProductTerrainPaintParser::~cTSProductTerrainPaintParser() noexcept { cBaseParser::Shutdown(); } // 0xc19779

bool cTSProductTerrainPaintParser::Initialise(uint8_t caseSensitive) // 0xc19a45
{
    cTSProductParser::Initialise(caseSensitive);
    RegisterCommand(new cTerrainPaintNameCommand);
    RegisterCommand(new cBrushWidthCommand);
    RegisterCommand(new cIsWildSurfaceTypeCommand);
    RegisterCommand(new cTerrainTypeSoundSuffixCommand);
    return true;
}

// ---- cTSProductTerrainSculptBrushParser ----

cTSProductTerrainSculptBrushParser::cTSProductTerrainSculptBrushParser() {} // 0xc0e98b

cTSProductTerrainSculptBrushParser::~cTSProductTerrainSculptBrushParser() noexcept { cBaseParser::Shutdown(); } // 0xc191b5

bool cTSProductTerrainSculptBrushParser::Initialise(uint8_t caseSensitive) // 0xc19599
{
    cTSProductParser::Initialise(caseSensitive);
    RegisterCommand(new cTerrainSculptBrushNameCommand);
    RegisterCommand(new cProfileTextureIDCommand);
    RegisterCommand(new cOperationNameCommand);
    RegisterCommand(new cCursorNameCommand);
    RegisterCommand(new cSculptBrushWidthCommand);
    RegisterCommand(new cSculptBrushStrengthCommand);
    return true;
}
