#include "sg/cActiveAnimAttributeBase.h"

#include "game/game.h"
#include "game/vtable.h"
#include "rz/RZAutoRef.h"
#include "sg/cChannelData.h"
#include "sg/cChannelType.h"

#include <cstring>
#include "ifaces/cIGZPersistSerializable2.h"

namespace nGZSceneDBAnim {

namespace {

// The data members hold cIChannelData faces (void * in the class's layout).
cIChannelData *Data(void *face) { return static_cast<cIChannelData *>(face); }

void ReleaseData(void *face) { Data(face)->Release(); }

// The data face i (a cChannelData from the class's pool, count i + 1): made, counted into the member (the old one
// released), and given the channel type singleton Type. A throw from the construction frees the block (operator
// delete); the members' releases are the constructor's unwind, done by the caller.
template <class Type> void MakeData(void **member)
{
    cIChannelData *const data = new cChannelData;
    void *const old = *member;
    if (data != old) {
        if (data) data->AddRef();
        *member = data;
        if (old) ReleaseData(old);
    }
    Data(*member)->SetType(Type::Instance());
}

} // namespace

void cActiveAnimDataFaces::Make(void *(&data)[4])
{
    try {
        MakeData<cChannelTypeF1>(&data[0]);
        MakeData<cChannelTypeF2>(&data[1]);
        MakeData<cChannelTypeF3>(&data[2]);
        MakeData<cChannelTypeF4>(&data[3]);
    } catch (...) {
        // The constructor's unwind states 5 down to 2: the data faces released from the last (the vector and the base
        // follow, as the compiler destroys them).
        for (int i = 3; i >= 0; --i) {
            RZAutoRef holder{data[i]};
            holder.ReleaseVirtualBase();
        }
        throw;
    }
}

void cActiveAnimDataFaces::Release(void *(&data)[4])
{
    for (void *&member : data) {
        void *const face = member;
        if (face) {
            member = nullptr;
            ReleaseData(face);
        }
    }
    // The member destructors, last member first (the frame's four states carry no unwind action): a release that
    // changed a member is seen here.
    for (int i = 3; i >= 0; --i)
        if (data[i]) ReleaseData(data[i]);
}

// 0x9f6f40: cIActiveAnim slot 0. The request's slot 2 is its own Update(now) (one stack word), not a Release: the
// original tail-jumps to it with the caller's argument still on the stack.
uint32_t UpdateOwnerRequest(void *owner, int32_t now)
{
    return static_cast<cIActiveAnimOwner *>(owner)->Update(now); // the request (cIChoreoRequest::Update)
}

} // namespace nGZSceneDBAnim
