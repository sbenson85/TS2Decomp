#include "audio/cTSAudioEvent.h"
#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/PersonServices.h"
#include "ifaces/cIGZCOM.h"
#include "ifaces/cIGZMessageServer2.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSAudioLookup.h"
#include "ifaces/cTSBehavior.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeStackElem.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "simantics/PrimTCommon.h"
#include "simantics/SimGeometry.h"
#include "world/WorldTileMath.h"

#include <cctype>
#include <cstring>

using namespace primT;

namespace {

#pragma pack(push, 1)
struct Prim17Params {
    const void *mHeader;   // +0x00
    int16_t mSoundIndex;   // +0x04
    uint16_t mPadAfterIdx; // +0x06
    uint8_t mFlags;        // +0x08
    uint8_t mPadAfterFlags; // +0x09
    uint8_t mSoundScope;   // +0x0a
    uint16_t mSoundId;     // +0x0b
};
#pragma pack(pop)
static_assert(offsetof(Prim17Params, mSoundIndex) == 0x04, "Prim17Params layout");
static_assert(offsetof(Prim17Params, mFlags) == 0x08, "Prim17Params layout");
static_assert(offsetof(Prim17Params, mSoundScope) == 0x0a, "Prim17Params layout");
static_assert(offsetof(Prim17Params, mSoundId) == 0x0b, "Prim17Params layout");

struct Vec3 {
    float x, y, z;
};
static_assert(sizeof(Vec3) == 12, "Vec3 layout");

constexpr uint32_t kInterfaceNamed = 0x5a69d3d5;
constexpr uint32_t kAudioLookupClsid = 0x1c03c383u;
constexpr uint32_t kAudioLookupIid = 0x1c03c382u;
constexpr uint32_t kAudioEventClsid = 0xcbc79579u;

// The cached message server (0x9c5a89, __cdecl).
inline void *MessageServer()
{
    return GetCachedMessageServer();
}

// A cRZString local, destroyed when the handler leaves.
struct Name {
    cRZString mString;
    Name() { mString.Construct(); }
    Name(const Name &) = delete;
    Name &operator=(const Name &) = delete;
    ~Name() noexcept { mString.Destruct(); }
};

} // namespace

