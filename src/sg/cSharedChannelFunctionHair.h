#pragma once
#include "sg/cSharedChannel.h"

#include <cstddef>
#include <cstdint>

namespace nGZSceneDBAnim {

// cISharedChannelFunction: a function channel's interface, on the virtual cISharedChannel (its vbptr sits after its
// vtable). The image's own tables: 0xdb514c (this one) and 0xdb5154 (its cISharedChannel).
class cISharedChannelFunction : public virtual cISharedChannel {
public:
    virtual uint32_t FunctionId() = 0; // 0: the function's id
};

// cISharedChannelFunctionHair (iid 0x8c1eb8e1): the hair function's settings, on the virtual cISharedChannelFunction
// (and through it cISharedChannel). Setters copy what they are handed bit for bit; getters answer the field or its
// address. The image's own tables: 0xe6348c (this one), 0xe634e0 (its cISharedChannel), 0xe63558 (its
// cISharedChannelFunction).
class cISharedChannelFunctionHair : public virtual cISharedChannelFunction {
public:
    virtual void SetWord84(uint32_t value) = 0;           // 0
    virtual void SetScale(float value) = 0;               // 1
    virtual void SetPlacement(const float *values) = 0;   // 2: the offset and the rotation (7 floats)
    virtual void SetMin(const float *values) = 0;         // 3 (3 floats each, 3-7)
    virtual void SetMax(const float *values) = 0;         // 4
    virtual void SetVecC0(const float *values) = 0;       // 5
    virtual void SetVecCC(const float *values) = 0;       // 6
    virtual void SetVecD8(const float *values) = 0;       // 7
    virtual void SetFlagE4(uint8_t value) = 0;            // 8
    virtual void SetFlagE5(uint8_t value) = 0;            // 9
    virtual uint32_t GetWord84() = 0;                     // 10
    virtual float GetScale() = 0;                         // 11
    virtual float *Placement() = 0;                       // 12: the offset, then the rotation
    virtual float *Min() = 0;                             // 13
    virtual float *Max() = 0;                             // 14
    virtual float *VecC0() = 0;                           // 15
    virtual float *VecCC() = 0;                           // 16
    virtual float *VecD8() = 0;                           // 17
    virtual uint8_t GetFlagE4() = 0;                      // 18
    virtual uint8_t GetFlagE5() = 0;                      // 19
};

// nGZSceneDBAnim::cSharedChannelFunctionHair (lane 261118a, row AN-2e; real C++ inheritance since lane 261122r): the
// shared half of the hair function channel, the settings a cChannelFunctionHair reads. The RTTI's bases: cSharedChannel
// (on the virtual cISharedChannel), then virtual cISharedChannelFunctionHair (on the virtual cISharedChannelFunction,
// on the virtual cISharedChannel).
//
// Layout (0x108 bytes; the compiler's, checked below):
//   +0x00 primary vtable (the image's 0xe63560: 0 the deleting destructor, 1 Owner (folded), 2 cSharedChannel's
//         SetFlag)
//   +0x04 vbptr (the image's 0xe63640 {-4, 0xe8, 0xf0, 0xfc}: words 1-3 the three faces below)
//   +0x08..+0x83 cSharedChannel's fields      +0x84..+0xe5 the settings
//   +0xe8 vtordisp, +0xec the cISharedChannel face (the image's 0xe63570, 29 slots)
//   +0xf0 vtordisp, +0xf4 the cISharedChannelFunction face (the image's 0xe635e8, 1 slot), its vbptr +0xf8 (0xe63650)
//   +0xfc vtordisp, +0x100 the hair face (the image's 0xe635f0, 20 slots), its vbptr +0x104 (0xe63658)
//
// The image's face bodies take `this` = the face's static place (object + 0xec, + 0xf4, + 0x100) behind vtordisp
// thunks that are not ours; the hooks reach our overrides through cSharedChannelFunctionHairAdapters.
class cSharedChannelFunctionHair : public cSharedChannel, public virtual cISharedChannelFunctionHair {
public:
    static constexpr uint32_t kVTable = 0xe63560;      // the image's primary vtable
    static constexpr uint32_t kFaceVTable = 0xe63570;  // the cISharedChannel face, 29 slots
    static constexpr uint32_t kFace2VTable = 0xe635e8; // the cISharedChannelFunction face, 1 slot
    static constexpr uint32_t kHairVTable = 0xe635f0;  // the hair face, 20 slots
    static constexpr uint32_t kVbTable = 0xe63640;
    static constexpr uint32_t kSize = 0x108;
    static constexpr int32_t kFaceOffset = 0xec;       // the cISharedChannel face's static place
    static constexpr int32_t kFunctionFaceOffset = 0xf4; // the cISharedChannelFunction face's
    static constexpr int32_t kHairFaceOffset = 0x100;  // the hair face's

