#pragma once
// What the bodies of the event modifiers share (cEventModifierBase, cEventModifiers, cEMObjectQualityEffect).
#include "audio/cTSAudioAmbienceLog.h" // Report
#include "audio/cTSAudioSoundEvents.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"

#include <cstdint>

namespace eventmodifier {

using ObjectRef = cRZAutoRefCount<cITSObject>;
using PersonRef = cRZAutoRefCount<cITSPerson>;
using SelectorRef = cRZAutoRefCount<cITSObjectSelector>;

inline constexpr char kSourceFile[] =
    "C:\\dev\\sims2remaster\\DL\\TS\\TSAudioD\\source\\TSAudioEventModifierPrimitives.cpp";

template <class... A> void Log(uint32_t line, const char *format, A... args)
{
    audioambience::Report(kSourceFile, line, audioambience::AudioLogChannel(), audioambience::kProblem, format, args...);
}

// The object the sound event names; null when there is none.
ObjectRef FindEventObject(cITSAudioEvent &event);

// Null when the object is not a person.
PersonRef AsPerson(cITSObject &object);

// The event's sound name becomes "<name>_<suffix>".
void SetSuffixedName(cITSAudioEvent &event, const cRZString &name, const cRZString &suffix);
// The same for the name it has. False without one.
bool AppendToName(cITSAudioEvent &event, const cRZString &suffix);

// The sound the text describes is missing: the Esper statistics and the log are told.
void ReportMissingSound(uint32_t line, const cRZString &text);

// Entry `entry` of the strings the object names its sounds in; empty without it.
cRZString ReadSoundString(cITSObjectSelector &selector, uint16_t entry);

int16_t PersonData(cITSPerson &person, cTSPersonITS::PersonDataIndex index);

// Copies `source` into a set keyed by what `keyOf` makes of each key. False for a null set.
bool ConvertKeys(cIGZPropertySetString *source, cIGZPropertySetUint32 *converted, uint32_t (*keyOf)(const char *));

} // namespace eventmodifier
