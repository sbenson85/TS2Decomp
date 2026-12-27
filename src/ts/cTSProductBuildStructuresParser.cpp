#include "ts/cTSProductBuildStructuresParser.h"

#include "gz/CommandBase.h"
#include "gz/cArguments.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/StringKeyParser.h"
#include "std/StdInstances.h"
#include "ts/cTSProductBuildStructures.h"

// The compiler's constructors and destructors for the hook table and the tests.
#pragma comment(linker, "/alternatename:_AN_cTSProductAwningParser_Constructor=??0cTSProductAwningParser@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductAwningParser_Destructor=??1cTSProductAwningParser@@UAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductDeckFoundationParser_Constructor=??0cTSProductDeckFoundationParser@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductDeckFoundationParser_Destructor=??1cTSProductDeckFoundationParser@@UAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductFireplaceParser_Constructor=??0cTSProductFireplaceParser@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductFireplaceParser_Destructor=??1cTSProductFireplaceParser@@UAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductModularStairsParser_Constructor=??0cTSProductModularStairsParser@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductModularStairsParser_Destructor=??1cTSProductModularStairsParser@@UAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductRoofParser_Constructor=??0cTSProductRoofParser@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductRoofParser_Destructor=??1cTSProductRoofParser@@UAE@XZ")

namespace {

using nGZCommandParser::cIArguments;

// ---- the words of modular stairs ----

constexpr uint32_t Value(StairPiece piece) { return static_cast<uint32_t>(piece); }

const NameValueEntry kStairPieces[] = { // 0xe94ee8
    {"landing", Value(StairPiece::Landing)},
    {"placeholder", Value(StairPiece::Placeholder)},
    {"step", Value(StairPiece::Step)},
    {"topstep", Value(StairPiece::TopStep)},
    {"bottomstep", Value(StairPiece::BottomStep)},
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

// The base of the commands: they run in a parser of the class they are made for, on products of one interface.
template <class TParser, class TProduct> class cProductCommand : public gzcmd::cCommandT {
protected:
    TParser *Parser() const { return static_cast<TParser *>(mState); }

    // The product the script is describing: the last one added.
    cRZAutoRefCount<TProduct> LastProduct() const
    {
        cRZAutoRefCount<TProduct> product;
        TParser *const parser = Parser();
        parser->GetProductAt(parser->GetProductCount() - 1, TProduct::kIid, product.AsPPVoid());
        return product;
    }
    void SetName(cIArguments *arguments, void (TProduct::*set)(const char *)) const
    {
        const char *const *const words = arguments->PositionalExactly(1);
        (LastProduct().Get()->*set)(words[0]);
    }

    // Adds `product`, whose id is the script's `word`.
    void AddProduct(TProduct *product, const char *word, const char *duplicateError) const
    {
        // DEVIATION(ub-fix): 0xc1b382, 0xc1b4b6, 0xc1b5ea, 0xc1b71e, 0xc1bf82, 0xc1c711, 0xc1cba4, 0xc1d818 give the number
        // itself to the error's "%s", which reads its text from that address; here it is the script's word.
        if (!Parser()->AddProduct(product)) throw nGZCommandParser::cError(duplicateError, word);
    }
};

using cAwningCommand = cProductCommand<cTSProductAwningParser, cITSProductAwning>;

class cAwningIDCommand : public cAwningCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc1caba
    {
        const char *const *const words = arguments->PositionalExactly(1);
        const cRZAutoRefCount<cTSProductAwning> awning(new cTSProductAwning);
        const uint32_t id = Parser()->EvalUint(words[0]);
        awning->SetGuid(id);
        awning->SetAwningId(id);
        AddProduct(awning.Get(), words[0], "Same Awning ID \"%s\" used twice in the same awning product file.\n");
    }
    const char *GetName() override { return "awning"; } // 0xc1d4f2
};

class cQCrossModelNameCommand : public cAwningCommand {
public:
    void Execute(cIArguments *arguments) override { SetName(arguments, &cITSProductAwning::SetQCrossModelName); } // 0xc1cf85
    const char *GetName() override { return "QCrossModel"; } // 0xc1d528
};

class cQExtModelNameCommand : public cAwningCommand {
public:
    void Execute(cIArguments *arguments) override { SetName(arguments, &cITSProductAwning::SetQExtModelName); } // 0xc1cffa
    const char *GetName() override { return "QExtModel"; } // 0xc1d52e
};

class cQTModelNameCommand : public cAwningCommand {
public:
    void Execute(cIArguments *arguments) override { SetName(arguments, &cITSProductAwning::SetQTModelName); } // 0xc1d06f
    const char *GetName() override { return "QTModel"; } // 0xc1d534
};

class cQCapModelNameCommand : public cAwningCommand {
public:
    void Execute(cIArguments *arguments) override { SetName(arguments, &cITSProductAwning::SetQCapModelName); } // 0xc1cf10
    const char *GetName() override { return "QCapModel"; } // 0xc1d522
};

class cHCrossModelNameCommand : public cAwningCommand {
public:
    void Execute(cIArguments *arguments) override { SetName(arguments, &cITSProductAwning::SetHCrossModelName); } // 0xc1cd3c
    const char *GetName() override { return "HCrossModel"; } // 0xc1d50a
};

class cHExtModelNameCommand : public cAwningCommand {
public:
    void Execute(cIArguments *arguments) override { SetName(arguments, &cITSProductAwning::SetHExtModelName); } // 0xc1cdb1
    const char *GetName() override { return "HExtModel"; } // 0xc1d510
};

class cHTModelNameCommand : public cAwningCommand {
public:
    void Execute(cIArguments *arguments) override { SetName(arguments, &cITSProductAwning::SetHTModelName); } // 0xc1ce26
    const char *GetName() override { return "HTModel"; } // 0xc1d516
};

class cHCapModelNameCommand : public cAwningCommand {
public:
    void Execute(cIArguments *arguments) override { SetName(arguments, &cITSProductAwning::SetHCapModelName); } // 0xc1cbdd
    const char *GetName() override { return "HCapModel"; } // 0xc1d4f8
};

class cHCapPoleModelNameCommand : public cAwningCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc1cc52
    {
        SetName(arguments, &cITSProductAwning::SetHCapPoleModelName);
    }
    const char *GetName() override { return "HCapPoleModel"; } // 0xc1d4fe
};