    // 0x9e6a20 (ret 4): cSharedChannel's constructor, then the settings' defaults: +0x84 1, the scale 1, the offset 0,
    // the rotation (0, 0, 0, 1), the minima -FLT_MAX, the maxima FLT_MAX, +0xc0 0, +0xcc 35 and +0xd8 10 (three floats
    // each), both flag bytes 0.
    cSharedChannelFunctionHair();
    // 0x9e6c10: nothing of its own; cSharedChannel's destructor.
    ~cSharedChannelFunctionHair() override;           // primary slot 0: the deleting destructor 0x9e6c80
    cSharedChannelFunctionHair(const cSharedChannelFunctionHair &) = delete;
    cSharedChannelFunctionHair &operator=(const cSharedChannelFunctionHair &) = delete;

    // 0x9e6d20 (cdecl, EH): a new object; returns its cISharedChannel face, or null when the allocation fails.
    static cISharedChannel *Create();

    // ---- cISharedChannel (this = object + 0xec); the slots not named here are cSharedChannel's ----
    // 0, 0x9e6e50: false with no ppv; iid 0x8c1eb8e1 gives the hair face, 0xac1eb603 the cISharedChannelFunction face,
    // each AddRef'd (slot 1); any other iid goes to cSharedChannel's.
    bool QueryInterface(uint32_t riid, void **ppv) override;
    void Read(ifaces::cIGZPersistReader *reader) override;        // 3, 0x9e6ee0: ReadHair's work
    cPersistTypeInfo GetTypeInfo() override;                      // 4, 0x9e7230: "cSharedChannelFunctionHair", count 2
    void Write(ifaces::cIGZPersistWriter *writer) override;       // 5, 0x9e7310: WriteHair's work
    bool IsConstant() override;                                   // 12, 0x9e6d00: primary slot 2 told false; false
    void Collapse() override;                                     // 13 (shared body): nothing
    // 14 (shared body, ret 0x10; the image returns nothing): nothing.
    uint32_t ForEachBetween(float from, float to, float step, uint32_t visitor) override;
    uint32_t ApplyCached(float time, uint32_t a, uint32_t b, uint32_t c) override; // 17 (shared body: `xor al, al`): 0
    uint32_t Apply(float time, int32_t *ids, void *out) override;           // 18 (shared body: `xor al, al`): 0
    float Duration() override;                                    // 26 (shared body): 2147483392
    uint32_t ReplacesBase() override;                                   // 27 (shared body: `mov al, 1`): 1; see cISharedChannel

    // ---- cISharedChannelFunction (this = object + 0xf4) ----
    uint32_t FunctionId() override;                               // 0, 0x9e6ce0: 0xcc1e854c

    // ---- cISharedChannelFunctionHair (this = object + 0x100); the bodies the image shares are under 5 bytes ----
    void SetWord84(uint32_t value) override;                      // 0 (shared)
    void SetScale(float value) override;                          // 1 (shared)
    void SetPlacement(const float *values) override;              // 2, 0x9e71e0
    void SetMin(const float *values) override;                    // 3, 0x9e7190
    void SetMax(const float *values) override;                    // 4, 0x9e7170
    void SetVecC0(const float *values) override;                  // 5, 0x9e7110
    void SetVecCC(const float *values) override;                  // 6, 0x9e7210
    void SetVecD8(const float *values) override;                  // 7, 0x9e7130
    void SetFlagE4(uint8_t value) override;                       // 8 (shared)
    void SetFlagE5(uint8_t value) override;                       // 9, 0x9e71c0
    uint32_t GetWord84() override;                                // 10 (shared)
    float GetScale() override;                                    // 11 (4 bytes)
    float *Placement() override;                                  // 12 (4 bytes)
    float *Min() override;                                        // 13 (4 bytes)
    float *Max() override;                                        // 14 (4 bytes)
    float *VecC0() override;                                      // 15 (4 bytes)
    float *VecCC() override;                                      // 16 (shared)
    float *VecD8() override;                                      // 17 (shared)
    uint8_t GetFlagE4() override;                                 // 18 (4 bytes)
    uint8_t GetFlagE5() override;                                 // 19 (4 bytes)

    // Read's and Write's bodies with the image's eax (the slots return nothing; the hooks' adapters pass it on).
    uint32_t ReadHair(ifaces::cIGZPersistReader *reader);
    uint32_t WriteHair(ifaces::cIGZPersistWriter *writer);

