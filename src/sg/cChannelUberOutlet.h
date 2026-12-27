#pragma once

#include "game/owned.h"
#include "rz/cRZString.h"
#include "sg/cExtension.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

struct cPersistTypeInfo;

namespace nGZSceneDBAnim {

class cChannelUber;

// A derived outlet's fixed-size pool as the image keeps it (the four words from 0x1064314 / 0x1064604): the element
// size, the block's byte size, the list of blocks and the free list. The .data starts the sizes and leaves the lists
// empty.
template <uint32_t ElementSize, uint32_t BlockBytes> struct cOutletPool {
    uint32_t elementSize = ElementSize;
    uint32_t blockBytes = BlockBytes;
    void *blocks = nullptr;
    void *freeList = nullptr;
};

// cIChannelUberOutlet (iid 0x0bb901db): the face an animated node's channels feed (row AN-6; the hook rows below). Its
// own vtable of 30 slots and its own vbptr to the cIGZUnknown virtual base; the derived outlets (Q, XYZ, Attribute)
// extend it with their own faces.
class cIChannelUberOutlet : public virtual cIGZUnknown {
public:
    virtual nGZSceneGraph::cIExtension *GetExtensionConst() = 0;                    // 0
    virtual nGZSceneGraph::cIExtension *GetExtension() = 0;                         // 1
    virtual void Apply(uint32_t time) = 0;                                          // 2: the derived outlet's
    virtual void SetTag(void *tag) = 0;                                             // 3
    virtual void SetNodeDepth(nGZSceneGraph::cICompositionTreeNode *node,
                              const nGZSceneGraph::cICompositionTreeNode *root) = 0; // 4
    virtual void SetFlag(uint8_t flag) = 0;                                         // 5
    virtual void *SetName(const char *name) = 0;                                    // 6
    virtual void SetBinding(void *binding) = 0;                                     // 7
    virtual void EvaluateLayers(uint32_t time) = 0;                                 // 8
    virtual void EvaluateSpecialLayers(uint32_t time) = 0;                          // 9
    virtual cChannelUber *GetChannel(int32_t index) = 0;                            // 10
    virtual void AddChannel(cChannelUber *channel, uint32_t layer, int32_t mode) = 0; // 11
    virtual void RemoveChannel(int32_t index) = 0;                                  // 12
    virtual void AddAdditiveChannel(cChannelUber *channel, uint32_t layer) = 0;     // 13
    virtual void RemoveAdditiveChannel(int32_t index) = 0;                          // 14
    virtual void SetReverseComposition(uint8_t reverseComposition) = 0;             // 15
    virtual void SetFirstWeights(const float *weights) = 0;                         // 16
    virtual void SetSecondWeights(const float *weights) = 0;                        // 17
    virtual void *GetTag() = 0;                                                     // 18
    virtual uint32_t GetNodeDepth() = 0;                                            // 19
    virtual uint8_t Flag() = 0;                                                     // 20
    virtual const char *GetName() = 0;                                              // 21
    virtual void *Binding() = 0;                                                    // 22
    virtual int32_t FindChannel(const cChannelUber *channel) = 0;                   // 23
    virtual int32_t ChannelCount() = 0;                                             // 24
    virtual int32_t FindAdditiveChannel(const cChannelUber *channel) = 0;           // 25
    virtual int32_t AdditiveChannelCount() = 0;                                     // 26
    virtual uint8_t ReverseComposition() = 0;                                       // 27
    virtual float Weight() = 0;                                                     // 28
    virtual float *GetLayerWeights() = 0;                                           // 29
};

// nGZSceneDBAnim::cChannelUberOutlet (row AN-6; real C++ inheritance since lane 261122s): the blend of an animated
// node's channels, layer by layer, that the derived outlets apply. Abstract (Clone and Apply are the derived
// classes'). The RTTI's bases: virtual cIChannelUberOutlet (on virtual cIGZUnknown), then cExtension. RVAs 1.18.0.187.
//
// Layout (0xfc bytes; the compiler's, checked below and by the slots test):
//   +0x00 cExtension's primary vtable (the image's 0xe67c7c; the deleting destructor 0xa26f10); +0x04 the vbptr (the
//         image's vbtable {-4, 0xf4, 0xe0, 0xe8}: cIExtension, cIGZUnknown, the face); +0x08 the count; +0x0c the
//         referent face (the image's 0xe67c84, 7 slots); +0x10 owner, +0x14 next (cExtension's)
//   +0x18..+0xde the fields below
//   +0xe0 vtordisp, +0xe4 the cIGZUnknown virtual base (the image's 0xe67ca4)
//   +0xe8 vtordisp, +0xec the cIChannelUberOutlet face (the image's 0xe67cb4, 30 slots), +0xf0 its vbptr
//   +0xf4 vtordisp, +0xf8 the cIExtension virtual base (the image's 0xe67d30, 27 slots)
//
// The overrides of the virtual bases' slots run with `this` the base's static place (object + 0xe4, + 0xec, + 0xf8)
// behind the compiler's vtordisp thunks, as the image's bodies do, whatever the derived class; the hooks reach them
// through cChannelUberOutletAdapters.
#pragma warning(push)
#pragma warning(disable : 4250)
class cChannelUberOutlet : public virtual cIChannelUberOutlet, public nGZSceneGraph::cExtension {
public:
    static constexpr uint32_t kIid = 0x0bb901db;
    static constexpr uint32_t kClassId = 0x0bb901df;
    static constexpr size_t kSize = 0xfc;
    static constexpr int32_t kFaceOffset = 0xec, kExtensionFaceOffset = 0xf8;

