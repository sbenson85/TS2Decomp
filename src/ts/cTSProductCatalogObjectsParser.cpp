#include "ts/cTSProductCatalogObjectsParser.h"

#include "gz/CommandBase.h"
#include "gz/cArguments.h"
#include "gz/cRZAutoRefCount.h"
#include "misc/HexParse.h"
#include "ts/cTSProductCatalogObjects.h"

// The compiler's constructors and destructors for the hook table and the tests.
#pragma comment(linker, "/alternatename:_AN_cTSProductRoofPatternParser_Constructor=??0cTSProductRoofPatternParser@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductRoofPatternParser_Destructor=??1cTSProductRoofPatternParser@@UAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductUserToolProxyParser_Constructor=??0cTSProductUserToolProxyParser@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductUserToolProxyParser_Destructor=??1cTSProductUserToolProxyParser@@UAE@XZ")

namespace {

using nGZCommandParser::cIArguments;

// ---- the commands of roof patterns: they run in a cTSProductRoofPatternParser ----

class cRoofPatternCommand : public gzcmd::cCommandT {
protected:
    cTSProductRoofPatternParser *Parser() const { return static_cast<cTSProductRoofPatternParser *>(mState); }

    // The pattern the script is describing: the last one added.
    cRZAutoRefCount<cITSProductRoofPattern> LastPattern() const
    {
        cRZAutoRefCount<cITSProductRoofPattern> pattern;
        cTSProductRoofPatternParser *const parser = Parser();
        parser->GetProductAt(parser->GetProductCount() - 1, cITSProductRoofPattern::kIid, pattern.AsPPVoid());
        return pattern;
    }
    void SetTexture(cIArguments *arguments, void (cITSProductRoofPattern::*set)(const char *)) const
    {
        const char *const *const words = arguments->PositionalExactly(1);
        (LastPattern().Get()->*set)(words[0]);
    }
};

class cRoofPatternIDCommand : public cRoofPatternCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc1dc54
    {
        const char *const *const words = arguments->PositionalExactly(1);
        const cRZAutoRefCount<cTSProductRoofPattern> pattern(new cTSProductRoofPattern);
        pattern->SetRoofPatternId(Parser()->EvalUint(words[0]));
        // DEVIATION(ub-fix): 0xc1dd3d gives the number itself to the error's "%s", which reads its text from that address;
        // here it is the script's word.
        if (!Parser()->AddProduct(pattern.Get())) {
            throw nGZCommandParser::cError("Same roof ID \"%s\" used twice in the same roof product file.\n", words[0]);
        }
    }
    const char *GetName() override { return "roofPattern"; } // 0xc1e14f
};

class cRoofTopPatternCommand : public cRoofPatternCommand {
public:
    void Execute(cIArguments *arguments) override { SetTexture(arguments, &cITSProductRoofPattern::SetTopTexture); } // 0xc1dddd
    const char *GetName() override { return "rooftop"; } // 0xc1e15b
};

class cRoofTopBumpPatternCommand : public cRoofPatternCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc1dd68
    {
        SetTexture(arguments, &cITSProductRoofPattern::SetTopBumpTexture);
    }
    const char *GetName() override { return "rooftopbump"; } // 0xc1e155
};

class cRoofUnderPatternCommand : public cRoofPatternCommand {
public:
    void Execute(cIArguments *arguments) override { SetTexture(arguments, &cITSProductRoofPattern::SetUnderTexture); } // 0xc1dec7
    const char *GetName() override { return "roofunder"; } // 0xc1e167
};

class cRoofEdgesPatternCommand : public cRoofPatternCommand {
public:
    void Execute(cIArguments *arguments) override { SetTexture(arguments, &cITSProductRoofPattern::SetEdgesTexture); } // 0xc1dbdf
    const char *GetName() override { return "roofedges"; } // 0xc1e149
};

class cRoofTrimPatternCommand : public cRoofPatternCommand {
public:
    void Execute(cIArguments *arguments) override { SetTexture(arguments, &cITSProductRoofPattern::SetTrimTexture); } // 0xc1de52
    const char *GetName() override { return "rooftrim"; } // 0xc1e161
};

