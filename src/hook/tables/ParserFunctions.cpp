#include "hook/hooks.h"
#include "gz/ExpressionFunctionBase.h"
#include "gz/ParserFunctions.h"
#include "gz/PropCommands.h"

namespace {

const HookSpec kHooks[] = {
    {"nGZCommandParser_cMinVersionFunction_vf0", 0xafeeb0, 32, 0xfbe2ba9d, reinterpret_cast<void *>(&nGZCommandParser::ParserFunctionAdapters::Evaluate<nGZCommandParser::cMinVersionFunction>)},
    {"nGZCommandParser_cMinVersionFunction_vf4_5", 0xb03cf0, 6, 0x10fce8ca, reinterpret_cast<void *>(&nGZCommandParser::ParserFunctionAdapters::GetName<nGZCommandParser::cMinVersionFunction>)},
    {"nGZCommandParser_cMinVersionFunction_vf4_6", 0xaff750, 8, 0x7c1392ca, reinterpret_cast<void *>(&nGZCommandParser::ParserFunctionAdapters::GetHelp<nGZCommandParser::cMinVersionFunction>)},
    {"nGZCommandParser_cMaxVersionFunction_vf0", 0xafee50, 32, 0x4085801a, reinterpret_cast<void *>(&nGZCommandParser::ParserFunctionAdapters::Evaluate<nGZCommandParser::cMaxVersionFunction>)},
    {"nGZCommandParser_cMaxVersionFunction_vf4_5", 0xb03ce0, 6, 0x8cc60e7f, reinterpret_cast<void *>(&nGZCommandParser::ParserFunctionAdapters::GetName<nGZCommandParser::cMaxVersionFunction>)},
    {"nGZCommandParser_cMaxVersionFunction_vf4_6", 0xaff740, 8, 0xf8f9c1e9, reinterpret_cast<void *>(&nGZCommandParser::ParserFunctionAdapters::GetHelp<nGZCommandParser::cMaxVersionFunction>)},
    {"nGZCommandParser_cVarExistsFunction_vf0", 0xafef10, 32, 0x222599c4, reinterpret_cast<void *>(&nGZCommandParser::ParserFunctionAdapters::Evaluate<nGZCommandParser::cVarExistsFunction>)},
    {"nGZCommandParser_cVarExistsFunction_vf4_5", 0xb03df0, 6, 0x64f3769a, reinterpret_cast<void *>(&nGZCommandParser::ParserFunctionAdapters::GetName<nGZCommandParser::cVarExistsFunction>)},
    {"nGZCommandParser_cVarExistsFunction_vf4_6", 0xaff850, 8, 0x852ed77b, reinterpret_cast<void *>(&nGZCommandParser::ParserFunctionAdapters::GetHelp<nGZCommandParser::cVarExistsFunction>)},
    {"nGZCommandParser_cCommandExistsFunction_vf0", 0xafe850, 32, 0x222599c4, reinterpret_cast<void *>(&nGZCommandParser::ParserFunctionAdapters::Evaluate<nGZCommandParser::cCommandExistsFunction>)},
    {"nGZCommandParser_cCommandExistsFunction_vf4_5", 0xb03bb0, 6, 0x304bab1f, reinterpret_cast<void *>(&nGZCommandParser::ParserFunctionAdapters::GetName<nGZCommandParser::cCommandExistsFunction>)},
    {"nGZCommandParser_cCommandExistsFunction_vf4_6", 0xaff610, 8, 0xcff765b7, reinterpret_cast<void *>(&nGZCommandParser::ParserFunctionAdapters::GetHelp<nGZCommandParser::cCommandExistsFunction>)},
    {"nGZCommandParser_cDefinitionExistsFunction_vf0", 0xafe970, 32, 0x222599c4, reinterpret_cast<void *>(&nGZCommandParser::ParserFunctionAdapters::Evaluate<nGZCommandParser::cDefinitionExistsFunction>)},
    {"nGZCommandParser_cDefinitionExistsFunction_vf4_5", 0xb03c00, 6, 0xe937cbc6, reinterpret_cast<void *>(&nGZCommandParser::ParserFunctionAdapters::GetName<nGZCommandParser::cDefinitionExistsFunction>)},
    {"nGZCommandParser_cDefinitionExistsFunction_vf4_6", 0xaff660, 8, 0xad46cb33, reinterpret_cast<void *>(&nGZCommandParser::ParserFunctionAdapters::GetHelp<nGZCommandParser::cDefinitionExistsFunction>)},
    {"nGZCommandParser_cMatchFunction_vf0", 0xafeb90, 32, 0x3da199e1, reinterpret_cast<void *>(&nGZCommandParser::ParserFunctionAdapters::Evaluate<nGZCommandParser::cMatchFunction>)},
    {"nGZCommandParser_cMatchFunction_vf4_5", 0xb03cd0, 6, 0xb0e403b1, reinterpret_cast<void *>(&nGZCommandParser::ParserFunctionAdapters::GetName<nGZCommandParser::cMatchFunction>)},
    {"nGZCommandParser_cMatchFunction_vf4_6", 0xaff730, 8, 0x1731b7d5, reinterpret_cast<void *>(&nGZCommandParser::ParserFunctionAdapters::GetHelp<nGZCommandParser::cMatchFunction>)},
    {"cPropExistsFunction_vf0", 0xb3b1e0, 32, 0x5bfaffbf, reinterpret_cast<void *>(&nGZCommandParser::ParserFunctionAdapters::Evaluate<nGZCommandParser::cPropExistsFunction>)},
    {"cPropExistsFunction_vf4_5", 0xb3bb90, 6, 0x72c4bcfe, reinterpret_cast<void *>(&nGZCommandParser::ParserFunctionAdapters::GetName<nGZCommandParser::cPropExistsFunction>)},
    {"cPropExistsFunction_vf4_6", 0xb3b520, 8, 0x30b37ddd, reinterpret_cast<void *>(&nGZCommandParser::ParserFunctionAdapters::GetHelp<nGZCommandParser::cPropExistsFunction>)},
    {"nGZCommandParser_ExpressionEvaluator_ReadName", 0xb0a600, 32, 0x2c0f5d0f, reinterpret_cast<void *>(&nGZCommandParser::ParserFunctionsAdapters::ReadName)},
    {"nGZCommandParser_cExpressionFunction_Destruct", 0xaf79a0, 14, 0xd449fd68, reinterpret_cast<void *>(&gzexpr::cExpressionFunctionAdapters::Destruct)},
    {"nGZCommandParser_RegisterPropCommands", 0xb3bc40, 32, 0xd9b485b1, reinterpret_cast<void *>(&nGZCommandParser::RegisterPropCommands)},
};
REGISTER_HOOKS(kHooks);

} // namespace
