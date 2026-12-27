#include "hook/hooks.h"

#include "ts/cTSLuaBinding.h"
#include "ts/cTSSimulatorLuaScriptParser.h"

namespace {

using RegisterLuaClass = void(__cdecl *)(lua_State *, lua_CFunction, const char *, const nTSLua::ClassMember *, uint32_t);

// Everything else is reached from a parser the factory makes, or from here.
const HookSpec kHooks[] = {
    {"cTSSimulatorLuaScriptParser_Create", 0x4eddf0, 32, 0x14a02607, &cTSSimulatorLuaScriptParser::Create},
    {"nTSLua_RegisterLuaClass", 0xb659c0, 32, 0x2d336169, static_cast<RegisterLuaClass>(&nTSLua::RegisterLuaClass)},
};
REGISTER_HOOKS(kHooks);

} // namespace