class cMayUseBumpCommand : public cRoofPatternCommand {
public:
    void Execute(cIArguments *arguments) override // 0xc1db50
    {
        const char *const *const words = arguments->PositionalExactly(1);
        const auto pattern = LastPattern();
        pattern->SetMayUseBump(Parser()->EvalBool(words[0]));
    }
    const char *GetName() override { return "mayUseBump"; } // 0xc1e143
};

// ---- the command of user tool proxies: it runs in a cTSProductUserToolProxyParser ----

class cUserToolClassIDCommand : public gzcmd::cCommandT {
public:
    void Execute(cIArguments *arguments) override // 0xc1e280
    {
        const char *const *const words = arguments->PositionalExactly(1);
        const cRZAutoRefCount<cTSProductUserToolProxy> proxy(new cTSProductUserToolProxy);
        proxy->SetUserToolClassId(hexparse::ParseHex32(words[0]));
        // DEVIATION(ub-fix): 0xc1e35d gives the number itself to the error's "%s", as 0xc1dd3d does.
        if (!static_cast<cTSProductUserToolProxyParser *>(mState)->AddProduct(proxy.Get())) {
            throw nGZCommandParser::cError(
                "Same user tool class ID \"%s\" used twice in the same user tool proxy product file.\n", words[0]);
        }
    }
    const char *GetName() override { return "userToolProxy"; } // 0xc1e5cc
};

} // namespace

// ---- cTSProductRoofPatternParser ----

cTSProductRoofPatternParser::cTSProductRoofPatternParser() {} // 0xc1da3d

cTSProductRoofPatternParser::~cTSProductRoofPatternParser() noexcept { cBaseParser::Shutdown(); } // 0xc1dad6

bool cTSProductRoofPatternParser::Initialise(uint8_t caseSensitive) // 0xc1df44
{
    cTSProductParser::Initialise(caseSensitive);
    RegisterCommand(new cRoofPatternIDCommand);
    RegisterCommand(new cRoofTopPatternCommand);
    RegisterCommand(new cRoofTopBumpPatternCommand);
    RegisterCommand(new cRoofUnderPatternCommand);
    RegisterCommand(new cRoofEdgesPatternCommand);
    RegisterCommand(new cRoofTrimPatternCommand);
    RegisterCommand(new cMayUseBumpCommand);
    return true;
}

// ---- cTSProductUserToolProxyParser ----

cTSProductUserToolProxyParser::cTSProductUserToolProxyParser() {} // 0xc1e16d

cTSProductUserToolProxyParser::~cTSProductUserToolProxyParser() noexcept { cBaseParser::Shutdown(); } // 0xc1e206

bool cTSProductUserToolProxyParser::HasProduct(cITSProduct *product) // 0xc1e47d
{
    cRZAutoRefCount<cITSProductUserToolProxy> candidate, other;
    product->QueryInterface(cITSProductUserToolProxy::kIid, candidate.AsPPVoid());
    const uint32_t classId = candidate->GetUserToolClassId();
    const int32_t count = GetProductCount();
    for (int32_t i = 0; i < count; ++i) {
        GetProductAt(i, cITSProductUserToolProxy::kIid, other.AsPPVoid());
        if (other && other->GetUserToolClassId() == classId) return true;
    }
    return false;
}

bool cTSProductUserToolProxyParser::HasDuplicateProducts() // 0xc1e388
{
    cRZAutoRefCount<cITSProductUserToolProxy> first, second;
    const int32_t count = GetProductCount();
    for (int32_t i = 0; i < count; ++i) {
        GetProductAt(i, cITSProductUserToolProxy::kIid, first.AsPPVoid());
        if (!first) continue;
        for (int32_t j = 0; j < count; ++j) {
            if (i == j) continue;
            GetProductAt(j, cITSProductUserToolProxy::kIid, second.AsPPVoid());
            if (!second) continue;
            const uint32_t classId = first->GetUserToolClassId();
            if (classId == second->GetUserToolClassId()) return true;
        }
    }
    return false;
}

bool cTSProductUserToolProxyParser::Initialise(uint8_t caseSensitive) // 0xc1e563
{
    cTSProductParser::Initialise(caseSensitive);
    RegisterCommand(new cUserToolClassIDCommand);
    return true;
}
