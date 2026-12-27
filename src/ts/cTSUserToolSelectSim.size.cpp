// The tool that selects a Sim (src/ts/cTSUserToolSelectSim.h). Built for size, as the original is.
#include "ts/cTSUserToolSelectSim.h"

#include "gz/cRZAutoRefCount.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "sg/cIPerson.h"
#include "sg/cObject.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSPerson.h"
#include "ui/cTSUIBridge.h"

namespace {

constexpr uint32_t kButtonDown = 4;

bool IsPerson(nTSSG::cIObject *model)
{
    void *person = nullptr;
    if (!static_cast<cIEdithObjectAggregate *>(model)->QueryInterface(nTSSG::cIPerson::kIid, &person)) return false;
    static_cast<cIEdithObjectAggregate *>(static_cast<nTSSG::cIPerson *>(person))->Release();
    return true;
}

} // namespace

// 0x68b4b7
cTSUserToolSelectSim::cTSUserToolSelectSim() = default;

// 0x68b4cf
cTSUserToolSelectSim::~cTSUserToolSelectSim() noexcept = default;

// 0x68b4f9
cIGZUnknown *__cdecl cTSUserToolSelectSim::Create() { return new cTSUserToolSelectSim; }

// 0x68b52b
uint32_t cTSUserToolSelectSim::UnidentifiedSlot15() { return kClassId; }

// 0x68b531
uint32_t cTSUserToolSelectSim::OnMouseEventInternal(uint32_t, uint32_t eventType, const int32_t *pos)
{
    if (eventType != kButtonDown) return false;
    float point[3];
    nTSSG::cIObject *const model = PickObject(pos[0], pos[1], false, point, nullptr);
    if (!model || !IsPerson(model)) return false;

    if (ifaces::cTSObject *const object = model->GetOwner()) {
        cRZAutoRefCount<cITSPerson> sim;
        if (object->QueryInterface(cITSPerson::kIid, sim.AsPPVoid()))
            static_cast<cITSUIBridge *>(TSGlobals()->GetUIBridge())->SelectPerson(object->GetObjectInfo()->GetDataId());
    }
    return true;
}
