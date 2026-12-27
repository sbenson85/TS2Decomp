#include "hook/hooks.h"
#include "gz/CommandParser.h"

namespace {

// The material parser's fourteen expression functions (sg/MaterialParserFunctions.h) are in effect through
// cMaterialParser::Initialise, which builds them with our vtables: no rows.
const HookSpec kHooks[] = {
    {"nGZCommandParser_EnumTable_LookupToken", 0xaf6e60, 32, 0x223f33ca, MemberAddress(&nGZCommandParser::EnumTable::LookupToken)},
};

REGISTER_HOOKS(kHooks);

} // namespace
