#include "gz/LogCheats.h"

#include "app/IniFile.h"
#include "gz/CommandParser.h"
#include "gz/cArguments.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/RZFileStreams.h"
#include "rz/cRZString.h"
#include "rz/nGZLogInterfaces.h"

using nGZCommandParser::cError;

namespace {

constexpr int32_t kUnknownLevel = -1; // cIService::ParseLevelName's answer

// `name` as a file of the log directory, unless it is a full path already.
void MakeAbsolute(cRZString &name, const std::string &directory)
{
    if (!inifile::IsCanonicalAbsolutePath(name.ToChar())) name.mString = directory + name.mString;
}

} // namespace

void cLogCheat::SetContext(cIBaseParser *parser, void *state)
{
    cCommand::SetContext(parser, state);
    mState = static_cast<nGZCommandParser::cGZLogParserState *>(state);
}

int32_t cLogCheat::ParseLevel(const char *name) const
{
    const int32_t level = LogService()->ParseLevelName(name);
    if (level == kUnknownLevel) throw cError("unknown log level %s", name);
    return level;
}

// ---- logFile ----

const char *cLogFileCheat::GetName() { return "logFile"; }

// ORIGINAL-BUG: the usage text names -timestampFilename; Execute reads -timestamp (0xcacf47).
const char *cLogFileCheat::GetHelp(uint32_t)
{
    // DEVIATION(prose): 0xcac6e0 our wording
    return "*reporterName filename [-timestampFilename bool] [-append bool] [-openOnFirstEntry bool] - sends the records to a file through a reporter of this name";
}

void cLogFileCheat::Execute(cIArguments *args)
{
    const char *const *words = args->PositionalExactly(2);
    const char *const reporter = words[0];
    cRZString file(words[1]);

    cRZAutoRefCount<nGZLog::cIOutputBackEnd> existing;
    if (LogService()->QueryOutput(reporter, existing.AsPPVoid())) return;

    bool timestamp = false, append = false, openOnFirstEntry = false;
    if (const char *const *value = args->TakeSwitchArgumentsExactly("timestamp", 1)) timestamp = mParser->EvalBool(value[0]);
    if (const char *const *value = args->TakeSwitchArgumentsExactly("append", 1)) append = mParser->EvalBool(value[0]);
    if (const char *const *value = args->TakeSwitchArgumentsExactly("openOnFirstEntry", 1))
        openOnFirstEntry = mParser->EvalBool(value[0]);

    if (timestamp) LogService()->TimestampedName(&file);
    MakeAbsolute(file, mState->mName);
    LogService()->AddFileOutput(reporter, file.ToChar(), append, openOnFirstEntry);
}

// ---- logFilter, logFilterLevel ----

const char *cLogFilterCheat::GetName() { return "logFilter"; }
const char *cLogFilterCheat::GetHelp(uint32_t)
{
    // DEVIATION(prose): 0xcac6f0 our wording
    return "*filterName - defines an empty filter under this name";
}

void cLogFilterCheat::Execute(cIArguments *args) { LogService()->AddFilter(args->PositionalExactly(1)[0]); }

const char *cLogFilterLevelCheat::GetName() { return "logFilterLevel"; }
const char *cLogFilterLevelCheat::GetHelp(uint32_t)
{
    // DEVIATION(prose): 0xcac700 our wording
    return "*filterName groupString level - makes the filter let through this group from the given level";
}

void cLogFilterLevelCheat::Execute(cIArguments *args)
{
    const char *const *words = args->PositionalExactly(3);
    const char *const filter = words[0], *const group = words[1];
    LogService()->SetFilterGroupLevel(filter, group, ParseLevel(words[2]));
}

// ---- logFormatter, logFormatterPreset, logPreset ----

const char *cLogFormatterCheat::GetName() { return "logFormatter"; }
const char *cLogFormatterCheat::GetHelp(uint32_t)
{
    // DEVIATION(prose): 0xcac710 our wording
    return "*formatterName - defines a formatter under this name";
}

void cLogFormatterCheat::Execute(cIArguments *args) { LogService()->AddFormatter(args->PositionalExactly(1)[0]); }

const char *cLogFormatterPresetCheat::GetName() { return "logFormatterPreset"; }
const char *cLogFormatterPresetCheat::GetHelp(uint32_t)
{
    // DEVIATION(prose): 0xcac720 our wording
    return "*formatterName presetName level - picks the preset that writes the records of one level";
}

void cLogFormatterPresetCheat::Execute(cIArguments *args)
{
    const char *const *words = args->PositionalExactly(3);
    const char *const formatter = words[0], *const preset = words[1];
    LogService()->SetFormatterFormat(formatter, ParseLevel(words[2]), preset);
}

