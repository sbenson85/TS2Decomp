#include "game/game.h"
#include "game/original.h"
#include "gz/PadSlots.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/GscContext.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/TokenNeighborhoodTable.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cIGZMessage2Standard.h"
#include "ifaces/cIGZMessageServer2.h"
#include "ifaces/cTSObject.h"
#include "rz/ServiceGetters.h"
#include "simantics/PrimGenericSimCall.h"
#include "simantics/PrimGenericSimCallMessage.h"
#include "simantics/PrimXCommon.h"

using primX::HeldRef;
using gscmsg::MessageRef;
using gscmsg::MessageServer;

// GenericSimCall (opcode 0x01) cases, group C: the cases that post framework messages (cRZMessage2Standard, 0x2c bytes, built
// and posted to the message server 0x9c5a89) and the ones that call into cached services.

namespace {
constexpr uint32_t kDefaultResult = 1;

// The cached service behind the getter 0x259c20.
inline void *Service259C20()
{
    return CachedServiceGetter<ts2_rva_10cc8ec, 0x4cf22ab5, 0x2cf22a9b>();
}

// cITSGameStateController slot 6: the current neighbourhood's info, null when none is loaded (case 0).
struct GameStateNeighborhoodView : padslots::PadAfter<cIGZUnknown, 3> {
    virtual uint32_t GetNeighborhoodInfo() = 0; // slot 6
};

// cIGZMessage2Standard slots 12 and 17: the two pointer payloads (cases 28 and 72).
struct MessagePointerViewThrough12 : padslots::PadAfter<cIGZUnknown, 9> {
    virtual void SetVoid1(void *ptr) = 0; // slot 12
};
struct MessagePointerView : padslots::PadAfter<MessagePointerViewThrough12, 4> {
    virtual void SetVoid2(void *ptr) = 0; // slot 17
};

// cTSCASSystem slot 10 (0x5009b0): (outfit key, Sim id, wear it).
struct CASSpecialOutfitView : padslots::PadAfter<cIGZUnknown, 7> {
    virtual uint32_t ApplySpecialOutfit(const Key16 *key, uint32_t extra, uint32_t flag) = 0; // slot 10
};
} // namespace

// Case 0: posts message 0xcbea26d7 with the neighborhood in argument 0 and flags 0x40000 (| 4 if the game state controller
// has a neighborhood info and then, asked again, none); with no such neighborhood, message 0xebf16aac instead.
uint32_t GenericSimCall::Case00()
{
    const uint32_t id = static_cast<uint16_t>(Arg(0));
    MessageRef msg;
    msg.SetId(0xcbea26d7u);
    uint32_t flags = 0x40000;
    void *const holder = ContextView()->GetHolder();
    if (As<GameStateNeighborhoodView>(holder)->GetNeighborhoodInfo() != 0) {
        if (As<GameStateNeighborhoodView>(holder)->GetNeighborhoodInfo() == 0) flags |= 4;
    }
    auto *const msgView = As<ifaces::cIGZMessage2Standard>(msg.mMessage);
    msgView->SetData1(flags);
    auto *const list = ContextView()->GetNeighborhoodTable();
    void *const found = list->FindNeighborhood(id);
    if (found) {
        msgView->SetObject(found);
    } else {
        msg.SetId(0xebf16aacu);
    }
    As<ifaces::cIGZMessageServer2>(MessageServer())->MessagePost(msg.mMessage, false);
    return kDefaultResult;
}

// Cases 28 and 72 send message 0xd6: its data 1 and 2 are the *addresses* of two locals, a value the case computes and the
// ground position of an object. With no such object nothing is sent.

// Case 28: value = argument 0 times argument 2 (a word, 1 when it is 0); the object is the one for argument 1.
uint32_t GenericSimCall::Case28()
{
    MessageRef msg;
    msg.SetId(0xd6);
    int32_t value = Arg(0);
    const int16_t objectId = Arg(1);
    int16_t scale = Arg(2);
    if (scale == 0) scale = 1;
    value = static_cast<int32_t>(scale) * value;
    auto *const list = ContextView()->GetObjectTable();
    void *const object = list->FindObject(static_cast<int32_t>(objectId));
    if (object) {
        alignas(4) float block[16] = {}; // the callee fills a small block (its size is not known)
        As<ifaces::cTSObject>(object)->GetGroundPosition(block);
        As<MessagePointerView>(msg.mMessage)->SetVoid1(&value);
        As<MessagePointerView>(msg.mMessage)->SetVoid2(block);
        As<ifaces::cIGZMessageServer2>(MessageServer())->MessageSend(msg.mMessage);
    }
    return kDefaultResult;
}