class cHCornerModelNameCommand : public cAwningCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc1ccc7
    {
        SetName(arguments, &cITSProductAwning::SetHCornerModelName);
    }
    const char *GetName() override { return "HCornerModel"; } // 0xc1d504
};

class cTileModelNameCommand : public cAwningCommand {
public:
    void Execute(cIArguments *arguments) override { SetName(arguments, &cITSProductAwning::SetTileModelName); } // 0xc1d0e4
    const char *GetName() override { return "TileModel"; } // 0xc1d53a
};

class cPoleModelNameCommand : public cAwningCommand {
public:
    void Execute(cIArguments *arguments) override { SetName(arguments, &cITSProductAwning::SetPoleModelName); } // 0xc1ce9b
    const char *GetName() override { return "PoleModel"; } // 0xc1d51c
};

class cDeckFoundationCommand : public cProductCommand<cTSProductDeckFoundationParser, cITSProductDeckFoundation> {
protected:
    // The errors as the original words them: the two do not go with the kinds they are about.
    static constexpr const char *kSameInPoolFile =
        "Same deck/foundation/pool ID \"%s\" used twice in the same deck/foundation/pool product file.\n";
    static constexpr const char *kSameInDeckFile =
        "Same deck/foundation/pool ID \"%s\" used twice in the same deck/foundation product file.\n";

    void AddDeckFoundation(cIArguments *arguments, DeckKind kind, const char *duplicateError) const
    {
        const char *const *const words = arguments->PositionalExactly(1);
        const cRZAutoRefCount<cTSProductDeckFoundation> product(new cTSProductDeckFoundation);
        const uint32_t id = Parser()->EvalUint(words[0]);
        product->SetGuid(id);
        product->SetDeckFoundationId(id);
        product->SetKind(kind);
        AddProduct(product.Get(), words[0], duplicateError);
    }

