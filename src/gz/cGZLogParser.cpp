#include "gz/cGZLogParser.h"

#include "gz/LogCheats.h"

#include <new>

namespace nGZCommandParser {

void cGZLogParser::SetParser(cBaseParser *parser)
{
    cBaseParser *previous = mParser;
    if (parser == previous) return;
    if (parser) parser->AddRef();
    mParser = parser;
    if (previous) previous->Release();
}

cGZLogParser::cGZLogParser() : mParser(nullptr)
{
    mState = new cGZLogParserState;
    SetParser(new cBaseParser);
    mParser->Initialise(0);
    mParser->SetContextState(mState);
    RegisterCommands(mParser);
}

cGZLogParser::~cGZLogParser()
{
    mParser->Shutdown();
    if (cBaseParser *parser = mParser) {
        mParser = nullptr;
        parser->Release();
    }
    delete mState;
}

void cGZLogParser::RegisterCommands(cIBaseParser *parser)
{
    parser->SetContextState(mState);
    parser->RegisterCommand(new cLogFileCheat);
    parser->RegisterCommand(new cLogFilterCheat);
    parser->RegisterCommand(new cLogFilterLevelCheat);
    parser->RegisterCommand(new cLogFormatterCheat);
    parser->RegisterCommand(new cLogFormatterPresetCheat);
    parser->RegisterCommand(new cLogPresetCheat);
    parser->RegisterCommand(new cLogServiceLevelCheat);
    parser->RegisterCommand(new cLogReporterLevelCheat);
    parser->RegisterCommand(new cLogReporterPropCheat);
    parser->RegisterCommand(new cLogSettingsCheat);
    parser->RegisterCommand(new cLogWindowCheat);
    parser->SetContextState(nullptr);
}

cGZLogParser *__fastcall cGZLogParserAdapters::Construct(void *memory, void *) { return ::new (memory) cGZLogParser; }

void __fastcall cGZLogParserAdapters::Destruct(cGZLogParser *self, void *) { self->~cGZLogParser(); }

} // namespace nGZCommandParser