// Case 72: value = argument 0 * 10000 + argument 1 (both sign-extended); the object is the one for argument 2.
uint32_t GenericSimCall::Case72()
{
    MessageRef msg;
    msg.SetId(0xd6);
    const int32_t a0 = Arg(0);
    const int32_t a1 = Arg(1);
    const int16_t objectId = Arg(2);
    int32_t value = a0 * 0x2710 + a1;
    auto *const list = ContextView()->GetObjectTable();
    void *const object = list->FindObject(static_cast<int32_t>(objectId));
    if (object) {
        alignas(4) float block[16] = {};
        As<ifaces::cTSObject>(object)->GetGroundPosition(block);
        As<MessagePointerView>(msg.mMessage)->SetVoid1(&value);
        As<MessagePointerView>(msg.mMessage)->SetVoid2(block);
        As<ifaces::cIGZMessageServer2>(MessageServer())->MessageSend(msg.mMessage);
    }
    return kDefaultResult;
}

// Case 37: posts a message with id 0xad750caa (the server is fetched first).
uint32_t GenericSimCall::Case37()
{
    void *const server = MessageServer();
    MessageRef msg;
    msg.SetId(0xad750caau);
    As<ifaces::cIGZMessageServer2>(server)->MessageSend(msg.mMessage);
    return kDefaultResult;
}

// Case 40: posts two messages (ids 0xcd91ece9 and 0xed9217de), each with argument 0 (sign-extended) as value 0.
uint32_t GenericSimCall::Case40()
{
    void *const server = MessageServer();
    {
        MessageRef msg;
        msg.SetId(0xcd91ece9u);
        As<ifaces::cIGZMessage2Standard>(msg.mMessage)->SetData1(static_cast<int32_t>(Arg(0)));
        As<ifaces::cIGZMessageServer2>(server)->MessageSend(msg.mMessage);
    }
    {
        MessageRef msg;
        msg.SetId(0xed9217deu);
        As<ifaces::cIGZMessage2Standard>(msg.mMessage)->SetData1(static_cast<int32_t>(Arg(0)));
        As<ifaces::cIGZMessageServer2>(server)->MessageSend(msg.mMessage);
    }
    return kDefaultResult;
}

// Case 44: posts a message with id 0x6cc07514, value 0 = 1 when argument 0 is zero (else 0), slot 16 with 1.
uint32_t GenericSimCall::Case44()
{
    MessageRef msg;
    msg.SetId(0x6cc07514u);
    const uint32_t flag = (Arg(0) == 0) ? 1u : 0u;
    As<ifaces::cIGZMessage2Standard>(msg.mMessage)->SetData1(flag);
    As<ifaces::cIGZMessage2Standard>(msg.mMessage)->SetData2(1u);
    As<ifaces::cIGZMessageServer2>(MessageServer())->MessageSend(msg.mMessage);
    return kDefaultResult;
}

// Case 51: posts message 0x4dd5c36c with argument 0 (sign-extended) as data 1.
uint32_t GenericSimCall::Case51()
{
    const int16_t a0 = Arg(0);
    MessageRef msg;
    msg.SetId(0x4dd5c36cu);
    As<ifaces::cIGZMessage2Standard>(msg.mMessage)->SetData1(static_cast<int32_t>(a0));
    As<ifaces::cIGZMessageServer2>(MessageServer())->MessagePost(msg.mMessage, false);
    return kDefaultResult;
}

// Case 78: puts the special outfit {0x6c4f359d, 0x4f184aa9, argument 0 | argument 1 << 16, 0} on the person (throws 0x1c
// when the object is none), by its definition's data id; argument 2 is a flag for the outfit service (0x259c20).
uint32_t GenericSimCall::Case78()
{
    HeldRef iface;
    As<ifaces::cTSObject>(mSelf)->QueryInterface(0x5a69d3d5u, &iface.mObject);
    if (!iface.mObject) Throw(0x1c);
    auto *const owner = As<ifaces::cTSObject>(mSelf)->GetObjectInfo();
    const uint32_t extra = owner->GetDataId();
    const int16_t lo = Arg(0);
    const int16_t hi = Arg(1);
    const uint32_t packed = PackWords(lo, hi);
    const uint8_t flag = Arg(2) != 0 ? 1 : 0;
    const Key16 key{{0x6c4f359du, 0x4f184aa9u, packed, 0u}};
    // The branch result is the service's answer (1 when its low byte is nonzero, else 0).
    return (As<CASSpecialOutfitView>(Service259C20())->ApplySpecialOutfit(&key, extra, static_cast<uint32_t>(flag)) & 0xff) != 0 ? 1u : 0u;
}

// Case 79: the object for argument 0 in the object table is referenced for the call; when there is one, slot 201 gets
// (0, 1, 1, 0).
uint32_t GenericSimCall::Case79()
{
    void *const object = ObjectTable()->FindObject(static_cast<int32_t>(Arg(0)));
    if (object) As<ifaces::cTSObject>(object)->AddRef(); // the holder's AddRef
    struct ReleaseGuard {
        void *mObject;
        ~ReleaseGuard() noexcept
        {
            if (mObject) As<ifaces::cTSObject>(mObject)->Release();
        }
    } guard{object};
    if (object) As<ifaces::cTSObject>(object)->ResetObjectData(0u, 1u, 1u, 0u);
    return kDefaultResult;
}