    // One channel's row (0x38 bytes): what the channel's sampling writes and the derived outlet's Apply reads.
    struct Sample {
        cChannelUber *channel;
        uint32_t layer;
        float weight;
        float rotation[4];
        float translation[3];
        float attribute[4];
    };

    // 0xa26bf0 (ret 4: the most-derived flag): cExtension's part, the class's vtables and vtordisps, then the fields:
    // no tag, depth, binding, target or weights, an empty name and empty lists, reverse composition on, the layer
    // weights and scales zeroed (0x1b2d0a, the image's dword fill).
    cChannelUberOutlet();
    // 0xa26dd0: the class's vtables back; every channel removed (the face's ChannelCount / RemoveChannel(0) called
    // directly), then every additive one; the weight tables, target and tag cleared; the lists and the name destroyed;
    // then cExtension's destructor. Primary slot 0 is the deleting destructor 0xa26f10.
    ~cChannelUberOutlet() override;
    cChannelUberOutlet(const cChannelUberOutlet &) = delete;
    cChannelUberOutlet &operator=(const cChannelUberOutlet &) = delete;

    // ---- cIGZUnknown, the referent face (+0xc) ----
    bool QueryInterface(uint32_t iid, void **out) override; // 0xa27910 (ret 8)
    uint32_t AddRef() override;                             // 0x2582e0: cExtension's (0x2582b0)
    uint32_t Release() override;                            // 0x2a8e20: cExtension's (0xa3bf50)
    void Read(ifaces::cIGZPersistReader *reader) override;  // 0x300a0 (folded `ret 4`): nothing
    cPersistTypeInfo GetTypeInfo() override;                // 0xa27cf0: {"cChannelUberOutlet", kClassId, 1}
    void Write(ifaces::cIGZPersistWriter *writer) override; // 0x300a0 (folded `ret 4`): nothing

    // ---- cIExtension (this = object + 0xf8) ----
    nGZSceneGraph::cIObjectGraphNode *SetOwner(nGZSceneGraph::cIObjectGraphNode *owner) override; // 21, 0xa27be0
    bool IsKindOf(uint32_t iid) override;                                                          // 23, 0xa27cb0
    const char *GetTypeName() override;                                                            // 25, 0xa27250

