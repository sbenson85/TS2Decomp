#pragma once
// The commands of the log configuration file (logFile, logFilter, ... : nGZCommandParser::cGZLogParser registers them).
// Each asks the log service (nGZLog::cIService) of the parser's state for one thing. The game's classes derive from
// cCommandT<cGZLogParserState>. The names, arguments and errors are the command language's own.
//
// Real C++ classes with the compiler's tables: 0xcaf620 (RegisterCommands, hooked) is the only place the game builds
// them. RVAs are 1.18.0.187.
#include "gz/CommandBase.h"
#include "gz/cGZLogParser.h"

#include <cstdint>

// A command working on the log parser's state (0x10 bytes).
class cLogCheat : public gzcmd::cCommand {
public:
    using cIArguments = nGZCommandParser::cIArguments;
    using cIBaseParser = nGZCommandParser::cIBaseParser;

    void SetContext(cIBaseParser *parser, void *state) override; // 3: 0x369510 (folded)
    ~cLogCheat() override = default;                             // 9: 0x247a60 (folded)

protected:
    // The level called `name`; throws cError for a name the service doesn't know.
    int32_t ParseLevel(const char *name) const;
    nGZLog::cIService *LogService() const { return mState->mLogService; }

    nGZCommandParser::cGZLogParserState *mState = nullptr; // +0xc
};
static_assert(sizeof(cLogCheat) == 0x10, "cLogCheat layout");

// logFile reporter file: a file that takes the records, unless the service has a reporter of that name.
class cLogFileCheat : public cLogCheat {
public:
    void Execute(cIArguments *args) override;    // 4: 0xcace90
    const char *GetName() override;              // 5: 0xcaf3a0
    const char *GetHelp(uint32_t index) override; // 6: 0xcac6e0
};

// logFilter name: a new filter.
class cLogFilterCheat : public cLogCheat {
public:
    void Execute(cIArguments *args) override;    // 4: 0xcad100
    const char *GetName() override;              // 5: 0xcaf3b0
    const char *GetHelp(uint32_t index) override; // 6: 0xcac6f0
};

// logFilterLevel filter group level: the level a filter takes a group's records from.
class cLogFilterLevelCheat : public cLogCheat {
public:
    void Execute(cIArguments *args) override;    // 4: 0xcad120
    const char *GetName() override;              // 5: 0xcaf3c0
    const char *GetHelp(uint32_t index) override; // 6: 0xcac700
};

// logFormatter name: a new formatter.
class cLogFormatterCheat : public cLogCheat {
public:
    void Execute(cIArguments *args) override;    // 4: 0xcad190
    const char *GetName() override;              // 5: 0xcaf3d0
    const char *GetHelp(uint32_t index) override; // 6: 0xcac710
};

// logFormatterPreset formatter preset level: the preset a formatter writes a level's records with.
class cLogFormatterPresetCheat : public cLogCheat {
public:
    void Execute(cIArguments *args) override;    // 4: 0xcad1b0
    const char *GetName() override;              // 5: 0xcaf3e0
    const char *GetHelp(uint32_t index) override; // 6: 0xcac720
};

// logPreset name tokens: a preset, the tokens a record is written as.
class cLogPresetCheat : public cLogCheat {
public:
    void Execute(cIArguments *args) override;    // 4: 0xcad220
    const char *GetName() override;              // 5: 0xcaf3f0
    const char *GetHelp(uint32_t index) override; // 6: 0xcac730
};

// logServiceLevel level: the level the whole service takes records from.
class cLogServiceLevelCheat : public cLogCheat {
public:
    void Execute(cIArguments *args) override;    // 4: 0xcad500
    const char *GetName() override;              // 5: 0xcaf420
    const char *GetHelp(uint32_t index) override; // 6: 0xcac760
};

// logReporterLevel reporter group level: the same as logFilterLevel, for the filter of a reporter.
class cLogReporterLevelCheat : public cLogCheat {
public:
    void Execute(cIArguments *args) override;    // 4: 0xcad250
    const char *GetName() override;              // 5: 0xcaf400
    const char *GetHelp(uint32_t index) override; // 6: 0xcac740
};

// logReporterProp reporter: whether the reporter is on, its filter and formatter, how often it flushes and whether it
// writes at once.
class cLogReporterPropCheat : public cLogCheat {
public:
    void Execute(cIArguments *args) override;    // 4: 0xcad2c0
    const char *GetName() override;              // 5: 0xcaf410
    const char *GetHelp(uint32_t index) override; // 6: 0xcac750
};

// logSettings file: the service's configuration written to a file.
class cLogSettingsCheat : public cLogCheat {
public:
    void Execute(cIArguments *args) override;    // 4: 0xcad560
    const char *GetName() override;              // 5: 0xcaf430
    const char *GetHelp(uint32_t index) override; // 6: 0xcac770
};

// logWindow reporter: a window that shows the records, in place of the reporter of that name. Does nothing without the
// window service.
class cLogWindowCheat : public cLogCheat {
public:
    void Execute(cIArguments *args) override;    // 4: 0xcad740
    const char *GetName() override;              // 5: 0xcaf440
    const char *GetHelp(uint32_t index) override; // 6: 0xcac780
};