    // Scripts of version 1 name an object, later ones give its id.
    void SetSupportObject(cIArguments *arguments, void (cITSProductDeckFoundation::*setName)(const char *),
                          void (cITSProductDeckFoundation::*setGuid)(uint32_t)) const
    {
        constexpr int32_t kFirstVersionWithIds = 2;
        const char *const *const words = arguments->PositionalExactly(1);
        const auto product = LastProduct();
        if (Parser()->GetVersion() < kFirstVersionWithIds)
            (product.Get()->*setName)(words[0]);
        else
            (product.Get()->*setGuid)(StringKeyParser::ParseNumber(words[0]));
    }
};

class cDeckIDCommand : public cDeckFoundationCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc1b287
    {
        AddDeckFoundation(arguments, DeckKind::Deck, kSameInPoolFile);
    }
    const char *GetName() override { return "deck"; } // 0xc1bce2
};

class cFoundationIDCommand : public cDeckFoundationCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc1b3bb
    {
        AddDeckFoundation(arguments, DeckKind::Foundation, kSameInPoolFile);
    }
    const char *GetName() override { return "foundation"; } // 0xc1bce8
};

class cPoolIDCommand : public cDeckFoundationCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc1b4ef
    {
        AddDeckFoundation(arguments, DeckKind::Pool, kSameInDeckFile);
    }
    const char *GetName() override { return "pool"; } // 0xc1bcee
};

class cStageIDCommand : public cDeckFoundationCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc1b623
    {
        AddDeckFoundation(arguments, DeckKind::Stage, kSameInDeckFile);
    }
    const char *GetName() override { return "stage"; } // 0xad9920
};

class cWallStyleIDCommand : public cDeckFoundationCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc1b9af
    {
        const char *const *const words = arguments->PositionalExactly(1);
        const auto product = LastProduct();
        product->SetWallStyleId(Parser()->EvalUint(words[0]));
    }
    const char *GetName() override { return "wallStyle"; } // 0xc1bd06
};

class cDFFloorPatternNameCommand : public cDeckFoundationCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc1b212
    {
        SetName(arguments, &cITSProductDeckFoundation::SetFloorPatternName);
    }
    const char *GetName() override { return "floorPattern"; } // 0xc1919d
};

class cSupportObjectNameCommand : public cDeckFoundationCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc1b86d
    {
        SetSupportObject(arguments, &cITSProductDeckFoundation::SetSupportObjectName,
                         &cITSProductDeckFoundation::SetSupportObjectGuid);
    }
    const char *GetName() override { return "supportObject"; } // 0xc1bcfa
};

class cSupportObjectUpperLevelNameCommand : public cDeckFoundationCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc1b90e
    {
        SetSupportObject(arguments, &cITSProductDeckFoundation::SetUpperSupportObjectName,
                         &cITSProductDeckFoundation::SetUpperSupportObjectGuid);
    }
    const char *GetName() override { return "supportObjectUpperLevel"; } // 0xc1bd00
};

class cSupportLayoutCommand : public cDeckFoundationCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc1b757
    {
        const auto product = LastProduct();
        if (arguments->HasSwitch("spacing"))
            product->SetSupportSpacing(Parser()->EvalInt(arguments->TakeSwitchArgumentsExactly("spacing", 1)[0]));
        uint32_t layout = 0;
        if (arguments->TakeSwitch("floodfill")) layout |= SupportLayout::kFloodFill;
        if (arguments->TakeSwitch("edgefill")) layout |= SupportLayout::kEdgeFill;
        if (arguments->TakeSwitch("corners")) layout |= SupportLayout::kCorners;
        product->SetSupportLayout(layout);
        if (arguments->UnusedSwitchCount() > 0) throw nGZCommandParser::cError("Unknown arguments");
    }
    const char *GetName() override { return "supportLayout"; } // 0xc1bcf4
};

using cFireplaceCommand = cProductCommand<cTSProductFireplaceParser, cITSProductFireplace>;

class cFireplaceIDCommand : public cFireplaceCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc1c636
    {
        const char *const *const words = arguments->PositionalExactly(1);
        const cRZAutoRefCount<cTSProductFireplace> fireplace(new cTSProductFireplace);
        fireplace->SetFireplaceId(Parser()->EvalUint(words[0]));
        AddProduct(fireplace.Get(), words[0], "Same fire place ID \"%s\" used twice in the same fireplace product file.\n");
    }
    const char *GetName() override { return "fireplace"; } // 0xc1c99b
};

