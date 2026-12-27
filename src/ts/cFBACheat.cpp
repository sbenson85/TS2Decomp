#include "ts/cFBACheat.h"

#include "gz/cArguments.h"
#include "gz/cIBaseParser.h"

#include <new>

cFBACheat *__cdecl cFBACheat::Create()
{
    return new (std::nothrow) cFBACheat;
}

uint8_t &cFBACheat::UseExperimental()
{
    return ts2_rva_1014414;
}

void cFBACheat::Execute(nGZCommandParser::cIArguments *args)
{
    const char *const *const positional = args->PositionalExactly(1);
    auto *const parser = static_cast<nGZCommandParser::cIBaseParser *>(GetParser());
    UseExperimental() = parser->EvalInt(positional[0]) == 2 ? 1u : 0u;
}

const char *cFBACheat::GetName()
{
    return "FBA";
}

// DEVIATION(prose): 0x514fb0 our wording
const char *cFBACheat::GetDescription()
{
    return "[FBA (1-2)] Picks how Find Best Action runs: 1 the standard way, "
           "2 the experimental one.";
}