uint32_t PrimTObject::Prim17(void *frame, const PrimParamView *param)
{
    const auto *params = reinterpret_cast<const Prim17Params *>(param);
    int16_t soundIndex = params->mSoundIndex;
    const uint8_t flags8 = params->mFlags;
    const bool useAltEventId = ((flags8 >> 6) & 1) != 0; // bit 6 selects alternate audio event id
    int16_t ownerWord;
    if (flags8 == 0xff) ownerWord = static_cast<int16_t>(As<ifaces::cTSObject>(this)->GetObjectId());
    else if (((flags8 >> 1) & 1) != 0) ownerWord = static_cast<int16_t>(As<ifaces::cTSTreeStackElem>(frame)->GetStackObjectId()); // 0x1c05a0
    else ownerWord = static_cast<int16_t>(As<ifaces::cTSObject>(this)->GetObjectId());
    auto *table = As<ifaces::cITSGlobals>(mContext)->GetObjectTable();
    void *ownerObject = table->FindObject(static_cast<int32_t>(ownerWord));
    const bool verbose = As<ifaces::PersonServices>(mOwner)->IsVerbose();

    Held lookup;
    if (static_cast<uint8_t>(As<ifaces::cIGZCOM>(GZCOM())->GetClassObject(kAudioLookupClsid, kAudioLookupIid, &lookup.mRef.mObject)) == 0) return 1;

    // The sound number: negative means "read it from an operand"; 10000 and 20000 select the object kind.
    bool fromOperand = false;
    if (soundIndex < 0) {
        fromOperand = true;
        soundIndex = static_cast<int16_t>(-static_cast<int32_t>(soundIndex));
    }
    void *source = nullptr;
    auto *behavior = As<ifaces::cTSBehavior>(As<ifaces::cTSTreeStackElem>(frame)->GetOwner());
    if (soundIndex >= 20000) {
        source = behavior->GetSemiGlobalSource();
        soundIndex = static_cast<int16_t>(soundIndex - 20000);
    } else if (soundIndex >= 10000) {
        source = behavior->GetGlobalSource();
        soundIndex = static_cast<int16_t>(soundIndex - 10000);
    } else {
        source = behavior->GetPrivateSource();
    }
    if (fromOperand) soundIndex = Read(params->mSoundScope, params->mSoundId);

    // (the original builds a log line " Sound: id %d, " here when the owner is verbose, and throws it away)
    auto *lookupObject = As<ifaces::cTSAudioLookup>(lookup.mRef.mObject);
    if (!lookupObject->HasSound(source, static_cast<int32_t>(soundIndex))) return 1;

    Name name;
    lookupObject->GetSoundName(&name.mString);
    // (verbose: more of the discarded log line; the owner's slot 92 is asked for the source text)
    if (verbose && ownerObject != nullptr) (void)As<ifaces::cTSObject>(ownerObject)->GetName();
    for (char &c : name.mString.mString) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); // 0x1ad167

    if (GetCachedSoundProbe() == nullptr) return 1;

    Held message;
    (void)As<ifaces::cIGZCOM>(GZCOM())->GetClassObject(kAudioEventClsid, cITSAudioEvent::kIid, &message.mRef.mObject);
    if (message.mRef.mObject == nullptr) return 1;
    cITSAudioEvent *audioEvent = static_cast<cITSAudioEvent *>(message.mRef.mObject);

    auto *table2 = As<ifaces::cITSGlobals>(mContext)->GetObjectTable();
    if (table2 != nullptr) {
        if (ownerWord == 0) ownerWord = static_cast<int16_t>(As<ifaces::cTSObject>(this)->GetObjectId());
        if (ownerWord != 0) {
            void *objectX = table2->FindObject(static_cast<int32_t>(ownerWord));
            if (objectX) As<ifaces::cTSObject>(objectX)->AddRef();
            Held objectHeld;
            objectHeld.mRef.mObject = objectX;
            if (objectX != nullptr) {
                audioEvent->AsMessage()->SetIGZUnknown(static_cast<cIGZUnknown *>(objectX));
                auto *tsObj = As<ifaces::cTSObject>(objectX);
                const uint16_t objectFlags = tsObj->GetAttribute(0x22u);
                if ((objectFlags & 2) != 0) return 1;
                if ((objectFlags & 0x10) != 0 && name.mString.StartsWith("vox", 3, true)) return 1;

                audioEvent->SetUint32(0xc683d79u, static_cast<int32_t>(static_cast<int16_t>(tsObj->GetOwnerId())));
                audioEvent->SetSint32(0xc683d7du, static_cast<int32_t>(tsObj->GetCategory()) - 1);

                // ORIGINAL-BUG: when the interface exists but the query on slot 12 fails, the position and direction
                // are sent uninitialised (stack garbage); ours sends zeros.
                Vec3 position = {0, 0, 0};
                Vec3 direction = {0, 0, 0};
                Held iface;
                if (tsObj->QueryInterface(kInterfaceNamed, &iface.mRef.mObject) == 0) {
                    const int16_t level = tsObj->GetCategory();
                    const int32_t *cell = static_cast<const int32_t *>(tsObj->GetFixedPosition());
                    worldmath::FixedToPosition(reinterpret_cast<float *>(&position), cell, level); // 0x7dcc00
                    const int32_t turns = tsObj->GetFacingNotch();
                    // 0xda77d8 (3.1415927f) * 0xda03e0 (0.25f)
                    const float angle = static_cast<float>(turns) * 3.1415927f * 0.25f;
                    direction.x = -simgeom::SineOfFloat(angle);
                    direction.y = simgeom::CosineOfFloat(angle);
                    direction.z = 0.0f;
                } else {
                    if (tsObj->IsAvailable() == 0) return 1;
                    auto *person = As<ifaces::cITSPerson>(iface.mRef.mObject);
                    audioEvent->SetUint32(0xabd5ce41u, static_cast<int32_t>(static_cast<int16_t>(person->GetPersonData(0x3au, 1u))));
                    audioEvent->SetUint32(0x8bd5ce44u, static_cast<int32_t>(static_cast<int16_t>(person->GetPersonData(0x41u, 1u))));
                    audioEvent->SetUint32(0x2bd5ce4du, static_cast<int32_t>(static_cast<int16_t>(person->GetPersonData(0x58u, 1u))));
                    {
                        HeldVirtualBase skeleton;
                        skeleton.mRef.ResetVirtualBase();
                        if (tsObj->QueryModelInterface(0xfa1c39f7u, 0xfa1c39edu, &skeleton.mRef.mObject)) {
                            // 0x10dbdd8: static-initialized Z-axis {0, 0, 1} (0x13c8c0)
                            Vec3 axis = {0.0f, 0.0f, 1.0f};
                            void *node = nGZSceneGraph::FindNodeByName( // 0xae7490
                                "root_rot", static_cast<nGZSceneGraph::cICompositionTreeNode *>(skeleton.mRef.mObject), 0xf);
                            if (node == nullptr) {
                                node = skeleton.mRef.mObject;
                                // 0x10dbdcc: static-initialized Y-axis {0, 1, 0} (0x13c870)
                                axis = {0.0f, 1.0f, 0.0f};
                            }
                            nGZSceneGraph::cRigidTransform placement =
                                static_cast<nGZSceneGraph::cICompositionTreeNode *>(node)->GetWorldTransform();
                            position = {placement.mValues[0], placement.mValues[1], placement.mValues[2]};
                            simgeom::RotateByQuaternion(reinterpret_cast<float *>(&axis), placement.Rotation());
                            direction = axis;
                        }
                        if (person->GetPersonData(0x40u, 1u) != 0) {
                            // max(position.z, 0): a NaN or negative value gives 0
                            if (!(position.z > 0.0f)) position.z = 0.0f;
                        }
                    }
                }
                audioEvent->SetVector3(0xabcb73f3u, &position.x);
                audioEvent->SetVector3(0xcbcb73f8u, &direction.x);
            }
        }
    }

    audioEvent->SetText(0x2bcb73fcu, &name.mString);
    audioEvent->SetUint32(0xabd5d0a2u, static_cast<int32_t>(ownerWord));
    audioEvent->SetEventId(useAltEventId ? 0x2bc78968u : 0xcbc78960u);
    Held reply;
    (void)audioEvent->QueryInterface(cIGZMessage2::kIid, &reply.mRef.mObject);
    static_cast<cIGZMessage2Standard *>(reply.mRef.mObject)->SetType(0xcc1533b9u);
    void *server = MessageServer();
    As<ifaces::cIGZMessageServer2>(server)->MessageSend(reply.mRef.mObject);
    return 1;
}