    // ---- cIChannelUberOutlet (this = object + 0xec) ----
    nGZSceneGraph::cIExtension *GetExtensionConst() override;                    // 0, 0xa27160 (folded with 1)
    nGZSceneGraph::cIExtension *GetExtension() override;                         // 1, 0xa27160
    void SetTag(void *tag) override;                                             // 3, 0xa27bc0
    void SetNodeDepth(nGZSceneGraph::cICompositionTreeNode *node,
                      const nGZSceneGraph::cICompositionTreeNode *root) override; // 4, 0xa27c60
    void SetFlag(uint8_t flag) override;                                         // 5, 0xa27c40
    void *SetName(const char *name) override;                                    // 6: an adjustor into 0x1ad827
    void SetBinding(void *binding) override;                                     // 7, 0xa27b80
    void EvaluateLayers(uint32_t time) override;                                 // 8, 0xa273d0
    void EvaluateSpecialLayers(uint32_t time) override;                          // 9, 0xa27640
    cChannelUber *GetChannel(int32_t index) override;                            // 10, 0xa271b0
    void AddChannel(cChannelUber *channel, uint32_t layer, int32_t mode) override; // 11, 0xa26f40
    void RemoveChannel(int32_t index) override;                                  // 12, 0xa27980
    void AddAdditiveChannel(cChannelUber *channel, uint32_t layer) override;     // 13, 0xa27050
    void RemoveAdditiveChannel(int32_t index) override;                          // 14, 0xa27a90
    void SetReverseComposition(uint8_t reverseComposition) override;             // 15 (folded)
    void SetFirstWeights(const float *weights) override;                         // 16 (folded)
    void SetSecondWeights(const float *weights) override;                        // 17 (folded)
    void *GetTag() override;                                                     // 18, 0xa27210
    uint32_t GetNodeDepth() override;                                            // 19, 0xa27dd0
    uint8_t Flag() override;                                                     // 20, 0xa278f0
    const char *GetName() override;                                              // 21, 0xa271f0
    void *Binding() override;                                                    // 22 (folded)
    int32_t FindChannel(const cChannelUber *channel) override;                   // 23, 0xa272b0
    int32_t ChannelCount() override;                                             // 24, 0xa27370
    int32_t FindAdditiveChannel(const cChannelUber *channel) override;           // 25, 0xa27300
    int32_t AdditiveChannelCount() override;                                     // 26, 0xa273a0
    uint8_t ReverseComposition() override;                                       // 27 (folded)
    float Weight() override;                                                     // 28 (folded)
    float *GetLayerWeights() override;                                           // 29, 0xa271e0

