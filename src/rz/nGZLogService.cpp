// More of nGZLog::cService's cIService slots (lane LY, F4): adding an output back end (slot 11), the group level
// setters by wildcard (slots 9 and 20) and the configuration text (slot 24, with the presets and the quoted text
// helpers). The rest of the service is in nGZLog.size.cpp.
#include "rz/nGZLog.h"

#include "gz/cIGZCriticalSection.h"
#include "gz/cIGZUnknown.h"
#include "rz/RZWildcard.h"

#include <cstring>

namespace nGZLog {
namespace {

// The configuration text.
constexpr char kGroupNamesHeader[] = "\n# Group Names --------------\n\n";
constexpr char kGroupNamePrefix[] = "# ";
constexpr char kPresetsHeader[] = "\n# Presets --------------\n\n";
constexpr char kFormattersHeader[] = "\n# Formatters --------------\n\n";
constexpr char kFiltersHeader[] = "\n# Filters --------------\n\n";
constexpr char kReportersHeader[] = "\n# Reporters --------------\n\n";
constexpr char kPresetWord[] = "logPreset";
constexpr char kSeparator[] = " ";
constexpr char kNewline[] = "\n";
constexpr char kQuote = '"';
constexpr char kEscapedNewline[] = "\\n";
constexpr char kEscapedTab[] = "\\t";
constexpr size_t kEscapeLength = 2;

// The service's locks are called through their interface, as the original does.
void Lock(cIGZCriticalSection &lock) { lock.Lock(); }
void Unlock(cIGZCriticalSection &lock) { lock.Unlock(); }

} // namespace

// Records `group` in the name table unless it is one of the two reserved names (only while mCollectGroups is set).
void cService::RecordGroupName(const char *group)
{
    if (!mCollectGroups) return;
    if (_stricmp(group, NoGroupName()) == 0) return;
    if (_stricmp(group, AnyGroupName()) == 0) return;
    Lock(mNamesLock);
    mNames.insert(LogString(group));
    Unlock(mNamesLock);
}

uint8_t cService::AddOutput(const char *name, cIOutputBackEnd *output)
{
    Lock(mOutputsLock);
    for (const auto &existing : mOutputs) {
        if (_stricmp(existing->Name(), name) == 0) {
            Unlock(mOutputsLock);
            return 0;
        }
    }
    {
        // The output's own filter and formatter, else the service's of that name, else a clone of the service's
        // default, named `name` and added to the list.
        cRZAutoRefCount<cIGZLogFilter> filter(output->Filter());
        if (!filter) filter = FindFilter(name);
        if (!filter) {
            filter = mFilter->Clone();
            filter->SetName(name);
            mFilters.push_back(filter);
        }
        cRZAutoRefCount<cIGZLogFormatter> formatter(output->Formatter());
        if (!formatter) formatter = FindFormatter(name);
        if (!formatter) {
            formatter = mFormatter->Clone();
            formatter->SetName(name);
            mFormatters.push_back(formatter);
        }
        output->SetName(name);
        output->SetFormatter(formatter.Get());
        output->SetFilter(filter.Get());
        output->SetEnabled(uint8_t{1});
        mOutputs.push_back(cRZAutoRefCount<cIOutputBackEnd>(output));
    }
    Unlock(mOutputsLock);
    return 1;
}

uint8_t cService::SetFilterGroupLevel(const char *pattern, const char *group, int32_t level)
{
    uint8_t matched = 0;
    RecordGroupName(group);
    Lock(mOutputsLock);
    for (const auto &filter : mFilters) {
        cRZAutoRefCount<cIGZLogFilterGroupLevels> levels;
        filter->QueryInterface(cIGZLogFilterGroupLevels::kIid, levels.AsPPVoid());
        if (!levels) continue;
        if (RZWildcard::MatchCase(levels->Name(), pattern, 0)) {
            levels->SetGroupLevel(group, level);
            matched = 1;
        }
    }
    Unlock(mOutputsLock);
    return matched;
}

uint8_t cService::SetOutputGroupLevel(const char *pattern, const char *group, int32_t level)
{
    uint8_t matched = 0;
    RecordGroupName(group);
    Lock(mOutputsLock);
    for (const auto &output : mOutputs) {
        if (!RZWildcard::MatchCase(output->Name(), pattern, 0)) continue;
        // ORIGINAL-BUG: the output's filter is asked without a null check (0xc9e6d7); a null filter faults.
        // AddOutput always gives an output a filter.
        cRZAutoRefCount<cIGZLogFilterGroupLevels> levels;
        output->Filter()->QueryInterface(cIGZLogFilterGroupLevels::kIid, levels.AsPPVoid());
        if (levels) levels->SetGroupLevel(group, level);
        matched = 1;
    }
    Unlock(mOutputsLock);
    return matched;
}

cRZString *__stdcall AliasMap::QuoteText(const cRZString *text, cRZString *out)
{
    std::string &s = out->mString;
    s.clear();
    s.reserve(text->Strlen() * 2 + 2); // room for every character escaped, and the quotes
    s.push_back(kQuote);
    for (uint32_t i = 0; i < text->Strlen(); ++i) {
        const char c = text->mString[i];
        if (c == '\n') s.append(kEscapedNewline, kEscapeLength);
        else if (c == '\t') s.append(kEscapedTab, kEscapeLength);
        else s.push_back(c);
    }
    s.push_back(kQuote);
    return out;
}

void AliasMap::WritePresets(cIGZOStream *stream)
{
    LogString scratch;
    for (const auto &entry : *this) {
        stream->SetRZCharStr(kPresetWord);
        stream->SetRZCharStr(kSeparator);
        stream->SetGZStr(entry.first.AsInterface());
        stream->SetRZCharStr(kSeparator);
        stream->SetGZStr(QuoteText(&entry.second, &scratch)->AsInterface());
        stream->SetRZCharStr(kNewline);
    }
}

void cService::WriteConfig(cIGZOStream *stream)
{
    stream->SetRZCharStr(kGroupNamesHeader);
    Lock(mNamesLock);
    for (const LogString &name : mNames) {
        stream->SetRZCharStr(kGroupNamePrefix);
        stream->SetRZCharStr(name.ToChar());
        stream->SetRZCharStr(kNewline);
    }
    stream->SetRZCharStr(kPresetsHeader);
    mAliases->WritePresets(stream);
    Unlock(mNamesLock);
    stream->SetRZCharStr(kFormattersHeader);
    for (const auto &formatter : mFormatters) formatter->Write(stream);
    stream->SetRZCharStr(kFiltersHeader);
    for (const auto &filter : mFilters) filter->Write(stream);
    stream->SetRZCharStr(kReportersHeader);
    Lock(mOutputsLock);
    for (const auto &output : mOutputs) output->WriteConfig(stream);
    Unlock(mOutputsLock);
}

} // namespace nGZLog
