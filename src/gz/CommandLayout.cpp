// INTERIM: the command bases' layouts run the real bases' bodies (gz/CommandLayout.h).
#include "gz/CommandLayout.h"

#include <new>

namespace nGZCommandParser {

namespace {

using Constructor = void *(__thiscall *)(void *);

void *RunConstructor(const uint8_t &constructor, void *self)
{
    return reinterpret_cast<Constructor>(const_cast<uint8_t *>(&constructor))(self);
}

cIBaseParser *Parser(void *parser) { return static_cast<cIBaseParser *>(parser); }

} // namespace

// ---- cCommand ---------------------------------------------------------------------------------------------------------

cCommand *cCommand::Construct()
{
    RunConstructor(gzcmd_cCommand_Constructor, this);
    return this;
}

void cCommand::Destruct() { Command()->gzcmd::cCommand::~cCommand(); }

cCommand *cCommand::DeletingDestructor(uint32_t flags)
{
    return reinterpret_cast<cCommand *>(gzcmd::cCommandAdapters::DeletingDestructor(Command(), nullptr, flags));
}

bool cCommand::QueryInterface(uint32_t iid, void **out) { return Command()->gzcmd::cCommand::QueryInterface(iid, out); }

uint32_t cCommand::AddRef() { return Command()->gzcmd::cCommand::AddRef(); }

uint32_t cCommand::Release() { return Command()->gzcmd::cCommand::Release(); }

void cCommand::SetContext(void *parser, void *state) { Command()->gzcmd::cCommand::SetContext(Parser(parser), state); }

uint32_t cCommand::GetHelpDefault(uint32_t)
{
    // gzcmd::cCommand::GetHelp is a qualified non-virtual call that always returns nullptr (0x12e40: xor eax, eax; ret 4).
    return 0;
}

bool cCommand::ReturnsFalse() { return Command()->gzcmd::cCommand::ChecksSwitches(); }

uint32_t cCommand::ReturnsZero() { return Command()->gzcmd::cCommand::GetLevelOffset(); }

void cCommandT::SetContextAdjusted(void *parser, void *state)
{
    reinterpret_cast<gzcmd::cCommandT *>(this)->gzcmd::cCommandT::SetContext(Parser(parser), state);
}

cCommandT *cCommandT::DeletingDestructor(uint32_t flags)
{
    reinterpret_cast<gzcmd::cCommandT *>(this)->gzcmd::cCommandT::~cCommandT();
    if (flags & 1) ::operator delete(this, sizeof(cCommandT));
    return this;
}

// ---- cMetaCommand -----------------------------------------------------------------------------------------------------

cMetaCommand *cMetaCommand::Construct()
{
    RunConstructor(gzcmd_cMetaCommand_Constructor, this);
    return this;
}

void cMetaCommand::Destruct() { Command()->gzcmd::cMetaCommand::~cMetaCommand(); }

cMetaCommand *cMetaCommand::DeletingDestructor(uint32_t flags)
{
    return reinterpret_cast<cMetaCommand *>(gzcmd::cMetaCommandAdapters::DeletingDestructor(Command(), nullptr, flags));
}

bool cMetaCommand::QueryInterface(uint32_t iid, void **out)
{
    return Command()->gzcmd::cMetaCommand::QueryInterface(iid, out);
}

uint32_t cMetaCommand::AddRef() { return Command()->gzcmd::cMetaCommand::AddRef(); }

uint32_t cMetaCommand::Release() { return Command()->gzcmd::cMetaCommand::Release(); }

void cMetaCommand::SetContext(void *parser, void *state)
{
    Command()->gzcmd::cMetaCommand::SetContext(Parser(parser), state);
}

void cMetaCommandT::SetContextAdjusted(void *parser, void *state)
{
    reinterpret_cast<gzcmd::cMetaCommandT *>(this)->gzcmd::cMetaCommandT::SetContext(Parser(parser), state);
}

cMetaCommandT *cMetaCommandT::DeletingDestructor(uint32_t flags)
{
    reinterpret_cast<gzcmd::cMetaCommandT *>(this)->gzcmd::cMetaCommandT::~cMetaCommandT();
    if (flags & 1) ::operator delete(this, sizeof(cMetaCommandT));
    return this;
}

// ---- cBlockCommand ----------------------------------------------------------------------------------------------------

cBlockCommandBase *cBlockCommandBase::Construct()
{
    RunConstructor(gzcmd_cBlockCommand_Constructor, this);
    return this;
}

bool cBlockCommandBase::QueryInterface(uint32_t iid, void **out)
{
    return Command()->gzcmd::cBlockCommand::QueryInterface(iid, out);
}

uint32_t cBlockCommandBase::AddRef() { return Command()->gzcmd::cBlockCommand::AddRef(); }

uint32_t cBlockCommandBase::Release() { return Command()->gzcmd::cBlockCommand::Release(); }

void cBlockCommandBase::SetContext(void *parser, void *state)
{
    Command()->gzcmd::cBlockCommand::SetContext(Parser(parser), state);
}

void cBlockCommandBase::EndBlock() { Command()->gzcmd::cBlockCommand::EndBlock(); }

void cBlockCommandBase::AddCommand(void *command)
{
    Command()->gzcmd::cBlockCommand::AddCommand(static_cast<cICommand *>(command));
}

void *cBlockCommandBase::FindCommand(const char *name, uint32_t length)
{
    return Command()->gzcmd::cBlockCommand::FindCommand(name, length);
}

void cBlockCommandBase::Destruct() { Command()->gzcmd::cBlockCommand::~cBlockCommand(); }

cBlockCommandBase *cBlockCommandBase::DeletingDestructor(uint32_t flags)
{
    return reinterpret_cast<cBlockCommandBase *>(gzcmd::cBlockCommandAdapters::DeletingDestructor(Command(), nullptr, flags));
}

void cBlockCommandT::SetContextAdjusted(void *parser, void *state)
{
    reinterpret_cast<gzcmd::cBlockCommandT *>(this)->gzcmd::cBlockCommandT::SetContext(Parser(parser), state);
}

cBlockCommandT *cBlockCommandT::DeletingDestructor(uint32_t flags)
{
    reinterpret_cast<gzcmd::cBlockCommandT *>(this)->gzcmd::cBlockCommandT::~cBlockCommandT();
    if (flags & 1) ::operator delete(this, sizeof(cBlockCommandT));
    return this;
}

} // namespace nGZCommandParser
