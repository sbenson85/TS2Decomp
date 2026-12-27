// The light attribute commands (lane 261108h, scenegraph LG3). See src/sg/LightAttributeCommands.h.
#include "sg/LightAttributeCommands.h"

#include "gz/cArguments.h"
#include "sg/cLightSettings.h"
#include "sg/cLightingParserState.h"

#include <cstring>
#include <string.h> // _stricmp

namespace cp = nGZCommandParser;

namespace nTSSG {

cLightingParserState *cLightAttribOverrideCommand::State() const { return static_cast<cLightingParserState *>(mState); }
cLightingParserState *cLightAttributeCommand::State() const { return static_cast<cLightingParserState *>(mState); }
cLightingParserState *cLightAttributesCommand::State() const { return static_cast<cLightingParserState *>(mState); }

void cLightAttribOverrideCommand::Execute(cp::cIArguments *args)
{
    const char *const *argv = args->PositionalExactly(3);
    std::string settings(mParser->GetNamespacePath());
    settings.append(argv[0], std::strlen(argv[0]));
    State()->mSettings->ParseAttribute(mParser, settings.c_str(), argv[1], argv[2]);
}

const char *cLightAttribOverrideCommand::GetName() { return "lightAttribOverride"; }

void cLightAttributeCommand::Execute(cp::cIArguments *args)
{
    const char *const *argv = args->PositionalExactly(2);
    State()->mSettings->ParseAttribute(mParser, State()->mText.mString.c_str(), argv[0], argv[1]);
}

const char *cLightAttributeCommand::GetName() { return "attribute"; }

void cLightAttributesCommand::SetContext(cp::cIBaseParser *parser, void *state)
{
    cBlockCommandT::SetContext(parser, state);
    AddCommand(new cLightAttributeCommand);
}

void cLightAttributesCommand::Execute(cp::cIArguments *args)
{
    uint32_t count;
    const char *const *argv = args->Positional(&count, 1, 3);
    std::string &settings = State()->mText.mString;
    const char *path = mParser->GetNamespacePath();
    settings.assign(path, std::strlen(path));
    settings.append(argv[0], std::strlen(argv[0]));
    if (static_cast<int32_t>(count) > 1) {
        if (_stricmp(argv[1], ":") != 0) throw cp::cError("Expecting ':'");
        if (static_cast<int32_t>(count) < 3) throw cp::cError("Expecting light settings name");
        State()->mSettings->CopySettings(argv[2], settings.c_str());
    }
    mParser->PushOpenBlock(this);
}

const char *cLightAttributesCommand::GetName() { return "lightAttributes"; }

} // namespace nTSSG
