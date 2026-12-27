#include "ts/cTSBusinessObject.h"

#include "ifaces/cITSPerson.h"
#include "ts/TSNeighborhoodHelpers.h" // GetLotBusinessInfo
#include "ts/cTSNeighbor.h"

namespace {

// Person data of a Sim on the lot, and attribute of a neighbour: the number of the lot whose business they work for.
constexpr uint32_t kEmployer = 0xc3;

} // namespace

cITSBusinessObject *__cdecl cTSBusinessObject::Create() { return new cTSBusinessObject; }

bool cTSBusinessObject::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid != cITSBusinessObject::kIid) return cRZUnknown::QueryInterface(riid, out);
    *out = static_cast<cITSBusinessObject *>(this);
    AddRef();
    return true;
}

int32_t cTSBusinessObject::GetOwnerId() { return OwnerOfLot(GetLotNumber()); }

bool cTSBusinessObject::IsEmployee(ifaces::cITSPerson *person)
{
    if (!person || !IsLoaded()) return false;
    const auto employer = static_cast<int16_t>(person->GetPersonData(kEmployer, 1));
    return employer == GetLotNumber();
}

bool cTSBusinessObject::IsNeighborEmployee(cITSNeighbor *neighbor)
{
    if (!neighbor || !IsLoaded()) return false;
    const auto employer = static_cast<int16_t>(neighbor->GetAttribute(kEmployer));
    return employer == GetLotNumber();
}

bool cTSBusinessObject::Load(int32_t lotNumber)
{
    if (IsLoaded()) {
        if (GetLotNumber() == lotNumber) return true;
        Unload();
    }
    if (GetLotBusinessInfo(mInfo.AsOut(), static_cast<uint32_t>(lotNumber))) mLotNumber = lotNumber;
    GetWageFactors(&mWageFactors);
    return IsLoaded();
}

void cTSBusinessObject::Unload()
{
    mLotNumber = 0;
    mInfo.AsPPVoid(); // let go of
}
