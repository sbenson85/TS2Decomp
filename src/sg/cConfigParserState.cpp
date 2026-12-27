// nTSSG::cConfigParserState and its four commands (lane 261126n). See sg/cConfigParserState.h.
#include "sg/cConfigParserState.h"

#include "gz/cArguments.h"
#include "gz/cBaseParser.h"
#include "rz/cRZString.h"

#include <cstring>
#include <new>

namespace cp = nGZCommandParser;

// The compiler's constructor and destructor for the hook table.
#pragma comment(linker, "/alternatename:_AN_cConfigParserState_Constructor=??0cConfigParserState@nTSSG@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cConfigParserState_Destructor=??1cConfigParserState@nTSSG@@UAE@XZ")

namespace {

// A local cRZString destroyed when it goes out of scope, also when a call made with it throws (the original's frames
// unwind theirs). Raw storage (the union): Construct and Destruct are the string's whole life, as in the game's frames.
struct ScopedString {
    union {
        cRZString text;
    };
    ScopedString() { text.Construct(); }
    explicit ScopedString(const char *word) { text.Construct(word); }
    ~ScopedString() { text.Destruct(); }
    ScopedString(const ScopedString &) = delete;
    ScopedString &operator=(const ScopedString &) = delete;
};

// A command's one word appended to its list: a cRZString of it, copied into the list, then destroyed.
void AppendWord(cRZStringVector &list, cp::cIArguments *args)
{
    const char *const word = args->PositionalExactly(1)[0];
    ScopedString local(word);
    list.PushBackAny(local.text);
}

} // namespace

namespace nTSSG {

// ---- the state -------------------------------------------------------------------------------------------------------

cConfigParserState::cConfigParserState() = default;

cConfigParserState::~cConfigParserState()
{
    mPrecompositeUsers.Tidy();
    mPreloadSkins.Tidy();
    mPreloadTextures.Tidy();
    mPreloadAnims.Tidy();
}

void cConfigParserState::SetLot(int32_t lot) { mLot = lot; }
int32_t cConfigParserState::GetLot() const { return mLot; }

bool cConfigParserState::QueryInterface(uint32_t iid, void **out)
{
    if (iid != kIID) return cBaseParser::QueryInterface(iid, out);
    *out = this;
    AddRef();
    return true;
}

bool cConfigParserState::Initialise(uint8_t caseSensitive)
{
    cBaseParser::Initialise(caseSensitive); // the result is not looked at
    SetVersionRange(1, 1);
    RegisterCommand(new cPreloadAnimCommand);
    RegisterCommand(new cPreloadTextureCommand);
    RegisterCommand(new cPreloadSkinCommand);
    RegisterCommand(new cPreCompositeSkinsForUserCommand);
    return true;
}

void cConfigParserState::Reset()
{
    cBaseParser::Reset();
    mPreloadAnims.Clear();
    mPreloadTextures.Clear();
    mPreloadSkins.Clear();
    mPrecompositeUsers.Clear();
}

const char *cConfigParserState::FindVariable(const char *name)
{
    ScopedString lotName;
    lotName.text.Sprintf("Lot%d:%s", mLot, name);
    const char *value = cBaseParser::FindVariable(lotName.text.ToChar());
    if (!value) value = cBaseParser::FindVariable(name);
    return value;
}

// ---- the commands --------------------------------------------------------------------------------------------------------

void cPreloadAnimCommand::Execute(cp::cIArguments *args) { AppendWord(State()->mPreloadAnims, args); }
const char *cPreloadAnimCommand::GetName() { return "preloadAnim"; }

void cPreloadTextureCommand::Execute(cp::cIArguments *args) { AppendWord(State()->mPreloadTextures, args); }
const char *cPreloadTextureCommand::GetName() { return "preloadTexture"; }

void cPreloadSkinCommand::Execute(cp::cIArguments *args) { AppendWord(State()->mPreloadSkins, args); }
const char *cPreloadSkinCommand::GetName() { return "preloadSkin"; }

void cPreCompositeSkinsForUserCommand::Execute(cp::cIArguments *args) { AppendWord(State()->mPrecompositeUsers, args); }
const char *cPreCompositeSkinsForUserCommand::GetName() { return "precompositeUser"; }

} // namespace nTSSG
