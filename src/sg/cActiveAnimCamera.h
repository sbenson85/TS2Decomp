#pragma once
#include "sg/cActiveAnimAttributeBase.h"

// nGZSceneDBAnim::cActiveAnimCamera (lane 261121e, row AN-6b; real C++ inheritance since lane 261122i): the twin of
// cActiveAnimAttribute (sg/cActiveAnimAttribute.h) for camera channels, declared alike; layout and shared parts in
// sg/cActiveAnimAttributeBase.h. Its slots' bodies are the shared cActiveAnimOutletBodies (src/sg/cActiveAnimAttribute.cpp),
// which differ from the Attribute's in these places, found by diffing the listings (slot 9 0x9f77d0 against 0x9ff870, slot
// 10 0x9f7520 against 0x9ff590, face slot 10 0x9f7000 against 0x9ff130; the frames' FuncInfo unwind maps are the same
// shape and the same actions):
//   slot 9: the constant "*" is at 0xe64a80 (the same text); the new outlet's SetNames gets the matched entry's first
//           name, asked again of the iterator, where the Attribute passes `category`.
//   slot 10: no fifth argument (ret 0x10), so no 0x4485a8db / +0x8c / +0x90 block.
//   face slot 10: no node slot 46 call (no flag); a child is taken when its slot 28 is 0xa (the Attribute: slot 29 is 0);
//           the entry's name is always built from slot 19; slot 10 is called with four arguments.
// QueryInterface differs only in the interface id (0xad332890). RVAs are 1.18.0.187.
namespace nGZSceneDBAnim {

#pragma warning(push)
#pragma warning(disable : 4250) // cActiveAnim's overrides inherited via dominance (the intent)
class cActiveAnimCamera : public cActiveAnim, public virtual cIActiveAnimCamera {
public:
    static constexpr uint32_t kSize = 0x68;
    static constexpr bool kCamera = true;
    using Interface = cIActiveAnimCamera;
    static constexpr uint32_t kIid = 0xad332890; // the Interface's
    static constexpr int32_t kUnknown = 0x54, kFace = 0x5c;

    // 0x9f6f70: a new object, its cIGZUnknown through the cIActiveAnimCamera (null when the address is null).
    static void *Create();
    // 0x9f6a30 (ret 4: the most-derived flag), as the Attribute's.
    cActiveAnimCamera();
    // 0x9f6d70, as the Attribute's.
    ~cActiveAnimCamera() noexcept(false) override; // primary slot 0 (the deleting destructor 0x9f6ee0)

    // Primary slot 9, 0x9f77d0 (ret 0x1c; `this` is not read).
    virtual void FindOutlet(void *owner, void *nodes, const char *category, const char *name, uint32_t key, void *base,
                            void **out);
    // Primary slot 10, 0x9f7520 (ret 0x10; `this` is read).
    virtual void MakeChannel(void *owner, void *node, void *target, void *outlet);

    // cIGZUnknown (this = object + 0x54), 0x9f74a0 (ret 8): 0xad332890 answers the cIActiveAnimCamera, counted.
    bool QueryInterface(uint32_t riid, void **ppv) override;
    // cIActiveAnim (this = object + 0x5c): slot 0 the shared 0x9f6f40 (hooked through the Attribute's adapter), slot 10
    // 0x9f7000 (vtordisp thunk 0x9f6ff1).
    uint32_t Advance(int32_t now) override;
    void Update() override;

    cActiveAnim::RefVector mTraversals; // +0x34
    void *mData[4] = {};                // +0x40 the data faces (counts 1, 2, 3, 4)
};
#pragma warning(pop)

static_assert(sizeof(cActiveAnimCamera) == cActiveAnimCamera::kSize && offsetof(cActiveAnimCamera, mTraversals) == 0x34 &&
                  offsetof(cActiveAnimCamera, mData) == 0x40,
              "cActiveAnimCamera layout");

struct cActiveAnimCameraAdapters {
    static void __fastcall Destruct(cActiveAnimCamera *self, void *);
    static cActiveAnimCamera *__fastcall DeletingDestructor(cActiveAnimCamera *self, void *, uint32_t flags);
    static void __fastcall FindOutlet(cActiveAnimCamera *self, void *, void *owner, void *nodes, const char *category,
                                      const char *name, uint32_t key, void *base, void **out);
    static void __fastcall MakeChannel(cActiveAnimCamera *self, void *, void *owner, void *node, void *target, void *outlet);
    static void __fastcall Update(void *face, void *);
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t riid, void **ppv);
};

// The compiler's constructor (`??0cActiveAnimCamera@nGZSceneDBAnim@@QAE@XZ`): the hook on 0x9f6a30.
extern "C" const uint8_t AN_cActiveAnimCamera_Constructor;

} // namespace nGZSceneDBAnim