class cMantleObjectNameCommand : public cFireplaceCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc1c74a
    {
        SetName(arguments, &cITSProductFireplace::SetMantleObjectName);
    }
    const char *GetName() override { return "mantle"; } // 0xc1c9a1
};

class cChimneyHearthObjectNameCommand : public cFireplaceCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc1c4d7
    {
        SetName(arguments, &cITSProductFireplace::SetChimneyHearthObjectName);
    }
    const char *GetName() override { return "chimneyhearth"; } // 0xc1c989
};

class cChimneyTopObjectNameCommand : public cFireplaceCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc1c5c1
    {
        SetName(arguments, &cITSProductFireplace::SetChimneyTopObjectName);
    }
    const char *GetName() override { return "chimneytop"; } // 0xc1c995
};

class cChimneyTopObjectFPNameCommand : public cFireplaceCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc1c54c
    {
        SetName(arguments, &cITSProductFireplace::SetChimneyTopFPObjectName);
    }
    const char *GetName() override { return "chimneytopfp"; } // 0xc1c98f
};

class cChimneyFoundationNameCommand : public cFireplaceCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc1c462
    {
        SetName(arguments, &cITSProductFireplace::SetChimneyFoundationObjectName);
    }
    const char *GetName() override { return "chimneyfoundation"; } // 0xc1c983
};

using cModularStairsCommand = cProductCommand<cTSProductModularStairsParser, cITSProductModularStairs>;

class cModularStairsIDCommand : public cModularStairsCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc1bea7
    {
        const char *const *const words = arguments->PositionalExactly(1);
        const cRZAutoRefCount<cTSProductModularStairs> stairs(new cTSProductModularStairs);
        stairs->SetGuid(Parser()->EvalUint(words[0]));
        AddProduct(stairs.Get(), words[0],
                   "Same modular stairs ID \"%s\" used twice in the same modular stairs product file.\n");
    }
    const char *GetName() override { return "modularStairs"; } // 0xc1c180
};

class cModularStairsObjectIDCommand : public cModularStairsCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc1bfbb
    {
        const char *const *const words = arguments->PositionalExactly(2);
        const auto stairs = LastProduct();
        const StairPiece piece = Parser()->GetPiece(LowerCased(words[0]).ToChar());
        stairs->SetObjectGuid(StringKeyParser::ParseNumber(words[1]), piece);
    }
    const char *GetName() override { return "objectID"; } // 0xc1c186
};

using cRoofCommand = cProductCommand<cTSProductRoofParser, cITSProductRoof>;

class cRoofIDCommand : public cRoofCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc1d73d
    {
        const char *const *const words = arguments->PositionalExactly(1);
        const cRZAutoRefCount<cTSProductRoof> roof(new cTSProductRoof);
        roof->SetRoofId(Parser()->EvalUint(words[0]));
        AddProduct(roof.Get(), words[0], "Same roof ID \"%s\" used twice in the same roof product file.\n");
    }
    const char *GetName() override { return "roof"; } // 0xc1da31
};

class cDefaultRoofPatternNameCommand : public cRoofCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc1d653
    {
        SetName(arguments, &cITSProductRoof::SetDefaultRoofPatternName);
    }
    const char *GetName() override { return "defaultRoofPattern"; } // 0xc1da25
};

class cRoofFloorPatternNameCommand : public cRoofCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc1d6c8
    {
        SetName(arguments, &cITSProductRoof::SetRoofFloorPatternName);
    }
    const char *GetName() override { return "roofFloorPattern"; } // 0xc1da2b
};

class cRoofSlopeCommand : public cRoofCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc1d851
    {
        const char *const *const words = arguments->PositionalExactly(1);
        const auto roof = LastProduct();
        roof->SetSlope(Parser()->EvalFloat(words[0]));
    }
    const char *GetName() override { return "roofSlope"; } // 0xc1da37
};

} // namespace

// ---- cTSProductAwningParser ----

cTSProductAwningParser::cTSProductAwningParser() {} // 0xc1c9a7

cTSProductAwningParser::~cTSProductAwningParser() noexcept { cBaseParser::Shutdown(); } // 0xc1ca40

