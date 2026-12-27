// The command parser's command bases (lanes 261128e, 261202c). Layout and slots: src/gz/CommandBase.h.
#include "gz/CommandBase.h"

#include "gz/cBaseParser.h"

#include <cstring>
#include <new>
#include <vector>

// Our tables and the constructors / destructors under C names (the header's externs).
#pragma comment(linker, "/alternatename:_ts2_gzcmd_cCommand_vftable=??_7cCommand@gzcmd@@6B@")
#pragma comment(linker, "/alternatename:_ts2_gzcmd_cBlockCommand_vftable=??_7cBlockCommand@gzcmd@@6B@")
#pragma comment(linker, "/alternatename:_ts2_gzcmd_cMetaCommand_vftable=??_7cMetaCommand@gzcmd@@6B@")
#pragma comment(linker, "/alternatename:_gzcmd_cCommand_Constructor=??0cCommand@gzcmd@@QAE@XZ")
#pragma comment(linker, "/alternatename:_gzcmd_cCommand_Destructor=??1cCommand@gzcmd@@UAE@XZ")
#pragma comment(linker, "/alternatename:_gzcmd_cBlockCommand_Constructor=??0cBlockCommand@gzcmd@@QAE@XZ")
#pragma comment(linker, "/alternatename:_gzcmd_cBlockCommand_Destructor=??1cBlockCommand@gzcmd@@UAE@XZ")
#pragma comment(linker, "/alternatename:_gzcmd_cMetaCommand_Constructor=??0cMetaCommand@gzcmd@@QAE@XZ")
#pragma comment(linker, "/alternatename:_gzcmd_cMetaCommand_Destructor=??1cMetaCommand@gzcmd@@UAE@XZ")

namespace gzcmd {

using nGZCommandParser::cState;
using nGZCommandParser::CommandNode;
using nGZCommandParser::InsertResult;
using nGZCommandParser::KeyView;

namespace {

// The state a command is given is the cState of the parser it runs in (cBaseParser's at +4); null stays null.
cBaseParser *ParserOfState(void *state)
{
    return static_cast<cBaseParser *>(static_cast<cState *>(state));
}

} // namespace

// ---- cCommand ---------------------------------------------------------------------------------------------------------

// 0xaf7820
cCommand::cCommand() = default;

// 0xaf7990
cCommand::~cCommand() = default;

// 0xaf7c30: the command for its own id and cIGZUnknown's (counted through slot 1); false without an out pointer, and
// *out left as it was for any other id.
bool cCommand::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid != 1 && iid != cICommand::kIid) return false;
    *out = static_cast<cICommand *>(this);
    AddRef();
    return true;
}

uint32_t cCommand::AddRef() { return ++mRefCount; }

uint32_t cCommand::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

void cCommand::SetContext(cIBaseParser *parser, void *) { mParser = parser; }

const char *cCommand::GetHelp(uint32_t) { return nullptr; }

bool cCommand::ChecksSwitches() { return false; }

uint32_t cCommand::GetLevelOffset() { return 0; }

// 0x24c810: the base's, then the parser the state belongs to.
void cCommandT::SetContext(cIBaseParser *parser, void *state)
{
    cCommand::SetContext(parser, state);
    mState = ParserOfState(state);
}

// ---- cBlockCommand ----------------------------------------------------------------------------------------------------

// 0xaf7750: an empty table (the node list's sentinel pointing at itself, 8 buckets of two list pointers that all point
// at the sentinel, a load limit of 1.0) and an empty pool: the members' constructors.
cBlockCommand::cBlockCommand() {}

// 0xaf7970: the members' destructors, the pool, then the table (each command released).
cBlockCommand::~cBlockCommand() {}

// 0xaf7c00
bool cBlockCommand::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid != 1 && iid != cICommand::kIid && iid != cIBlockCommand::kIid) return false;
    *out = static_cast<cIBlockCommand *>(this);
    AddRef();
    return true;
}

uint32_t cBlockCommand::AddRef() { return ++mRefCount; }

uint32_t cBlockCommand::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

// 0xaf7bd0
void cBlockCommand::SetContext(cIBaseParser *parser, void *state)
{
    mValue = state;
    mParser = parser;
    mCaseSensitive = parser->IsCaseSensitive();
}

const char *cBlockCommand::GetHelp(uint32_t) { return nullptr; }

bool cBlockCommand::ChecksSwitches() { return false; }

uint32_t cBlockCommand::GetLevelOffset() { return 0; }

void cBlockCommand::EndBlock() {}