    void *tag;                                   // +0x18: who tagged the outlet (a choreo queue's face, a skeleton)
    uint32_t nodeDepth;                          // +0x1c
    cRZString name;                              // +0x20
    void *binding;                               // +0x40
    nGZSceneGraph::cITransformNode *target;       // +0x44, the owner as a transform node (uncounted)
    const float *firstWeights;                   // +0x48
    const float *secondWeights;                  // +0x4c
    std::vector<Sample> channels;                // +0x50, by layer, highest first
    std::array<float, 9> layerWeights;           // +0x5c
    std::array<float, 9> layerScales;            // +0x80
    float weight;                                // +0xa4
    float firstWeight;                           // +0xa8
    std::array<int32_t, 9> activeLayers;          // +0xac
    std::vector<Sample> additiveChannels;        // +0xd0
    uint8_t reverseComposition;                  // +0xdc
    uint8_t firstChannelSpecial;                 // +0xdd
    uint8_t flag;                                // +0xde
};
#pragma warning(pop)

static_assert(sizeof(cChannelUberOutlet::Sample) == 0x38);
static_assert(offsetof(cChannelUberOutlet::Sample, rotation) == 0x0c);
static_assert(sizeof(cChannelUberOutlet) == cChannelUberOutlet::kSize);
static_assert(offsetof(cChannelUberOutlet, tag) == 0x18);
static_assert(offsetof(cChannelUberOutlet, name) == 0x20);
static_assert(offsetof(cChannelUberOutlet, binding) == 0x40);
static_assert(offsetof(cChannelUberOutlet, target) == 0x44);
static_assert(offsetof(cChannelUberOutlet, channels) == 0x50);
static_assert(offsetof(cChannelUberOutlet, layerWeights) == 0x5c);
static_assert(offsetof(cChannelUberOutlet, layerScales) == 0x80);
static_assert(offsetof(cChannelUberOutlet, weight) == 0xa4);
static_assert(offsetof(cChannelUberOutlet, activeLayers) == 0xac);
static_assert(offsetof(cChannelUberOutlet, additiveChannels) == 0xd0);
static_assert(offsetof(cChannelUberOutlet, reverseComposition) == 0xdc);
static_assert(offsetof(cChannelUberOutlet, flag) == 0xde);

// The RVA hooks' entry points (src/hook/tables/AnimChannels.cpp): each the class's member, called qualified, `this`
// from the static distance of the face the image's body takes (+0xc the referent face, +0xec the outlet face, +0xf8
// cIExtension).
struct cChannelUberOutletAdapters {
    using Self = cChannelUberOutlet;
    using Node = nGZSceneGraph::cICompositionTreeNode;
    static void __fastcall Destruct(Self *self, void *);                                         // 0xa26dd0
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);              // 0xa26f10
    static bool __fastcall QueryInterface(void *referent, void *, uint32_t iid, void **out);     // 0xa27910
    static cPersistTypeInfo *__fastcall GetTypeInfo(void *referent, void *, cPersistTypeInfo *out); // 0xa27cf0
    static void __fastcall SetOwner(void *extension, void *, nGZSceneGraph::cIObjectGraphNode *owner); // 0xa27be0
    static bool __fastcall IsKindOf(void *extension, void *, uint32_t iid);                      // 0xa27cb0
    static const char *__fastcall GetTypeName(void *extension, void *);                          // 0xa27250
    static nGZSceneGraph::cIExtension *__fastcall GetExtension(void *face, void *);              // 0xa27160
    static void __fastcall SetTag(void *face, void *, void *tag);                                // 0xa27bc0
    static void __fastcall SetNodeDepth(void *face, void *, Node *node, const Node *root);       // 0xa27c60
    static void __fastcall SetFlag(void *face, void *, uint8_t flag);                            // 0xa27c40
    static void __fastcall SetBinding(void *face, void *, void *binding);                        // 0xa27b80
    static void __fastcall EvaluateLayers(void *face, void *, uint32_t time);                    // 0xa273d0
    static void __fastcall EvaluateSpecialLayers(void *face, void *, uint32_t time);             // 0xa27640
    static cChannelUber *__fastcall GetChannel(void *face, void *, int32_t index);               // 0xa271b0
    static void __fastcall AddChannel(void *face, void *, cChannelUber *channel, uint32_t layer, int32_t mode); // 0xa26f40
    static void __fastcall RemoveChannel(void *face, void *, int32_t index);                     // 0xa27980
    static void __fastcall AddAdditiveChannel(void *face, void *, cChannelUber *channel, uint32_t layer); // 0xa27050
    static void __fastcall RemoveAdditiveChannel(void *face, void *, int32_t index);             // 0xa27a90
    static void *__fastcall GetTag(void *face, void *);                                          // 0xa27210
    static uint32_t __fastcall GetNodeDepth(void *face, void *);                                 // 0xa27dd0
    static const char *__fastcall GetName(void *face, void *);                                   // 0xa271f0
    static int32_t __fastcall FindChannel(void *face, void *, const cChannelUber *channel);      // 0xa272b0
    static int32_t __fastcall ChannelCount(void *face, void *);                                  // 0xa27370
    static int32_t __fastcall FindAdditiveChannel(void *face, void *, const cChannelUber *channel); // 0xa27300
    static int32_t __fastcall AdditiveChannelCount(void *face, void *);                          // 0xa273a0
    static float *__fastcall GetLayerWeights(void *face, void *);                                // 0xa271e0
};

// The constructor's hook: our compiler's constructor (thiscall, the most-derived flag on the stack, ret 4), which C++
// cannot name: a C name the linker resolves to the decorated one (/alternatename in cChannelUberOutlet.cpp).
extern "C" const uint8_t AN_cChannelUberOutlet_Constructor;

namespace outlet_detail {
// The derived outlets' GetTypeInfo work: {a new counted cRZString of `name` (its block freed if that throws), classId, 1}.
cPersistTypeInfo *TypeInfo(cPersistTypeInfo *out, const char *name, uint32_t classId);
} // namespace outlet_detail

} // namespace nGZSceneDBAnim
