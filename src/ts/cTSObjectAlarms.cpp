// A cTSObject's alarms (slots 301-306): countdowns, ticked once per simulator tick, that run one of the object's trees
// when they run out (field map and conventions: src/ts/cTSObject.h). Every call on the object itself goes through its
// vtable, as the original's do.
#include "ts/cTSObject.h"

#include "game/vtable.h"
#include "gz/cIGZIStream.h"
#include "gz/cIGZOStream.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSSimulator.h"
#include "ts/cITSGlobals.h"

#include <algorithm>
#include <cstdint>

uint32_t cTSObject::AddAlarm(int32_t interval, uint32_t treeId, uint32_t flags, uint32_t subjectId, int32_t argCount,
                             const int16_t *args)
{
    TSObjectAlarm alarm{};
    alarm.mCountdown = interval;
    alarm.mTreeId = treeId;
    alarm.mInterval = interval;
    alarm.mFlags = flags;
    alarm.mSubjectId = static_cast<uint16_t>(subjectId);
    alarm.mId = mSimulator->NextLinkId();
    const int32_t copied = std::min(argCount, TSObjectAlarm::kMaxArgs);
    if (copied > 0) std::copy_n(args, copied, alarm.mArgs);
    mAlarms.push_back(alarm);
    return alarm.mId;
}

bool cTSObject::UpdateAlarm(int32_t interval, uint32_t treeId, uint32_t flags, uint32_t id)
{
    for (TSObjectAlarm &alarm : mAlarms) {
        if (alarm.mId != id) continue;
        alarm.mTreeId = treeId;
        alarm.mInterval = interval;
        alarm.mFlags = flags;
        if (flags & TSObjectAlarm::kRestartOnUpdate) alarm.mCountdown = interval;
        return true;
    }
    return false;
}

bool cTSObject::RemoveAlarm(uint32_t id)
{
    const auto found =
        std::find_if(mAlarms.begin(), mAlarms.end(), [id](const TSObjectAlarm &alarm) { return alarm.mId == id; });
    if (found != mAlarms.end()) mAlarms.erase(found);
    return false;
}

void cTSObject::TickAlarms()
{
    // The original asks the context for both object tables first and keeps neither answer.
    mContext->GetObjectDefTable();
    mContext->GetObjectTable();

    auto *const self = As<ifaces::cTSObject>(this);
    // Alarms added while ticking wait for the next tick. A tree may add or remove alarms, so each one is found by
    // index again after every call.
    // ORIGINAL-BUG: only the alarm that ran is allowed for when the count shrinks. A tree that removes some other alarm
    // leaves `count` too high, and the last indices then reach past the end into the storage's old contents (still
    // within its capacity, since removing never shrinks it). A tree that adds an alarm can move the storage while it
    // still reads its arguments from the old place. Both are kept as the original has them.
    int32_t count = static_cast<int32_t>(mAlarms.size());
    for (int32_t i = 0; i < count; ++i) {
        if (--mAlarms.data()[i].mCountdown > 0) continue;
        const TSObjectAlarm &alarm = mAlarms.data()[i];
        const bool again = self->RunTree(self->GetTreeOwner(), alarm.mSubjectId, static_cast<uint16_t>(alarm.mTreeId),
                                         reinterpret_cast<uint16_t *>(mAlarms.data()[i].mArgs), 0, 0, 0);
        TSObjectAlarm &ran = mAlarms.data()[i];
        if ((ran.mFlags & TSObjectAlarm::kRepeats) && again) {
            ran.mCountdown = ran.mInterval;
        } else {
            self->RemoveAlarm(ran.mId);
            --i;
            --count;
        }
    }
}

bool cTSObject::WriteAlarms(cIGZOStream *stream)
{
    stream->SetUint32(static_cast<uint32_t>(mAlarms.size()));
    for (const TSObjectAlarm &alarm : mAlarms) {
        stream->SetUint32(alarm.mId);
        stream->SetUint32(alarm.mTreeId);
        stream->SetUint16(alarm.mSubjectId);
        stream->SetUint32(alarm.mFlags);
        stream->SetSint32(alarm.mInterval);
        stream->SetSint32(alarm.mCountdown);
        for (const int16_t arg : alarm.mArgs) stream->SetSint16(arg);
    }
    return true;
}

bool cTSObject::ReadAlarms(cIGZIStream *stream)
{
    uint32_t count = 0;
    stream->GetUint32(&count);
    mAlarms.resize(count);
    for (TSObjectAlarm &alarm : mAlarms) {
        stream->GetUint32(&alarm.mId);
        stream->GetUint32(&alarm.mTreeId);
        stream->GetUint16(&alarm.mSubjectId);
        stream->GetUint32(&alarm.mFlags);
        stream->GetSint32(&alarm.mInterval);
        stream->GetSint32(&alarm.mCountdown);
        for (int16_t &arg : alarm.mArgs) stream->GetSint16(&arg);
    }
    return true;
}
