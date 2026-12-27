#include "cas/cTSCASCheats.h"

#include "cas/cITSCASBodyPartSystem.h"
#include "gz/cArguments.h"
#include "rz/ServiceGetters.h"

namespace nTSCASCore {

namespace {

constexpr uint32_t kAllFaceData = 0x1f; // every part of ClearData

cITSCASBodyPartSystem *BodyPartSystem()
{
    return CachedService<cITSCASBodyPartSystem, ts2_rva_10faf70, 0xeb7d6513, 0xcb7d64f8>();
}

} // namespace

void cBlendLimitCheat::Execute(nGZCommandParser::cIArguments *args)
{
    cITSCASBodyPartSystem *const system = BodyPartSystem();
    if (args->HasSwitch("on")) {
        system->StoreByte129(1);
    } else if (args->HasSwitch("off")) {
        system->StoreByte129(0);
    }
}

const char *cBlendLimitCheat::GetName() { return "faceBlendLimits"; }
const char *cBlendLimitCheat::GetHelp(uint32_t)
{
    // DEVIATION(prose): 0xceab80 our wording
    return "[-on|-off]: whether a blended face has to stay in proportion";
}

void cPurgeFaceSystemMemoryCheat::Execute(nGZCommandParser::cIArguments *) { BodyPartSystem()->ClearData(kAllFaceData); }

const char *cPurgeFaceSystemMemoryCheat::GetName() { return "purgeFaceSystemMemory"; }
const char *cPurgeFaceSystemMemoryCheat::GetHelp(uint32_t)
{
    // DEVIATION(prose): 0xceab90 our wording
    return "Drops every face shape loaded so far; each is read again when needed.";
}

} // namespace nTSCASCore
