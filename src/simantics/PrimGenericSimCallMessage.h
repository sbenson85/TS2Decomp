#pragma once
// Message helpers shared by the GenericSimCall case files: the cached message server and a message kept in a case's frame.
#include "game/game.h"
#include "game/vtable.h"
#include "gz/cIGZUnknown.h"
#include "simantics/PrimGenericSimCallOriginals.h"
#include "rz/RZMemory.h"
#include "rz/cRZMessage2Standard.h"
#include "simantics/PrimXCommon.h"

#include <cstdint>
#include "ifaces/cIGZMessage2Standard.h"

namespace gscmsg {

// The cached message server (0x9c5a89, __cdecl); still an original call.
inline void *MessageServer()
{
    return gscorig::MessageServer();
}

// A message kept in the case's frame: a new cRZMessage2Standard (RZMemory), referenced once (slot 1) when the allocation
// succeeded, released (slot 2) when the case returns or throws. mMessage is null when the allocation failed; the cases then
// call through it anyway, as the original does.
struct MessageRef {
    void *mMessage = nullptr;
    MessageRef()
    {
        mMessage = new cRZMessage2Standard;
        if (mMessage) As<cIGZUnknown>(mMessage)->AddRef();
    }
    MessageRef(const MessageRef &) = delete;
    MessageRef &operator=(const MessageRef &) = delete;
    ~MessageRef() noexcept
    {
        if (mMessage) As<cIGZUnknown>(mMessage)->Release();
    }
    void SetId(uint32_t id) { As<ifaces::cIGZMessage2Standard>(mMessage)->SetType(id); }
};

} // namespace gscmsg
