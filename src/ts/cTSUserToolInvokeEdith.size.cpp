// The tool that opens an object in Edith (src/ts/cTSUserToolInvokeEdith.h). Built for size, as the original is.
#include "ts/cTSUserToolInvokeEdith.h"

#include "ifaces/cTSObject.h"
#include "sg/cObject.h"
#include "ui/cTSMainToolbarInternal.h"

namespace {

constexpr uint32_t kMouseClick = 4;           // OnMouseEventInternal's eventType
constexpr uint32_t kEditObjectMessage = 0x85; // with the object's id

} // namespace

// 0x685f0e
cTSUserToolInvokeEdith::cTSUserToolInvokeEdith() = default;

// 0x685f26
cTSUserToolInvokeEdith::~cTSUserToolInvokeEdith() noexcept = default;

// 0x685f50
cIGZUnknown *__cdecl cTSUserToolInvokeEdith::Create() { return new cTSUserToolInvokeEdith; }

// 0x685f82
uint32_t cTSUserToolInvokeEdith::UnidentifiedSlot15() { return kClassId; }

// 0x685f88
uint32_t cTSUserToolInvokeEdith::OnMouseEventInternal(uint32_t, uint32_t eventType, const int32_t *pos)
{
    if (eventType != kMouseClick) return false;
    nTSSG::cIObject *object = nullptr;
    if (FindObjectAt(pos[0], pos[1], &object)) {
        const auto message = toolbar::NewMessage(kEditObjectMessage);
        message->SetData1(static_cast<int16_t>(object->GetOwner()->GetObjectId()));
        toolbar::MessageServer()->MessageSend(message.Get());
    }
    return true;
}

// 0x68604f
bool cTSUserToolInvokeEdith::FindObjectAt(int32_t x, int32_t y, nTSSG::cIObject **object)
{
    *object = PickObject(x, y, false, nullptr, nullptr);
    return *object != nullptr;
}
