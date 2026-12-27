// Eight classes registered by cTSSimCOMDirector. Each class's factory is its only builder, so every object carries our vtables
// and the slots are reached only through them; the one other hook is a helper the wage dialog calls too.
#include "hook/hooks.h"
#include "ts/BusinessLotQueries.h"
#include "ts/cTSBusinessExpenseReport.h"
#include "ts/cTSBusinessObject.h"
#include "ts/cTSMissingObject.h"
#include "ts/cTSNewNeighborhoodSpecification.h"
#include "ts/cTSShoppingCart.h"
#include "ts/cTSSimLoopProbe.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSBusinessObject_Create", 0x47db40, 32, 0x7ef2d403, reinterpret_cast<void *>(&cTSBusinessObject::Create)},
    {"cTSShoppingCart_Create", 0x47f9c0, 32, 0x699b98a9, reinterpret_cast<void *>(&cTSShoppingCart::Create)},
    {"cTSOCLShoppingCart_Create", 0x47f870, 32, 0xfcec5357, reinterpret_cast<void *>(&cTSOCLShoppingCart::Create)},
    {"cTSNewNeighborhoodSpecification_Create", 0x473de0, 32, 0xa7c57a46, reinterpret_cast<void *>(&cTSNewNeighborhoodSpecification::Create)},
    {"cTSMissingObject_Create", 0x4cbaf0, 32, 0xfb4b9922, reinterpret_cast<void *>(&cTSMissingObject::Create)},
    {"cTSSimLoopProbe_Create", 0x4de850, 32, 0xad8c6318, reinterpret_cast<void *>(&cTSSimLoopProbe::Create)},
    {"nTSBusiness_cExpenseReport_Create", 0x50cc80, 32, 0xb2b85790, reinterpret_cast<void *>(&nTSBusiness::cExpenseReport::Create)},
    {"GetWageFactors", 0x54d4b0, 32, 0xe0ecea2d, reinterpret_cast<void *>(&GetWageFactors)},
};
REGISTER_HOOKS(kHooks);

} // namespace
