#include "hook/hooks.h"
#include "gz/ParticleCommands.h"

namespace {

using MetaBlock = cMetaParticleEffectCommand;

void __fastcall MetaBlock_SetContext(MetaBlock *self, void *, nGZCommandParser::cIBaseParser *parser, void *state)
{
    self->MetaBlock::SetContext(parser, state);
}
void __fastcall MetaBlock_Execute(MetaBlock *self, void *, nGZCommandParser::cIArguments *args) { self->MetaBlock::Execute(args); }
void __fastcall MetaBlock_EndBlock(MetaBlock *self) { self->MetaBlock::EndBlock(); }
MetaBlock *__fastcall MetaBlock_DeletingDestructor(MetaBlock *self, void *, uint32_t flags)
{
    self->MetaBlock::~cMetaParticleEffectCommand();
    if (flags & 1) operator delete(self);
    return self;
}

// The commands, the blocks and their registrars have no rows: only our effects parser reaches them (db/status, in_effect
// callers). The metaParticles block's four are the exception, for tools/callers.py alone: it takes the letters e8 e9 of the tradeable
// rewards' alphabet (L"\x00e8\x00e9") for an address inside the block's original vtable, 0xe900c8, and so for a use of it.
const HookSpec kHooks[] = {
    {"cMetaParticleEffectCommand_SetContext", 0xbefd10, 32, 0xb31cd241, reinterpret_cast<void *>(&MetaBlock_SetContext)},
    {"cMetaParticleEffectCommand_Execute", 0xbed9e0, 32, 0x42670587, reinterpret_cast<void *>(&MetaBlock_Execute)},
    {"cMetaParticleEffectCommand_EndBlock", 0xbefbc0, 32, 0x5b12cbbe, reinterpret_cast<void *>(&MetaBlock_EndBlock)},
    {"cMetaParticleEffectCommand_DeletingDestructor", 0xbed360, 32, 0xe86db315,
     reinterpret_cast<void *>(&MetaBlock_DeletingDestructor)},
};
REGISTER_HOOKS(kHooks);

} // namespace