// 0xaf7cd0
void cBlockCommand::AddCommand(cICommand *command)
{
    const char *const name = command->GetName();
    KeyView key{name, static_cast<uint32_t>(std::strlen(name))};
    if (mCaseSensitive == 0) {
        KeyView copy;
        mNames.Store(&copy, &key);
        key = copy;
        nGZCommandParser::FoldName(&key);
    }
    InsertResult inserted;
    mCommands.Insert(&inserted, &key);
    CommandNode *const node = inserted.node;
    cICommand *const previous = static_cast<cICommand *>(node->value);
    if (command != previous) {
        command->AddRef();
        node->value = command;
        if (previous) previous->Release();
    }
    command->SetContext(mParser, mValue);
}

// 0xaf7a90
cICommand *cBlockCommand::FindCommand(const char *name, uint32_t length)
{
    return nGZCommandParser::LookupCommand(mCommands, name, length, mCaseSensitive == 0);
}

// 0x2c3c40: the base's, then the parser the state belongs to.
void cBlockCommandT::SetContext(cIBaseParser *parser, void *state)
{
    cBlockCommand::SetContext(parser, state);
    mState = ParserOfState(state);
}

// ---- cMetaCommand -----------------------------------------------------------------------------------------------------

// 0xaf7860
cMetaCommand::cMetaCommand() = default;

// 0xaf79b0
cMetaCommand::~cMetaCommand() = default;

// 0xaf7ca0: the command for cIGZUnknown's, cICommand's and cIMetaCommand's ids (counted through slot 1).
bool cMetaCommand::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid != 1 && iid != cICommand::kIid && iid != nGZCommandParser::cIMetaCommand::kIid) return false;
    *out = static_cast<nGZCommandParser::cIMetaCommand *>(this);
    AddRef();
    return true;
}

uint32_t cMetaCommand::AddRef() { return ++mRefCount; }

uint32_t cMetaCommand::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

void cMetaCommand::SetContext(cIBaseParser *, void *) {}

const char *cMetaCommand::GetHelp(uint32_t) { return nullptr; }

bool cMetaCommand::ChecksSwitches() { return false; }

uint32_t cMetaCommand::GetLevelOffset() { return 0; }

// 0x24c860: the base's (nothing), then the parser the state belongs to.
void cMetaCommandT::SetContext(cIBaseParser *parser, void *state)
{
    cMetaCommand::SetContext(parser, state);
    mState = ParserOfState(state);
}

// ---- the hook rows' entry points ----------------------------------------------------------------------------------------

cCommand *__fastcall cCommandAdapters::DeletingDestructor(cCommand *self, void *, uint32_t flags)
{
    self->cCommand::~cCommand();
    if (flags & 1) ::operator delete(self, sizeof(cCommand));
    return self;
}

bool __fastcall cCommandAdapters::QueryInterface(cCommand *self, void *, uint32_t iid, void **out)
{
    return self->cCommand::QueryInterface(iid, out);
}

uint32_t __fastcall cCommandAdapters::Release(cCommand *self, void *)
{
    return self->cCommand::Release();
}

cBlockCommand *__fastcall cBlockCommandAdapters::DeletingDestructor(cBlockCommand *self, void *, uint32_t flags)
{
    self->cBlockCommand::~cBlockCommand();
    if (flags & 1) ::operator delete(self, sizeof(cBlockCommand));
    return self;
}

bool __fastcall cBlockCommandAdapters::QueryInterface(cBlockCommand *self, void *, uint32_t iid, void **out)
{
    return self->cBlockCommand::QueryInterface(iid, out);
}

void __fastcall cBlockCommandAdapters::SetContext(cBlockCommand *self, void *, cIBaseParser *parser, void *state)
{
    self->cBlockCommand::SetContext(parser, state);
}

void __fastcall cBlockCommandAdapters::AddCommand(cBlockCommand *self, void *, cICommand *command)
{
    self->cBlockCommand::AddCommand(command);
}

cICommand *__fastcall cBlockCommandAdapters::FindCommand(cBlockCommand *self, void *, const char *name, uint32_t length)
{
    return self->cBlockCommand::FindCommand(name, length);
}

cMetaCommand *__fastcall cMetaCommandAdapters::DeletingDestructor(cMetaCommand *self, void *, uint32_t flags)
{
    self->cMetaCommand::~cMetaCommand();
    if (flags & 1) ::operator delete(self, sizeof(cMetaCommand));
    return self;
}

bool __fastcall cMetaCommandAdapters::QueryInterface(cMetaCommand *self, void *, uint32_t iid, void **out)
{
    return self->cMetaCommand::QueryInterface(iid, out);
}

} // namespace gzcmd
