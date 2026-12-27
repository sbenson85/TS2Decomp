// The scene-graph system's animation track records (lane 261126z). See sg/AnimTrackRecords.h.
#include "sg/AnimTrackRecords.h"
#include "sg/AnimTrackDump.h"

#include "game/vtable.h"
#include "gz/cIGZFrameWork.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZIniFile.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZStringSub.h"
#include "sg/SGLocalString.h"

#include <cstring>
#include <string>
#include <vector>

namespace nTSSG {
namespace {

// Internal animation track tokens, format strings, and debug channel names (verified against .rdata).
constexpr const char *kUserPrefix = "user";        // 4 characters: the user-object prefix
constexpr const char *kPrefixSep = " - ";          // 3 characters after the prefix's 5-character number
constexpr const char *kObjtSuffix = "_objt";       // 5 characters: the object-name suffix
constexpr const char *kDefaultType = "int";        // the 3-letter track type used unless the caller gives its own
constexpr const char *kLatType = "lat";            // the type whose missing tracks are not reported
constexpr const char *kLocType = "loc";            // with kLatType, the types whose played tracks are not reported
constexpr const char *kMissingAnim = "MissingAnim"; // 11 characters: the missing-animation report
constexpr const char *kTraceChannel = "TSSGAnim";  // the trace's debug channel
constexpr const char *kObjectFormat = "%s";        // the object's name
constexpr const char *kIdFormat = ", ID %d";       // the object's id

constexpr size_t kPrefixLength = 12; // prefix (4), number (5), separator (3)
constexpr size_t kSuffixLength = 5;

// The statistics service the reports go to. No class in the image answers it (sg/cSceneManager.cpp), so in the game
// the requests fail and the reports end there.
constexpr uint32_t kEsperService = 0x8d127822, kIidEsperStats = 0x6d1922a7;
constexpr int kMissingTrackSlot = 19; // (object name, animation name)
constexpr int kPlayedTrackSlot = 20;  // (object name, animation name)

// The debug log the reports are written to: compiled to an empty function in the shipped game (0x140fe0), so the text
// built for it is never read. Kept so the reports keep their shape.
inline void DebugTrace(int32_t, int32_t, const char *, int32_t) {}

std::vector<cRZString> &TraceNames()
{
    return ts2_rva_10d8ca0;
}

std::vector<cRZString> &DumpNames()
{
    return ts2_rva_10d8c94;
}

int32_t &NextRecordIndex()
{
    return ts2_rva_10cca40;
}

// The dump names' vector as its three words: SetDumpNames empties it by hand (each entry through its own slot 33).
struct VectorWords {
    cRZString *first, *last, *end;
};
constexpr const char *kDumpNameSeparator = ","; // the dump-name list's separator

AnimTrackRecord &Record(int32_t index)
{
    return ts2_rva_10cca58[index];
}

// The statistics service, asked for through the framework the way every report asks (null when nothing answers).
void RequestStatsService(ScopedRef &service)
{
    service.mObject = nullptr;
    if (cIGZFrameWork *framework = RZFramework())
        framework->GetSystemService(kEsperService, kIidEsperStats, &service.mObject);
}

// Hands the service two names as cRZStrings (built in argument order second, first, as the original does).
void ReportPair(void *service, int slot, const char *first, const char *second)
{
    cRZString secondText(second);
    cRZString firstText(first);
    VirtualSlot<void(__thiscall *)(void *, cRZString *, cRZString *)>(service, slot)(service, &firstText, &secondText);
}

} // namespace

bool __cdecl TraceNameMatches(const char *name)
{
    const int32_t count = static_cast<int32_t>(TraceNames().size());
    for (int32_t i = 0; i < count; ++i) {
        cRZString *entry = &TraceNames()[i];
        const char *text = entry->ToChar(); // through the entry's own vtable
        const size_t length = std::strlen(text);
        for (const char *at = name; *at; ++at)
            if (_strnicmp(at, text, length) == 0) return true;
    }
    return false;
}

void __cdecl SetDumpNames(const char *list)
{
    // The old entries go through their own slot 33 (flags 0: destroyed, not freed), then the list is empty.
    auto &words = *reinterpret_cast<VectorWords *>(&DumpNames());
    if (words.first != words.last) {
        cRZString *const last = words.last;
        for (cRZString *entry = words.first; entry != last; ++entry)
            entry->~cRZString(); // virtual: slot 33 with flags 0
        words.last = words.first;
    }
    if (!list) return;

    SGLocalString rest(list);
    for (int32_t at = rest.value.Find(kDumpNameSeparator, 0, true); at != -1;
         at = rest.value.Find(kDumpNameSeparator, 0, true)) {
        SGLocalString piece;
        Sub(rest.value).Left(&piece.value, static_cast<uint32_t>(at));
        reinterpret_cast<cRZIniStringHelpers *>(&piece.value)->TrimBoth();
        DumpNames().push_back(piece.value);
        SGLocalString after;
        Sub(rest.value).Right(&after.value, rest.value.Strlen() - static_cast<uint32_t>(at) - 1);
        rest.value.mString.assign(after.value.mString);
    }
    reinterpret_cast<cRZIniStringHelpers *>(&rest.value)->TrimBoth();
    DumpNames().push_back(rest.value);
}

bool __cdecl DumpNameMatches(const char *name)
{
    const int32_t count = static_cast<int32_t>(DumpNames().size());
    for (int32_t i = 0; i < count; ++i) {
        cRZString *entry = &DumpNames()[i];
        const char *text = entry->ToChar(); // through the entry's own vtable
        const size_t length = std::strlen(text);
        for (const char *at = name; *at; ++at)
            if (_strnicmp(at, text, length) == 0) return true;
    }
    return false;
}

void __cdecl DumpTrackRecords(const char *names, bool skipEvents)
{
    SetDumpNames(names);
    for (int32_t i = 0; i < AnimTrackRecords::kRing; ++i) {
        const int32_t index = (NextRecordIndex() + i) % AnimTrackRecords::kRing;
        const AnimTrackRecord &rec = Record(index);
        if (skipEvents && rec.priority != 0) continue;
        if (!names || DumpNameMatches(rec.objectName.cRZString::ToChar())) // a direct call, as the original's
            DebugTrace(index, i, kTraceChannel, 0);
    }
}

void __cdecl CleanTrackObjectName(const char *name, cIGZString *out)
{
    SGLocalString clean(name);
    if (std::strlen(name) > kPrefixLength && _strnicmp(name, kUserPrefix, 4) == 0 &&
        _strnicmp(name + 9, kPrefixSep, 3) == 0)
        clean.value.mString.assign(name + kPrefixLength);
    const int32_t length = static_cast<int32_t>(clean.value.Strlen());
    if (length > static_cast<int32_t>(kSuffixLength) &&
        _strnicmp(clean.value.ToChar() + length - kSuffixLength, kObjtSuffix, kSuffixLength) == 0) {
        cRZString left;
        Sub(clean.value).Left(&left, length - kSuffixLength);
        clean.value.mString.assign(left.mString);
    }
    out->FromChar(clean.value.ToChar());
}

void __cdecl RecordAnimationTrack(const char *animName, const char *objectName, uint32_t sim,
                                  ifaces::cTSObject *object, uint32_t startTime, uint32_t priority, uint8_t played,
                                  uint8_t forward, uint8_t mirrored, const char *trackType, uint32_t animType, uint8_t blendIn,
                                  uint8_t blendOut, uint8_t interruptible, uint8_t ownTrackType, uint8_t validTargets, uint8_t targetsKind8,
                                  uint8_t targetsKind7, uint8_t targetsKind9, uint8_t headerBit0, uint8_t chain0, uint8_t chain1,
                                  uint8_t chain2, uint32_t eventKeyCount, int16_t eventCode, uint8_t stateWasSet, int32_t index,
                                  uint32_t nodeIndex, uint32_t treeId, uint32_t onObjectId)
{
    // A track without an index takes the next ring record (no bounds check on a given one).
    bool fromRing = false;
    if (index < 0) {
        int32_t &next = NextRecordIndex();
        index = next;
        next = index + 1;
        if (next >= AnimTrackRecords::kRing) next = 0;
        fromRing = true;
    }

    SGLocalString cleanName;
    CleanTrackObjectName(objectName, reinterpret_cast<cIGZString *>(&cleanName.value));

    AnimTrackRecord &rec = Record(index);
    rec.objectName.mString.assign(cleanName.value.ToChar());
    rec.animName.mString.assign(animName);
    reinterpret_cast<cRZStringHelpers *>(&rec.animName)->LowerCase();
    rec.sim = sim;
    rec.object = object;
    rec.startTime = startTime;
    rec.priority = priority;
    rec.played = played;
    rec.forward = forward;
    rec.mirrored = mirrored;
    const char *type = ownTrackType ? trackType : kDefaultType;
    rec.trackType[0] = type[0];
    rec.trackType[1] = type[1];
    rec.trackType[2] = type[2];
    rec.trackType[3] = 0;
    rec.animType = animType;
    rec.blends[0] = blendIn;
    rec.blends[1] = blendOut;
    rec.blends[2] = interruptible;
    rec.ownTrackType = ownTrackType;
    rec.targets[0] = validTargets;
    rec.targets[1] = targetsKind8;
    rec.targets[2] = targetsKind7;
    rec.targets[3] = targetsKind9;
    rec.targets[4] = headerBit0;
    rec.targets[5] = chain0;
    rec.targets[6] = chain1;
    rec.targets[7] = chain2;
    rec.eventKeyCount = eventKeyCount;
    rec.eventCode = eventCode;
    rec.stateWasSet = stateWasSet;
    rec.treeFrame[0] = nodeIndex;
    rec.treeFrame[1] = treeId;
    rec.treeFrame[2] = onObjectId;

    // A traced object's ring track is reported (until the pool is ready, or when the caller's word is 0).
    if (fromRing && TraceNameMatches(rec.objectName.ToChar()) && (ts2_rva_ff8ba8 == 0 || priority == 0))
        DebugTrace(index, -2, kTraceChannel, 0);

    // An object flagged 0x4000 has its name and id reported.
    if (object && (object->GetStateFlags() & 0x4000)) {
        SGLocalString line;
        SGLocalString id;
        ifaces::TokenObjectInfo *info = object->GetObjectInfo();
        line.value.Sprintf(kObjectFormat, info->GetCatalogName());
        id.value.Sprintf(kIdFormat, static_cast<int32_t>(static_cast<int16_t>(object->GetObjectId())));
        line.value.mString.append(id.value.mString);
        DebugTrace(index, -2, line.value.ToChar(), 0);
    }

    const bool latType = _stricmp(trackType, kLatType) == 0;
    if (!played) {
        // A track that did not play is reported as missing (with the animation's first letter), but not a lat track.
        if (!latType) {
            SGLocalString report(kMissingAnim, 11);
            if (animName && std::strlen(animName)) {
                char initial[3] = {'-', animName[0], 0};
                if (initial[1] >= 'A' && initial[1] <= 'Z') initial[1] += 'a' - 'A';
                report.value.mString.append(initial);
                DebugTrace(index, -2, report.value.ToChar(), 0);
            }
            report.value.mString.assign(kMissingAnim);
            DebugTrace(index, -2, report.value.ToChar(), 0);
            ScopedRef service;
            RequestStatsService(service);
            if (service.mObject) ReportPair(service.mObject, kMissingTrackSlot, objectName, animName);
            service.ReleaseObject();
        }
    } else if (!latType && _stricmp(trackType, kLocType) != 0) {
        ScopedRef service;
        RequestStatsService(service);
        if (service.mObject) ReportPair(service.mObject, kPlayedTrackSlot, objectName, animName);
        service.ReleaseObject();
    }
}

} // namespace nTSSG
