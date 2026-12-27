#pragma once
#include "sg/cChoreoHandler.h"

#include <cstddef>
#include <cstdint>

// nGZSceneDBAnim::cChoreoHandlerEvent (lane 261215p, class 0xc8ebf859, interface cIChoreoHandlerEvent 0xc8ebf854):
// The choreography handler for animation events (kind 4). For started animation (kind 1) or locomotion (kind 2)
// requests that have a locomotion path (when QI'd for cIChoreoRequestLoco) or an animation resource (otherwise), it
// creates a cActiveAnimEvent (class 0xc8ebff4d, iid 0xc8ebff47) and inserts it into the handler list. RVAs are
// 1.18.0.187.
//
// The RTTI's bases: virtual cIChoreoHandlerEvent (on virtual cIChoreoHandler), then cChoreoHandler. 0x44 bytes:
//   +0x00 primary vtable (0xe67938: deleting destructor 0xa24a80, SetTick), +0x04 vbptr (0xe67994)
//   +0x08 .. +0x2b base members
//   +0x2c vtordisp, +0x30 cIGZUnknown (0xe67944: QI 0xa24ca0 behind fused vtordisp thunk 0xa24c89)
//   +0x34 vtordisp, +0x38 cIChoreoHandler (0xe67954: slot 9 Handle 0xa24b20 behind thunk 0xa24b16, slot 15 Kind 4)
//   +0x3c cIChoreoHandler vbptr (0xe679a4)
//   +0x40 cIChoreoHandlerEvent vbptr (0xe679ac)
// The bodies cChoreoHandler gives the virtual bases' slots are their final overriders (C4250, via dominance).
#pragma warning(push)
#pragma warning(disable : 4250)
namespace nGZSceneDBAnim {

// cIChoreoHandlerEvent (iid 0xc8ebf854): no slots of its own, only a vbptr to cIChoreoHandler (and cIGZUnknown).
class cIChoreoHandlerEvent : public virtual cIChoreoHandler {
public:
    static constexpr uint32_t kIid = 0xc8ebf854;
};

class cChoreoHandlerEvent : public virtual cIChoreoHandlerEvent, public cChoreoHandler {
public:
    static constexpr uint32_t kSize = 0x44;
    static constexpr uint32_t kKind = 4;
    static constexpr uint32_t kClassId = 0xc8ebf859;
    static constexpr int32_t kUnknown = 0x30, kFace = 0x38; // virtual base offsets (vtables paired in tests/vt_pairs.cpp)
    static constexpr uint32_t kIidRequestLoco = 0xdc1d0085;
    static constexpr uint32_t kClassEvent = 0xc8ebff4d, kIidEvent = 0xc8ebff47;

    static void *Create(); // 0xa24aa0: a new handler's cIGZUnknown
    cChoreoHandlerEvent(); // 0xa24980
    ~cChoreoHandlerEvent() override; // 0xa24a30 body; deleting destructor 0xa24a80

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0xa24ca0 (behind fused thunk 0xa24c89)
    bool Handle(void *request, bool add) override;           // 0xa24b20 (behind thunk 0xa24b16)
    uint32_t Kind() override;                                // slot 15, folded 0x155a00: 4
};
static_assert(sizeof(cChoreoHandlerEvent) == cChoreoHandlerEvent::kSize, "cChoreoHandlerEvent layout");

struct cChoreoHandlerEventAdapters {
    static void __fastcall Destruct(cChoreoHandlerEvent *self, void *);
    static cChoreoHandlerEvent *__fastcall DeletingDestructor(cChoreoHandlerEvent *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t riid, void **ppv);
    static bool __fastcall Handle(void *face, void *, void *request, bool add);
};

// The compiler's constructor (`??0cChoreoHandlerEvent@nGZSceneDBAnim@@QAE@XZ`): the hook on 0xa24980.
extern "C" const uint8_t AN_cChoreoHandlerEvent_Constructor;

} // namespace nGZSceneDBAnim
#pragma warning(pop)
