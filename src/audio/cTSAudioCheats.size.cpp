#include "audio/cTSAudioCheats.h"

#include "audio/cTSAudioEvent.h"                 // cITSAudioEvent
#include "audio/cTSAudioListener.h"              // cITSAudioListener
#include "audio/cTSAudioSoundInstanceServices.h" // GetCachedAudioListener
#include "game/vtable.h"                         // As
#include "gz/cArguments.h"
#include "gz/cIGZCOM.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZMessageServer2.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "rz/RZMessageServer.h" // GetCachedMessageServer
#include "rz/ServiceGetters.h"  // GetCachedSoundProbe
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters.h"   // GZCOM
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "world/WorldTileMath.h"

#include <cstdlib>

namespace {

constexpr uint32_t kAudioEventClass = 0xcbc79579;
constexpr uint32_t kPlayEvent = 0xcbc78960;            // the event id
constexpr uint32_t kSoundMessageType = 0xcc1533b9;     // the message an audio event is sent as
constexpr uint32_t kEventHandlerCheatMessage = 0xac910b06; // its first word: the cheat's arguments
constexpr uint32_t kPersonIid = 0x5a69d3d5;            // cITSPerson
// The event's keys (as cCustomEventHandler2::PlayKeySound's).
enum : uint32_t {
    kNameKey = 0x2bcb73fc, kObjectIdKey = 0xabd5d0a2, kPositionKey = 0xabcb73f3, kRoomKey = 0x0c683d79,
    kLevelKey = 0x0c683d7d, kAgeKey = 0xabd5ce41, kGenderKey = 0x8bd5ce44, kPersonData58Key = 0x2bd5ce4d,
};
enum PersonField : uint32_t { kAgeData = 0x3a, kGenderData = 0x41, kPersonData58 = 0x58 };

ifaces::cIGZMessageServer2 *MessageServer() { return As<ifaces::cIGZMessageServer2>(GetCachedMessageServer()); }

using ObjectRef = cRZAutoRefCount<ifaces::cTSObject>;

// The object with the id; for 0, the selected Sim's (null without one).
ObjectRef FindEventObject(ifaces::GscObjectTable *objects, int32_t id)
{
    if (id != 0) return ObjectRef(static_cast<ifaces::cTSObject *>(objects->FindObject(id)));
    const cRZAutoRefCount<ifaces::cITSPerson> selected(objects->GetSelectedPerson());
    return ObjectRef(selected ? selected->GetSimObject() : nullptr);
}

// A Person Data word as the event keeps it: sign-extended.
uint32_t PersonWord(ifaces::cITSPerson *person, PersonField field)
{
    return static_cast<uint32_t>(static_cast<int16_t>(person->GetPersonData(field, 1)));
}

} // namespace

void cTSAudioEventCheat::Execute(nGZCommandParser::cIArguments *args)
{
    if (!GetCachedSoundProbe()) return;
    cITSGlobals *const globals = TSGlobals();
    if (!globals || args->Count() < 2) return;

    const cRZString name(args->Argument(1));
    int32_t objectId = args->Count() > 2 ? atoi(args->Argument(2)) : 0;
    const ObjectRef object = FindEventObject(globals->GetObjectTable(), objectId);
    float position[3];
    if (object) {
        objectId = static_cast<int16_t>(object->GetObjectId());
        const int32_t level = object->GetCategory();
        worldmath::FixedToPosition(position, static_cast<const int32_t *>(object->GetFixedPosition()), level);
    } else {
        GetCachedAudioListener()->GetPrimary(position);
    }

    cRZAutoRefCount<cITSAudioEvent> event;
    GZCOM()->GetClassObject(kAudioEventClass, cITSAudioEvent::kIid, event.AsPPVoid());
    if (!event) return;
    event->SetEventId(kPlayEvent);
    event->SetText(kNameKey, &name);
    event->SetUint32(kObjectIdKey, objectId);
    event->SetVector3(kPositionKey, position);
    cRZAutoRefCount<ifaces::cITSPerson> person;
    if (object) {
        event->SetUint32(kRoomKey, static_cast<uint32_t>(static_cast<int16_t>(object->GetOwnerId())));
        event->SetSint32(kLevelKey, object->GetCategory() - 1);
        if (object->QueryInterface(kPersonIid, person.AsPPVoid())) {
            event->SetUint32(kAgeKey, PersonWord(person.Get(), kAgeData));
            event->SetUint32(kGenderKey, PersonWord(person.Get(), kGenderData));
            event->SetUint32(kPersonData58Key, PersonWord(person.Get(), kPersonData58));
        }
    }

    cRZAutoRefCount<cIGZMessage2> message;
    event->QueryInterface(cIGZMessage2::kIid, message.AsPPVoid());
    message->SetType(kSoundMessageType);
    MessageServer()->MessagePost(message.Get(), false);
}

const char *cTSAudioEventCheat::GetName() { return "aev"; }

// DEVIATION(prose): 0x20fb21 the game's own text is another one.
const char *cTSAudioEventCheat::GetDescription() { return "<event name> [object id]: plays a sound event for an object or the selected Sim"; }

void cTSAudioEventHandlerCheat::Execute(nGZCommandParser::cIArguments *args)
{
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(kEventHandlerCheatMessage);
    message->SetVoid1(args);
    MessageServer()->MessageSend(message.Get());
}

const char *cTSAudioEventHandlerCheat::GetName() { return "eh"; }

// DEVIATION(prose): 0x20fb27 the game's own text is another one.
const char *cTSAudioEventHandlerCheat::GetDescription() { return "passes its arguments on to the handler of the sound events"; }
