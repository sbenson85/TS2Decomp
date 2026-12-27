// nGZLog::cGZLogFilterGroupLevels: the group level filter's slots (lane LY, F4). The object, its constructor and
// destructors are in nGZLog.size.cpp.
#include "rz/nGZLog.h"

#include "game/game.h"
#include "game/vtable.h"

#include <cstring>
#include <new>
#include "gz/cIGZOStream.h"

namespace nGZLog {
namespace {

// The configuration text's words.
constexpr char kFilterWord[] = "logFilter";
constexpr char kLevelWord[] = "logFilterLevel";
constexpr char kSeparator[] = " ";
constexpr char kNewline[] = "\n";

// The output stream's C string and cIGZString writes (their results are not looked at).
void WriteText(cIGZOStream *stream, const char *text) { stream->SetRZCharStr(text); }
void WriteString(cIGZOStream *stream, const cRZString &text)
{
    stream->SetGZStr(text.AsInterface());
}

} // namespace

bool cGZLogFilterGroupLevels::AcceptFirst(cIGZLogRecord *record)
{
    return Accept(record);
}

bool cGZLogFilterGroupLevels::Accept(cIGZLogRecord *record)
{
    // The record's level is read through its vtable before each comparison, like the original.
    if (record->Level() > mAnyGroupLevel) return false;
    const int32_t groupLevel = GroupLevel(record->Group());
    return record->Level() <= groupLevel;
}

void cGZLogFilterGroupLevels::Write(cIGZOStream *stream)
{
    WriteText(stream, kFilterWord);
    WriteText(stream, kSeparator);
    WriteString(stream, mName);
    WriteText(stream, kNewline);

    WriteText(stream, kLevelWord);
    WriteText(stream, kSeparator);
    WriteString(stream, mName);
    WriteText(stream, kSeparator);
    WriteText(stream, AnyGroupName());
    WriteText(stream, kSeparator);
    WriteText(stream, cService::LevelText(mAnyGroupLevel));
    WriteText(stream, kNewline);

    WriteText(stream, kLevelWord);
    WriteText(stream, kSeparator);
    WriteString(stream, mName);
    WriteText(stream, kSeparator);
    WriteText(stream, NoGroupName());
    WriteText(stream, kSeparator);
    WriteText(stream, cService::LevelText(mNoGroupLevel));
    WriteText(stream, kNewline);

    for (const auto &entry : mLevels) {
        WriteText(stream, kLevelWord);
        WriteText(stream, kSeparator);
        WriteString(stream, mName);
        WriteText(stream, kSeparator);
        WriteString(stream, entry.first);
        WriteText(stream, kSeparator);
        WriteText(stream, cService::LevelText(static_cast<int32_t>(entry.second)));
        WriteText(stream, kNewline);
    }
}

std::string *cGZLogFilterGroupLevels::SetName(const char *name)
{
    return &mName.mString.assign(name);
}

const char *cGZLogFilterGroupLevels::Name()
{
    return mName.mString.c_str();
}

cGZLogFilterGroupLevels *cGZLogFilterGroupLevels::Clone()
{
    cGZLogFilterGroupLevels *clone = new cGZLogFilterGroupLevels;
    clone->mAnyGroupLevel = mAnyGroupLevel;
    clone->mNoGroupLevel = mNoGroupLevel;
    // A copy moved in: the table's key type has no copy assignment (a fresh table never reuses nodes).
    clone->mLevels = LevelMap(mLevels);
    return clone;
}

void cGZLogFilterGroupLevels::SetGroupLevel(const char *group, int32_t level)
{
    if (_stricmp(group, AnyGroupName()) == 0) {
        mAnyGroupLevel = level;
        return;
    }
    if (_stricmp(group, NoGroupName()) == 0) {
        mNoGroupLevel = level;
        return;
    }
    mLevels[LogString(group)] = static_cast<uint32_t>(level);
}

int32_t cGZLogFilterGroupLevels::GroupLevel(const char *group)
{
    const auto found = mLevels.find(LogString(group));
    if (found == mLevels.end()) return mNoGroupLevel;
    return static_cast<int32_t>(found->second);
}

} // namespace nGZLog