const char *cLogPresetCheat::GetName() { return "logPreset"; }
const char *cLogPresetCheat::GetHelp(uint32_t)
{
    // DEVIATION(prose): 0xcac730 our wording
    return "*presetName presetTokens - names a sequence of tokens for formatters to use";
}

void cLogPresetCheat::Execute(cIArguments *args)
{
    const char *const *words = args->PositionalExactly(2);
    LogService()->AddAlias(words[0], words[1]);
}

// ---- logServiceLevel, logReporterLevel, logReporterProp ----

const char *cLogServiceLevelCheat::GetName() { return "logServiceLevel"; }
const char *cLogServiceLevelCheat::GetHelp(uint32_t)
{
    // DEVIATION(prose): 0xcac760 our wording
    return "*level - the limit for the whole log, whichever reporter writes it";
}

void cLogServiceLevelCheat::Execute(cIArguments *args)
{
    LogService()->SetLevelLimit(ParseLevel(args->PositionalExactly(1)[0]));
}

const char *cLogReporterLevelCheat::GetName() { return "logReporterLevel"; }
const char *cLogReporterLevelCheat::GetHelp(uint32_t)
{
    // DEVIATION(prose): 0xcac740 our wording
    return "*reporterName groupString level - makes the reporter write this group from the given level";
}

void cLogReporterLevelCheat::Execute(cIArguments *args)
{
    const char *const *words = args->PositionalExactly(3);
    const char *const reporter = words[0], *const group = words[1];
    LogService()->SetOutputGroupLevel(reporter, group, ParseLevel(words[2]));
}

const char *cLogReporterPropCheat::GetName() { return "logReporterProp"; }
const char *cLogReporterPropCheat::GetHelp(uint32_t)
{
    // DEVIATION(prose): 0xcac750 our wording
    return "*reporterName [-enabled bool] [-filter name] [-formatter name] [-flush interval] [-synch bool]- changes how a reporter works";
}

void cLogReporterPropCheat::Execute(cIArguments *args)
{
    const cRZString reporter(args->PositionalExactly(1)[0]);

    // A reporter is turned off before its properties change, and on after them.
    bool enable = false;
    if (const char *const *value = args->TakeSwitchArgumentsExactly("enabled", 1)) {
        enable = mParser->EvalBool(value[0]);
        if (!enable) LogService()->SetOutputEnabled(reporter.ToChar(), false);
    }
    if (const char *const *value = args->TakeSwitchArgumentsExactly("filter", 1))
        LogService()->SetOutputFilter(reporter.ToChar(), value[0]);
    if (const char *const *value = args->TakeSwitchArgumentsExactly("formatter", 1))
        LogService()->SetOutputFormatter(reporter.ToChar(), value[0]);
    if (const char *const *value = args->TakeSwitchArgumentsExactly("flush", 1))
        LogService()->SetOutputFlushInterval(reporter.ToChar(), mParser->EvalInt(value[0]));
    if (const char *const *value = args->TakeSwitchArgumentsExactly("synch", 1))
        LogService()->SetOutputSynchronous(reporter.ToChar(), mParser->EvalBool(value[0]));
    if (enable) LogService()->SetOutputEnabled(reporter.ToChar(), true);
}

// ---- logSettings, logWindow ----

const char *cLogSettingsCheat::GetName() { return "logSettings"; }
const char *cLogSettingsCheat::GetHelp(uint32_t)
{
    // DEVIATION(prose): 0xcac770 our wording
    return "*filename - writes the current log setup out as a script";
}

void cLogSettingsCheat::Execute(cIArguments *args)
{
    cRZString file(args->PositionalExactly(1)[0]);
    MakeAbsolute(file, mState->mName);
    const cRZAutoRefCount<cRZOFStream> stream(new cRZOFStream(file, 0, 0, 0, 0));
    LogService()->WriteConfig(stream.Get());
}

const char *cLogWindowCheat::GetName() { return "logWindow"; }
const char *cLogWindowCheat::GetHelp(uint32_t)
{
    // DEVIATION(prose): 0xcac780 our wording
    return "*reporterName - shows the records in a window of their own";
}

void cLogWindowCheat::Execute(cIArguments *args)
{
    const char *const reporter = args->PositionalExactly(1)[0];
    if (!mState->mWindowService) return;

    cRZAutoRefCount<nGZLog::cIOutputBackEnd> output;
    if (LogService()->QueryOutput(reporter, output.AsPPVoid())) {
        LogService()->RemoveOutput(reporter);
        output = nullptr;
    }
    mState->mWindowService->CreateLogWindow(reporter, output.AsPPVoid());
    LogService()->AddOutput(reporter, output.Get());
}