bool cTSProductAwningParser::Initialise(uint8_t caseSensitive) // 0xc1d161
{
    cTSProductParser::Initialise(caseSensitive);
    RegisterCommand(new cAwningIDCommand);
    RegisterCommand(new cQCrossModelNameCommand);
    RegisterCommand(new cQExtModelNameCommand);
    RegisterCommand(new cQTModelNameCommand);
    RegisterCommand(new cQCapModelNameCommand);
    RegisterCommand(new cHCrossModelNameCommand);
    RegisterCommand(new cHExtModelNameCommand);
    RegisterCommand(new cHTModelNameCommand);
    RegisterCommand(new cHCapModelNameCommand);
    RegisterCommand(new cHCapPoleModelNameCommand);
    RegisterCommand(new cHCornerModelNameCommand);
    RegisterCommand(new cTileModelNameCommand);
    RegisterCommand(new cPoleModelNameCommand);
    return true;
}

// ---- cTSProductDeckFoundationParser ----

cTSProductDeckFoundationParser::cTSProductDeckFoundationParser() {} // 0xc1b0ff

cTSProductDeckFoundationParser::~cTSProductDeckFoundationParser() noexcept { cBaseParser::Shutdown(); } // 0xc1b198

bool cTSProductDeckFoundationParser::Initialise(uint8_t caseSensitive) // 0xc1ba43
{
    cTSProductParser::Initialise(caseSensitive);
    RegisterCommand(new cDeckIDCommand);
    RegisterCommand(new cFoundationIDCommand);
    RegisterCommand(new cPoolIDCommand);
    RegisterCommand(new cStageIDCommand);
    RegisterCommand(new cWallStyleIDCommand);
    RegisterCommand(new cDFFloorPatternNameCommand);
    RegisterCommand(new cSupportObjectNameCommand);
    RegisterCommand(new cSupportObjectUpperLevelNameCommand);
    RegisterCommand(new cSupportLayoutCommand);
    SetVersionRange(1, 2);
    return true;
}

// ---- cTSProductFireplaceParser ----

cTSProductFireplaceParser::cTSProductFireplaceParser() {} // 0xc1c34f

cTSProductFireplaceParser::~cTSProductFireplaceParser() noexcept { cBaseParser::Shutdown(); } // 0xc1c3e8

bool cTSProductFireplaceParser::Initialise(uint8_t caseSensitive) // 0xc1c7c7
{
    cTSProductParser::Initialise(caseSensitive);
    RegisterCommand(new cFireplaceIDCommand);
    RegisterCommand(new cMantleObjectNameCommand);
    RegisterCommand(new cChimneyHearthObjectNameCommand);
    RegisterCommand(new cChimneyTopObjectNameCommand);
    RegisterCommand(new cChimneyTopObjectFPNameCommand);
    RegisterCommand(new cChimneyFoundationNameCommand);
    return true;
}

// ---- cTSProductModularStairsParser ----

cTSProductModularStairsParser::cTSProductModularStairsParser() : mPieces(TableOf(kStairPieces)) {} // 0xc1bd0c

cTSProductModularStairsParser::~cTSProductModularStairsParser() noexcept { cBaseParser::Shutdown(); } // 0xc1bdca

StairPiece cTSProductModularStairsParser::GetPiece(const char *word) // 0xc1c205
{
    return static_cast<StairPiece>(mPieces.Lookup(word));
}

bool cTSProductModularStairsParser::Initialise(uint8_t caseSensitive) // 0xc1c096
{
    cTSProductParser::Initialise(caseSensitive);
    RegisterCommand(new cModularStairsIDCommand);
    RegisterCommand(new cModularStairsObjectIDCommand);
    SetVersionRange(1, 1);
    return true;
}

// ---- cTSProductRoofParser ----

cTSProductRoofParser::cTSProductRoofParser() {} // 0xc1d540

cTSProductRoofParser::~cTSProductRoofParser() noexcept { cBaseParser::Shutdown(); } // 0xc1d5d9

bool cTSProductRoofParser::Initialise(uint8_t caseSensitive) // 0xc1d8f0
{
    cTSProductParser::Initialise(caseSensitive);
    RegisterCommand(new cRoofIDCommand);
    RegisterCommand(new cDefaultRoofPatternNameCommand);
    RegisterCommand(new cRoofFloorPatternNameCommand);
    RegisterCommand(new cRoofSlopeCommand);
    return true;
}