    // What cChannelFunctionHair::Update reads through the hair slots (cISharedHairSettingsView).
    uint32_t mMode;             // +0x84 (stream word, hair slots 0 and 10): 1 takes the "mode 1" spring and damping constants
    float mScale;                 // +0x88 (hair slots 1 and 11): the mass the spring and damping forces are divided by
    float mOffset[3];             // +0x8c (with the rotation: hair slots 2 and 12)
    float mRotation[4];           // +0x98
    float mMin[3];                // +0xa8 (hair slots 3 and 13; default -FLT_MAX)
    float mMax[3];                // +0xb4 (hair slots 4 and 14; default FLT_MAX)
    float mAnchor[3];              // +0xc0 (hair slots 5 and 15)
    float mSpring[3];              // +0xcc (hair slots 6 and 16): default 35; Update asks for it, then uses its own tunable
    float mDamping[3];              // +0xd8 (hair slots 7 and 17): default 10; asked for and dropped like mSpring
    uint8_t mUsesNoise;              // +0xe4 (hair slots 8 and 18)
    uint8_t mDisabled;              // +0xe5 (hair slots 9 and 19)
};
static_assert(sizeof(cSharedChannelFunctionHair) == cSharedChannelFunctionHair::kSize &&
                  offsetof(cSharedChannelFunctionHair, mMode) == 0x84 &&
                  offsetof(cSharedChannelFunctionHair, mScale) == 0x88 &&
                  offsetof(cSharedChannelFunctionHair, mOffset) == 0x8c &&
                  offsetof(cSharedChannelFunctionHair, mRotation) == 0x98 &&
                  offsetof(cSharedChannelFunctionHair, mMin) == 0xa8 &&
                  offsetof(cSharedChannelFunctionHair, mMax) == 0xb4 &&
                  offsetof(cSharedChannelFunctionHair, mAnchor) == 0xc0 &&
                  offsetof(cSharedChannelFunctionHair, mSpring) == 0xcc &&
                  offsetof(cSharedChannelFunctionHair, mDamping) == 0xd8 &&
                  offsetof(cSharedChannelFunctionHair, mUsesNoise) == 0xe4 &&
                  offsetof(cSharedChannelFunctionHair, mDisabled) == 0xe5,
              "cSharedChannelFunctionHair layout");

// The type id 0x8c1eb8dc (0x9e6d90, cdecl, no arguments).
uint32_t FunctionHairTypeId();

// The RVA hooks' entry points (src/hook/tables/AnimChannels.cpp): each the class's member, called qualified, `this`
// from the static place of the face the image's body takes (object + 0xec for the cISharedChannel face, + 0xf4 for the
// cISharedChannelFunction face, + 0x100 for the hair face); the object-level ones take the object.
struct cSharedChannelFunctionHairAdapters {
    using Object = cSharedChannelFunctionHair;
    static void __fastcall Destruct(Object *self, void *);                                              // 0x9e6c10
    static Object *__fastcall DeletingDestructor(Object *self, void *, uint32_t flags);                 // 0x9e6c80
    static bool __fastcall QueryInterface(void *face, void *, uint32_t riid, void **ppv);              // 0x9e6e50
    static uint32_t __fastcall Read(void *face, void *, ifaces::cIGZPersistReader *reader);             // 0x9e6ee0
    static SharedChannelTypeName *__fastcall GetTypeName(void *face, void *, SharedChannelTypeName *out); // 0x9e7230
    static uint32_t __fastcall Write(void *face, void *, ifaces::cIGZPersistWriter *writer);            // 0x9e7310
    static bool __fastcall IsConstant(void *face, void *);                                              // 0x9e6d00
    static uint32_t __fastcall FunctionId(void *function, void *);                                      // 0x9e6ce0
    static void __fastcall SetPlacement(void *hair, void *, const float *values);                       // 0x9e71e0
    static void __fastcall SetMin(void *hair, void *, const float *values);                             // 0x9e7190
    static void __fastcall SetMax(void *hair, void *, const float *values);                             // 0x9e7170
    static void __fastcall SetVecC0(void *hair, void *, const float *values);                           // 0x9e7110
    static void __fastcall SetVecCC(void *hair, void *, const float *values);                           // 0x9e7210
    static void __fastcall SetVecD8(void *hair, void *, const float *values);                           // 0x9e7130
    static void __fastcall SetFlagE5(void *hair, void *, uint8_t value);                                // 0x9e71c0
};

// The constructor's hook: our compiler's constructor (thiscall, the most-derived flag on the stack, ret 4), by a C
// name the linker resolves (/alternatename in cSharedChannelFunctionHair.cpp). A code address.
extern "C" const uint8_t AN_cSharedChannelFunctionHair_Constructor;

} // namespace nGZSceneDBAnim
