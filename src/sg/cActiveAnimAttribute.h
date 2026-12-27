#pragma once
#include "sg/cActiveAnimAttributeBase.h"

// nGZSceneDBAnim::cActiveAnimAttribute (lane 261121e, row AN-6b; real C++ inheritance since lane 261122i): the cActiveAnim
// subclass for attribute channels. Its layout and what it shares with its twin cActiveAnimCamera: sg/cActiveAnimAttributeBase.h.
// The slots' arguments are passed untyped (as the hooks hand them on); the bodies call them through their interfaces
// (cFindAttributeNodesTraversal, cIChoreoQueue, cIChoreoRequest, the channel and outlet faces). docs/subsystems/animation.md
// section 3. RVAs are 1.18.0.187.
// The overrides of the virtual bases' slots run with `this` the base's static place (object + 0x54, + 0x5c) behind the
// compiler's vtordisp thunks, as the image's bodies do; the hooks reach them through cActiveAnimAttributeAdapters.
namespace nGZSceneDBAnim {

// C4250: cActiveAnim's overrides of the virtual bases' slots are inherited "via dominance", which is the intent.
#pragma warning(push)
#pragma warning(disable : 4250)
class cActiveAnimAttribute : public cActiveAnim, public virtual cIActiveAnimAttribute {
public:
    static constexpr uint32_t kSize = 0x68;
    static constexpr bool kCamera = false;
    using Interface = cIActiveAnimAttribute;
    static constexpr uint32_t kIid = 0x49f5f8a3; // the Interface's
    // The virtual bases' static places (the adapters' distances).
    static constexpr int32_t kUnknown = 0x54, kFace = 0x5c;

    // 0x9ff0b0 (no arguments): a new object (0x68 bytes, freed again if the constructor throws), constructed as the
    // most-derived class; its cIGZUnknown through the cIActiveAnimAttribute (null when the address is null).
    static void *Create();

    // 0x9febe0 (__thiscall, ret 4: the most-derived flag): the virtual bases' vtables and vbptrs when most-derived, the
    // base's constructor, the class's vtables and vtordisps, the members zero, then the four data faces made in turn.
    // The unwind releases the data faces made (the last first), destroys the vector, then the base.
    cActiveAnimAttribute();
    // 0x9fef20: the class's vtables and vtordisps back, the traversals released, the data faces released (twice: see
    // cActiveAnimDataFaces::Release), the vector destroyed, then the base's destructor. Nothing is cleaned up when a call
    // throws (the image's frame has no unwind action; its releases cannot throw).
    ~cActiveAnimAttribute() noexcept(false) override; // primary slot 0 (the deleting destructor 0x9ff090)

    // Primary slot 9, 0x9ff870 (ret 0x1c; `this` is not read). Looks through the traversal `nodes` for the node whose
    // attribute ids under `key` include one named `name` (and, unless `category` is "*", whose first name is
    // `category`). On that node it looks for an extension answering 0x6ce2f848 with the same names and `base`'s slot 3
    // identity, else makes a cChannelUberOutletAttribute from the framework, names it, gives it to `owner` and the node.
    // *out is that outlet (counted); with no matching node it is null.
    virtual void FindOutlet(void *owner, void *nodes, const char *category, const char *name, uint32_t key, void *base,
                            void **out);
    // Primary slot 10, 0x9ff590 (ret 0x14). Makes the channel (a cChannelUberAttribute from the framework) for `outlet`'s
    // component count, adds it to this animation, counts `target` into it, sets its mode (4; 9 when the target answers
    // 0xac1eb603 and a link object takes `owner`; 5 when the target has data, copied into the channel), opens it
    // (original 0xa26750 with the link) and gives it to the outlet's face. `flag` marks a 0x4485a8db target.
    virtual void MakeChannel(void *owner, void *node, void *target, void *outlet, uint8_t flag);

    // cIGZUnknown (this = object + 0x54). 0x9ff540 (ret 8): 0x49f5f8a3 answers the cIActiveAnimAttribute (+0x64),
    // counted; every other id is the base's.
    bool QueryInterface(uint32_t riid, void **ppv) override;

    // cIActiveAnim (this = object + 0x5c).
    // Slot 0, the shared 0x9f6f40 (UpdateOwnerRequest): the owner's update.
    uint32_t Advance(int32_t now) override;
    // Slot 10, 0x9ff130 (vtordisp thunk 0x9ff126): goes through the node's children's entries, finding or making the
    // traversal for each key and asking the object's slots 9 and 10 for the outlet and channel.
    void Update() override;

    cActiveAnim::RefVector mTraversals; // +0x34
    void *mData[4] = {};                // +0x40 the data faces (counts 1, 2, 3, 4)
};
#pragma warning(pop)

static_assert(sizeof(cActiveAnimAttribute) == cActiveAnimAttribute::kSize &&
                  offsetof(cActiveAnimAttribute, mTraversals) == 0x34 && offsetof(cActiveAnimAttribute, mData) == 0x40,
              "cActiveAnimAttribute layout");

// The hook entries' targets: the image's entry points, each the class's member called qualified (no dispatch).
struct cActiveAnimAttributeAdapters {
    static void __fastcall Destruct(cActiveAnimAttribute *self, void *);
    static cActiveAnimAttribute *__fastcall DeletingDestructor(cActiveAnimAttribute *self, void *, uint32_t flags);
    static void __fastcall FindOutlet(cActiveAnimAttribute *self, void *, void *owner, void *nodes, const char *category,
                                      const char *name, uint32_t key, void *base, void **out);
    static void __fastcall MakeChannel(cActiveAnimAttribute *self, void *, void *owner, void *node, void *target,
                                       void *outlet, uint8_t flag);
    // The face's bodies (face = object + 0x5c) and the unknown's (unknown = object + 0x54). Advance is the body both
    // classes' vtables share in the image (0x9f6f40): the Camera's object has the same layout, so its calls of the
    // image's body land here too.
    static uint32_t __fastcall Advance(void *face, void *, int32_t now);
    static void __fastcall Update(void *face, void *);
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t riid, void **ppv);
};

// The compiler's constructor (`??0cActiveAnimAttribute@nGZSceneDBAnim@@QAE@XZ`, thiscall with the most-derived flag,
// ret 4), named for the linker (docs/standalone-shape.md, lane OE): the hook on 0x9febe0.
extern "C" const uint8_t AN_cActiveAnimAttribute_Constructor;

} // namespace nGZSceneDBAnim
