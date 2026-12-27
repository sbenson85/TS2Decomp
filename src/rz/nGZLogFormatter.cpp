// nGZLog::cGZLogFormatterText: the text formatter's slots and helpers, and the time stamp's texts (lane LY, F4).
// The objects, constructors and destructors are in nGZLog.size.cpp.
#include "rz/nGZLog.h"

#include "game/game.h"
#include "game/import_slots.h"
#include "game/vtable.h"

#include <cstdio>
#include <cstring>
#include <ctime>
#include <new>

#include <windows.h>

#include "gz/cIGZOStream.h"

namespace nGZLog {
namespace {

// The memory report's print arguments (the object comes from an export the game's own executable does not have).
constexpr uint32_t kReportArgument1 = 9;
constexpr uint32_t kReportArgument2 = 0x39;
constexpr uint32_t kReportArgument3 = 0;

constexpr IatSlot kIatGetModuleHandleA = &ts2_rva_d9a114;
constexpr IatSlot kIatGetProcAddress = &ts2_rva_d9a124;
using GetModuleHandleAFn = HMODULE(WINAPI *)(const char *);
using GetProcAddressFn = FARPROC(WINAPI *)(HMODULE, const char *);

constexpr int kFormatCount = 5;
constexpr int32_t kLevelAll = 7;
constexpr int32_t kLevelNone = 0;
// The levels Write lists, in its order.
constexpr int32_t kWrittenLevels[] = {6, 5, 4, 3, 2};

constexpr char kDecimal[] = "%d";
constexpr char kElapsedFormat[] = "%02d:%02d:%02d:";
constexpr char kDateFormat[] = "%Y/%m/%d";
constexpr char kClockFormat[] = "%H:%M:%S:";
constexpr size_t kTextSize = 16;
constexpr size_t kClockMillisecondsAt = 9;
constexpr int32_t kMillisecondsPerSecond = 1000;
constexpr int32_t kSecondsPerMinute = 60;
constexpr int32_t kMinutesPerHour = 60;
constexpr int32_t kHoursPerDay = 24;

constexpr char kFormatterWord[] = "logFormatter";
constexpr char kPresetWord[] = "logFormatterPreset";
constexpr char kSeparator[] = " ";
constexpr char kNewline[] = "\n";


// The output stream's C string and cIGZString writes (their results are not looked at).
void WriteText(cIGZOStream *stream, const char *text) { stream->SetRZCharStr(text); }
void WriteString(cIGZOStream *stream, const cRZString &text)
{
    stream->SetGZStr(text.AsInterface());
}

} // namespace

// ---- the time stamp's texts ----

void __stdcall cLogTimestamp::ThreeDigits(char *out, uint32_t value)
{
    out[2] = static_cast<char>('0' + value % 10);
    out[3] = 0;
    out[0] = static_cast<char>('0' + value / 100 % 10);
    out[1] = static_cast<char>('0' + value / 10 % 10);
}

void __stdcall cLogTimestamp::FormatElapsed(int32_t milliseconds, char *out)
{
    const int32_t seconds = milliseconds / kMillisecondsPerSecond;
    const int32_t minutes = seconds / kSecondsPerMinute;
    const int32_t hours = minutes / kMinutesPerHour;
    std::sprintf(out, kElapsedFormat, hours % kHoursPerDay, minutes % kMinutesPerHour, seconds % kSecondsPerMinute);
    ThreeDigits(out + kClockMillisecondsAt, static_cast<uint32_t>(milliseconds % kMillisecondsPerSecond));
}

void cLogTimestamp::Update(int32_t milliseconds)
{
    if (static_cast<int32_t>(mElapsedHigh) == milliseconds) return;
    mElapsedHigh = static_cast<uint32_t>(milliseconds);
    // 32-bit arithmetic that wraps, as the original's; the seconds are sign-extended to 64 bits.
    const int32_t sinceStart = static_cast<int32_t>(static_cast<uint32_t>(milliseconds) - mElapsedLow);
    const int32_t remainder = sinceStart % kMillisecondsPerSecond;
    __time64_t when = static_cast<int32_t>(static_cast<uint32_t>(sinceStart / kMillisecondsPerSecond) + mTime);
    const tm *parts = mFlag2 ? _gmtime64(&when) : _localtime64(&when);
    if (mFlag0) std::strftime(mDate, kTextSize, kDateFormat, parts);
    if (mFlag1) {
        std::strftime(mClock, kTextSize, kClockFormat, parts);
        ThreeDigits(mClock + kClockMillisecondsAt, static_cast<uint32_t>(remainder));
        FormatElapsed(sinceStart, mElapsed);
    }
}

// ---- the formatter ----

int32_t __stdcall cGZLogFormatterText::LevelIndex(int32_t level)
{
    switch (level) {
    case 2: return 0;
    case 3: return 1;
    case 4: return 2;
    case 5: return 4;
    case 6: return 3;
    default: return -1;
    }
}

uint8_t AliasMap::Lookup(const char *name, cRZString *out)
{
    out->Erase(0, 0xffffffffu);
    const auto found = find(LogString(name));
    if (found == end()) return 0;
    *out = *found->second.AsInterface();
    return 1;
}

void cGZLogFormatterText::SetFormat(int32_t level, const char *preset)
{
    LogString text;
    if (!mAliases || !mAliases->Lookup(preset, &text)) return;
    const int32_t index = LevelIndex(level);
    if (index != -1) {
        mFormats[index].mString = text.mString;
        mPresets[index].mString.assign(preset);
    }
    if (level == kLevelAll) {
        for (int i = 0; i < kFormatCount; ++i) {
            mFormats[i].mString = text.mString;
            mPresets[i].mString.assign(preset);
        }
    } else if (level == kLevelNone) {
        for (int i = 0; i < kFormatCount; ++i) {
            mFormats[i].mString.assign("", 0);
            mPresets[i].mString.assign(NoPresetName());
        }
    }
}

cRZString *cGZLogFormatterText::Format(cIGZLogRecord *record)
{
    Compose(record);
    return &mOutput;
}

void cGZLogFormatterText::Compose(cIGZLogRecord *record)
{
    mOutput.mString.clear();
    const int32_t index = LevelIndex(record->Level());
    if (index == -1 || mFormats[index].mString.empty()) return;
    const std::string &format = mFormats[index].mString;
    const uint32_t length = mFormats[index].Strlen();
    if (length == 0) return;
    for (uint32_t i = 0; i < length; ++i) {
        char c = format[i];
        if (c == '%') {
            if (i < length - 1) {
                ++i;
                Expand(record, format[i]);
            }
            continue;
        }
        if (c == '\\') {
            if (i >= length - 1) continue;
            ++i;
            c = format[i];
            if (c == 'n') c = '\n';
            else if (c == 't') c = '\t';
        }
        mOutput.mString.push_back(c);
    }
}

void cGZLogFormatterText::Expand(cIGZLogRecord *record, char code)
{
    std::string &out = mOutput.mString;
    char text[kTextSize];
    switch (code) {
    case 'N': {
        // The message with its line breaks as spaces.
        LogString message(record->Message());
        for (uint32_t i = 0; i < message.Strlen(); ++i)
            if (message.mString[i] == '\n') message.mString[i] = ' ';
        out.append(message.mString);
        return;
    }
    case 'M': {
        // The message, less a final line break.
        const char *message = record->Message();
        out.append(message);
        const int32_t last = static_cast<int32_t>(std::strlen(message)) - 1;
        if (last >= 0 && message[last] == '\n') out.resize(mOutput.Strlen() - 1, 0);
        return;
    }
    case '%':
        out.push_back('%');
        return;
    case 'G':
        out.append(record->Group());
        return;
    case 'L':
        out.append(cService::LevelText(record->Level()));
        return;
    case 'F':
        if (!record->File()) return;
        out.append(record->File());
        out.push_back('(');
        mScratch.Sprintf(kDecimal, record->Line());
        out.append(mScratch.mString);
        out.push_back(')');
        return;
    case 'D':
        mTimestamp->Update(record->Time());
        out.append(mTimestamp->mDate);
        return;
    case 't':
        mTimestamp->Update(record->Time());
        out.append(mTimestamp->mClock);
        return;
    case 'e':
        mTimestamp->Update(record->Time());
        out.append(mTimestamp->mElapsed);
        return;
    case 'c':
        cLogTimestamp::FormatElapsed(record->CpuTime(), text);
        out.append(text, std::strlen(text));
        return;
    case 'p':
        cLogTimestamp::FormatElapsed(record->SinceLast(), text);
        out.append(text, std::strlen(text));
        return;
    case 'C':
        mScratch.Sprintf(kDecimal, record->ExtraNumber());
        break;
    case 'f':
        mScratch.Sprintf(kDecimal, record->Frame());
        break;
    case 'r':
        mScratch.Sprintf(kDecimal, record->Number());
        break;
    case 'R': {
        cIUnidentifiedMemoryReport *report = MemoryReport();
        if (!report) return;
        report->Print(&mScratch, kReportArgument1, kReportArgument2, kReportArgument3);
        break;
    }
    default:
        return;
    }
    out.append(mScratch.mString);
}

void cGZLogFormatterText::Write(cIGZOStream *stream)
{
    WriteText(stream, kFormatterWord);
    WriteText(stream, kSeparator);
    WriteString(stream, mName);
    WriteText(stream, kNewline);
    for (const int32_t level : kWrittenLevels) {
        WriteText(stream, kPresetWord);
        WriteText(stream, kSeparator);
        WriteString(stream, mName);
        WriteText(stream, kSeparator);
        WriteString(stream, mPresets[LevelIndex(level)]);
        WriteText(stream, kSeparator);
        WriteText(stream, cService::LevelText(level));
        WriteText(stream, kNewline);
    }
}

void cGZLogFormatterText::SetAliasMap(AliasMap *aliases)
{
    mAliases = aliases;
    SetFormat(0, NoPresetName());
}

void cGZLogFormatterText::SetTimestamp(cLogTimestamp *timestamp)
{
    mTimestamp = timestamp;
}

const char *cGZLogFormatterText::Name()
{
    return mName.mString.c_str();
}

cGZLogFormatterText *cGZLogFormatterText::Clone()
{
    cGZLogFormatterText *clone = new cGZLogFormatterText;
    clone->SetAliasMap(mAliases);
    clone->SetTimestamp(mTimestamp);
    for (int i = 0; i < kFormatCount; ++i) {
        clone->mFormats[i].mString = mFormats[i].mString;
        clone->mPresets[i].mString = mPresets[i].mString;
    }
    return clone;
}

cIUnidentifiedMemoryReport *__cdecl MemoryReport()
{
    const HMODULE module = ImportSlot<GetModuleHandleAFn, kIatGetModuleHandleA>()(nullptr);
    const FARPROC report = ImportSlot<GetProcAddressFn, kIatGetProcAddress>()(module, "__export__GetMemoryReport");
    if (!report) return nullptr;
    return reinterpret_cast<cIUnidentifiedMemoryReport *(__cdecl *)()>(report)();
}

} // namespace nGZLog
