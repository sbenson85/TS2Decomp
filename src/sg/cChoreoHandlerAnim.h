#pragma once
#include "sg/cChoreoHandler.h"

#include <cstddef>
#include <cstdint>

// nGZSceneDBAnim::cChoreoHandlerAnim (lane 261124n, row CH-2): the handler of animation requests (cChoreoRequestAnim,
// kind 1). A started request's animation resource gets a skeletal animation when it has valid targets, a camera
// animation when it has camera targets (kind 10), and an attribute animation for the rest. RVAs are 1.18.0.187.
//
// The RTTI's bases: virtual cIChoreoHandlerAnim (on virtual cIChoreoHandler), then cChoreoHandler. 0x44 bytes:
//   +0x00 the primary vtable (0xe6764c: the deleting destructor 0xa23480, SetTick), +0x04 the vbptr (word 3 the
//         cIChoreoHandlerAnim part at +0x40)
//   +0x08 .. +0x2c the base's members; +0x30 the unknown (0xe67658: QI 0xa23802), +0x38 the cIChoreoHandler face
//         (0xe67668: slot 9 Handle 0xa23546, slot 15 Kind), +0x40 the cIChoreoHandlerAnim part (its vbptr only)
// The bodies cChoreoHandler gives the virtual bases' slots are their final overriders (C4250, via dominance).
#pragma warning(push)
#pragma warning(disable : 4250)
namespace nGZSceneDBAnim {

// cIChoreoHandlerAnim (iid 0xa9de6c97): no slots of its own.
class cIChoreoHandlerAnim : public virtual cIChoreoHandler {
public:
    static constexpr uint32_t kIid = 0xa9de6c97;
};

class cChoreoHandlerAnim : public virtual cIChoreoHandlerAnim, public cChoreoHandler {
public:
    static constexpr uint32_t kSize = 0x44;
    static constexpr uint32_t kKind = 2;
    // The animation request's interface (cIChoreoRequestAnim), asked of a request of kind 1.
    static constexpr uint32_t kIidRequestAnim = 0xc9de69ad;
    // The animations it makes: the framework's class ids and the interfaces asked.
    static constexpr uint32_t kClassSkeletal = 0x3c154630, kIidSkeletal = 0x5c15462c;
    static constexpr uint32_t kClassCamera = 0xcd332895, kIidCamera = 0xad332890;
    static constexpr uint32_t kClassAttribute = 0x49f5f8ab, kIidAttribute = 0x49f5f8a3;
    static constexpr uint32_t kCameraTarget = 10; // the animation target kind of a camera

    static constexpr uint32_t kClassId = 0xa9de6c9c;
    static void *Create(); // 0xa234d0: a new handler's cIGZUnknown
    static uint32_t ClassId(); // 0xa23540 (the framework's registration 0x9d0c60 asks it)
    cChoreoHandlerAnim();  // 0xa23380
    ~cChoreoHandlerAnim() override; // 0xa23430 (nothing of its own)

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0xa23810 (thunk 0xa23802): 0xa9de6c97, then the base's
    // 0xa23550 (thunk 0xa23546): an ended request goes to the base; a started request of kind 1 gets its animations.
    bool Handle(void *request, bool add) override;
    uint32_t Kind() override; // 15, shared 0x15e570: 2
};
static_assert(sizeof(cChoreoHandlerAnim) == cChoreoHandlerAnim::kSize, "cChoreoHandlerAnim layout");

struct cChoreoHandlerAnimAdapters {
    static void __fastcall Destruct(cChoreoHandlerAnim *self, void *);
    static cChoreoHandlerAnim *__fastcall DeletingDestructor(cChoreoHandlerAnim *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t riid, void **ppv);
    static bool __fastcall Handle(void *face, void *, void *request, bool add);
};

extern "C" const uint8_t AN_cChoreoHandlerAnim_Constructor;

} // namespace nGZSceneDBAnim

#pragma warning(pop)
