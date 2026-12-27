#pragma once
#include "sg/ShaderFrame.h"
#include "sg/cIGeometryRender.h"
// nGZSceneGraph::cShader (lane RT, scenegraph M2b part 1): the pass list of a shader. 0x98 bytes, vtable 0xe758dc
// (14 slots), made by the factory 0xaa4fa0 (class operator new 0xaa4d90, constructor 0xaa4a40).
//
// cShader is a cShaderComponentT<cIShader> (the image's base table 0xe758a0); the virtual functions are the slots.
//
//   +0    vtable
//   +4    reference count
//   +8    enabled byte (slots 4 and 5)
//   +0xc  the passes: a vector of 0xa4-byte ShaderPass (begin, end, capacity)
//   +0x18 the range table: 13 pairs of uint32, all 0xffffffff after construction (compared by slot 7, hashed into +0x94)
//   +0x80 the info block (slot 9 returns its address): first pass, a dword, the pass count, four flag bytes, a byte
//   +0x94 the hash (slot 6)
//
// Done here (hooked at their RVAs): slot 0 (0xaa6950), slot 3 (0xaa6b30), slot 7 (0xaa6470), slot 11 (0xaa69e0), the
// pass helpers 0xaa6b60 (Reset), 0xaa6510 (Equals), 0xaa6e50 (EndState) and the vector comparison 0xaa3d20.
// Part 2 (lane RV), also hooked: slot 10 (0xaa6c80) with ShaderPass::Validate (0xaa6e80), slot 12 Dump (0xaa65e0), the
// deleting destructor 13 (0xaa4e60) with the destructor body (0xaa4d70), the pass vector destroy (0xaa4ce0), the pass
// destructor (0xaa4ea0), the class operator new/delete (0xaa4d90, 0xaa4dc0), the constructor (0xaa4a40), the factory (0xaa4fa0).
// Part 3 (lane RX), also hooked: slot 8 Build (0xaa5030), the pass
// copy constructor 0xaa4ae0, the part-vector copy constructor 0xaa4980 and the hash mixes 0x98bf40 / 0x98c220. The slots
// whose body is shared with other classes (1, 2, 4, 5, 6, 9 and the base's 0xaa6920 / 0xaa69a0 / 0xaa4e40) are the
// template's or the class's virtuals, tested against the image's bodies. Later, also hooked: the pass setup 0xaa53e0
// (ShaderPass::Setup) and the part-vector hash 0xaa4fe0, and the eight apply functions it picks from (ShaderPass::Apply).
#include "sg/cShaderComponent.h"

#include <cstddef>
#include <cstdint>

class cIGZOStream;

namespace nGZGraphic4 {
class cIDeviceDX;
class cIDeviceState;
class cIShaderProgram;
class cIStateBlock;
class cIVertexDeclarationDX;
} // namespace nGZGraphic4

namespace nGZSceneGraph {

struct cGeometryRenderContext;
struct ShaderFrame;

class cIShaderPreRenderStrategy;
class cIGeometryRender;

// The three-pointer vector the passes keep their parts in.
struct ShaderKey;

// The buffers a pass would bind when it is validated, by processing kind (0x22 pointers).
struct ShaderBufferTable {
    cIGZUnknown *mHardwareVertices[16];
    cIGZUnknown *mSoftwareVertices[16];
    cIGZUnknown *mHardwareIndices;
    cIGZUnknown *mSoftwareIndices;
};
static_assert(sizeof(ShaderBufferTable) == 0x88, "buffer table");

struct ShaderPartVec {
    cIShaderComponent **mBegin;
    cIShaderComponent **mEnd;
    cIShaderComponent **mCap;

    // 0xaa4980 (thiscall, ret 4, returns this): the copy constructor. The new vector holds exactly as many elements as
    // `from` (no spare room; none at all, and no allocation, when `from` is empty), each copied and counted (slot 1). The
    // block is 32-byte aligned with the raw pointer before it when it is 0x1000 bytes or more, as the vector's destroy
    // (RefPtrVector::Destroy) expects.
    ShaderPartVec *CopyConstruct(const ShaderPartVec *from);
    // push_back of a counted pointer: in place (stored, then counted) when there is room, else the counted vector's
    // reallocating emplace, given the address of the caller's copy.
    void PushBack(cIShaderComponent *const *value);
    // Release every part and give the storage back.
    void Destroy();
};
static_assert(sizeof(ShaderPartVec) == 12, "vector layout");

// 0xaa3d20 (cdecl): true when the vectors differ (byte sizes differ in a bit above 1, or any element differs).
bool ShaderPartVecDiffer(const ShaderPartVec *a, const ShaderPartVec *b);

// The two integer hashes the shader's hash is built with. 0x98bf40 (cdecl): Thomas Wang's 32-bit mix. 0x98c220 (cdecl): a
// 64-bit mix of the pair (first = low dword, second = high), giving the low dword of the result.
uint32_t ShaderHashMix(uint32_t x);
uint32_t ShaderHashCombine(uint32_t low, uint32_t high);

// 0xaa4fe0 (ret 4; ecx unused): the hash of a part vector, 0 when empty; per element p, in order:
// h = ShaderHashCombine(ShaderHashMix((p >> 2) * 0x9e3779b1), ShaderHashMix(h)). src/sg/cShaderPassSetup.cpp.
uint32_t __stdcall ShaderPartVecHash(const ShaderPartVec *vec);

struct ShaderInitData;

// One pass (0xa4 bytes, no vtable).
struct ShaderPass {
    // The apply function: this = the pass; (ctx, frame, out, flag), pops 0x10.
    using ApplyFn = void(__thiscall *)(ShaderPass *self, cGeometryRenderContext *ctx, ShaderFrame *frame, uint32_t *out, uint32_t flag);

    ApplyFn mApply;           // +0
    uint8_t mAlwaysApplyStateBlock; // +4: bind mStateBlock even when the shader did not change
    uint8_t mHardware;              // +5: the geometry's Render draws (else its Begin)
    uint8_t mHardwareVertexProcessing; // +6
    uint8_t mWholeVertexFormat;     // +7: the vertex format is not split into streams
    cIShaderPreRenderStrategy *mStrategy;                             // +8: the part mapper
    nGZGraphic4::cIShaderProgram *mPreprocessProgram;                 // +0xc
    nGZGraphic4::cIVertexDeclarationDX *mPreprocessDeclaration;       // +0x10: the preprocess program's output
    ShaderPartVec mPreprocessControllers;                             // +0x14
    nGZGraphic4::cIStateBlock *mStateBlock;                           // +0x20
    ShaderPartVec mDynamicControllers;                                // +0x24
    ShaderPartVec mEndStateControllers;                               // +0x30
    uint8_t mModifiedEachFrame, mRenderEachFrame, mClipAlways;        // +0x3c (+0x3f is padding)
    uint32_t mLayer, mHash;                                           // +0x40, +0x44
    nGZGraphic4::cIVertexDeclarationDX *mDeclaration;                 // +0x48
    nGZGraphic4::cIVertexDeclarationDX *mHardwareDeclaration;         // +0x4c
    nGZGraphic4::cIShaderProgram *mVertexProgram, *mPixelProgram;     // +0x50, +0x54
    ShaderPartVec mControllers;                                       // +0x58: all of them
    uint32_t mHandles[16];    // +0x64: texture handles, 0xffffffff when empty

    void Reset();                             // 0xaa6b60
    bool Equals(const ShaderPass *other) const; // 0xaa6510
    void EndState(cGeometryRenderContext *ctx);                 // 0xaa6e50: slot 13 of every part in mEndStateControllers
    // 0xaa6e80 (ret 0x14): set the device up for this pass with the table's handles and ask it whether it can run the
    // pass; false (logged when `report`) when it cannot.
    bool Validate(nGZGraphic4::cIDeviceState *device, uint32_t index, const ShaderBufferTable *table, const ShaderKey *key, bool report);
    // 0xaa53e0 (ret 0x14; src/sg/cShaderPassSetup.cpp): set the pass up from descriptor `index` of the init for `key` on
    // the device (Build's context): its flags and programs, the part mapper (the descriptor's object +0, registered with
    // the material manager) and the key it maps to, the apply function, the vertex declarations (plain, hardware and the
    // preprocess program's output), the controllers (mPreprocessControllers for the preprocess program, mDynamicControllers / mEndStateControllers the dynamic ones, mControllers
    // all), the textures, the state block recorded from all of it, and the pass hash mHash. False (logged when `report`)
    // at the first thing the device cannot do; what was set up so far stays.
    bool Setup(nGZGraphic4::cIDeviceDX *device, uint32_t index, const ShaderInitData *init, const ShaderKey *key, bool report);
    // The eight apply functions Setup picks from (thiscall, ret 0x10; src/sg/cShaderPassApply.cpp): draw the frame's
    // geometry with this pass. kMapped: the part mapper (mStrategy, slot 8) gives the frame drawn instead, first of all.
    // kPreprocess (mPreprocessProgram present): the preprocess program goes on the device (slot 14), the mPreprocessControllers apply, and the
    // geometry's Prepare (slot 6) answers *out; otherwise *out comes in from the previous pass. Then, unless *out is -1: the
    // state block (mStateBlock) when `flag`'s low byte or mAlwaysApplyStateBlock is set, a clipping command (enabled when bit 1 of the frame's +0x16,
    // mClipAlways or mHardwareVertexProcessing is), the mDynamicControllers, and the geometry's Render (slot 8, its answer to *out) when kHardware (mHardware),
    // else its Begin (slot 7) from *out.
    //   0xaa44d0 <0,0,0>   0xaa3d70 <1,0,0>   0xaa3e90 <0,1,0>   0xaa3f70 <1,1,0>
    //   0xaa40a0 <0,0,1>   0xaa4180 <1,0,1>   0xaa42b0 <0,1,1>   0xaa43a0 <1,1,1>   (<kPreprocess, kHardware, kMapped>)
    template <bool kPreprocess, bool kHardware, bool kMapped>
    void Apply(cGeometryRenderContext *ctx, ShaderFrame *frame, uint32_t *out, uint32_t flag);
    // Ours of the eight, by index (kPreprocess | kHardware << 1 | kMapped << 2): what Setup stores in mApply.
    static ApplyFn ApplyFor(uint32_t index);
    // 0xaa4ea0 (ret 4): release everything the pass holds; with bit 0 of `flags` also free the pass. Returns this.
    ShaderPass *Destruct(uint32_t flags);
    // 0xaa4ae0 (thiscall, ret 4, returns this): the copy constructor, on raw storage. Every field is copied; each part
    // pointer in it is counted (slot 1; null ones skipped), each part vector is copied by ShaderPartVec::CopyConstruct, and
    // each of the 16 texture handles by the handle copy 0xae8240 (which counts the handle in the texture manager).
    ShaderPass *CopyConstruct(const ShaderPass *from);
};

// A shader key: three dwords (slot 10 compares the third and reads the 4-bit fields of all three).
struct ShaderKey {
    uint32_t w[3];
    bool operator==(const ShaderKey &o) const { return w[1] == o.w[1] && w[2] == o.w[2] && w[0] == o.w[0]; }
};
static_assert(sizeof(ShaderKey) == 12, "shader key (cMaterialParser +0x1c4 holds one)");

static_assert(sizeof(ShaderPass) == 0xa4, "pass layout");
static_assert(offsetof(ShaderPass, mPreprocessControllers) == 0x14 && offsetof(ShaderPass, mDynamicControllers) == 0x24 &&
                  offsetof(ShaderPass, mEndStateControllers) == 0x30, "vectors");
static_assert(offsetof(ShaderPass, mModifiedEachFrame) == 0x3c && offsetof(ShaderPass, mLayer) == 0x40 && offsetof(ShaderPass, mDeclaration) == 0x48, "pass");
static_assert(offsetof(ShaderPass, mControllers) == 0x58 && offsetof(ShaderPass, mHandles) == 0x64, "pass tail");

// The info block slot 9 returns (the object's +0x80..0x93).
struct ShaderInfo {
    ShaderPass *mFirstPass;   // +0x80
    uint32_t mLayer;          // +0x84
    uint32_t mCount;          // +0x88
    uint8_t mFlags[4];        // +0x8c
    uint8_t mHasEndState;     // +0x90
};
static_assert(sizeof(ShaderInfo) == 0x14, "info layout");

// The shader's interface (iid 0xfc17e651): slots 0-12; the destructor is slot 13.
class cIShader : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xfc17e651;
    static constexpr int kSlots = 13;

    virtual void Reset() = 0;                           // 3
    virtual void SetRegistered(bool on) = 0;            // 4
    virtual bool IsRegistered() = 0;                    // 5
    virtual uint32_t GetHash() = 0;                     // 6
    virtual bool IsEquivalent(cIShader *other) = 0;     // 7
    virtual bool Build(nGZGraphic4::cIDeviceDX *device, const ShaderInitData *init, const ShaderBufferTable *table,
                       const ShaderKey *key, bool report) = 0; // 8 (ret 0x14)
    virtual ShaderInfo *GetInfo() = 0;                  // 9
    virtual bool Validate(const ShaderKey *built, const ShaderKey *key, const ShaderBufferTable *table,
                          nGZGraphic4::cIDeviceDX *device) = 0; // 10 (ret 0x10)
    virtual void Apply(cGeometryRenderContext *ctx, ShaderFrame *frame) = 0; // 11
    virtual void Dump(cIGZOStream *stream, uint32_t indent) = 0;      // 12
};

class cShader : public cShaderComponentT<cIShader> {
public:
    static constexpr uint32_t kIidA = 0xcd2e1086;  // stored without a count
    static constexpr uint32_t kIidB = 0xcd2e1781;  // stored without a count

    struct PassVec {
        ShaderPass *mBegin;
        ShaderPass *mEnd;
        ShaderPass *mCap;
        void Destroy();       // 0xaa4ce0: destruct the passes, free the storage, zero the pointers
        // 0xaa47f0 (cdecl; the original also takes the vector, which it does not read): construct `count` default passes on raw storage from `first`
        // (everything zero but mAlwaysApplyStateBlock = 1, the texture handles 0xffffffff; the pad byte +0x3f untouched). Returns the end.
        static ShaderPass *FillDefault(ShaderPass *first, uint32_t count);
        // 0xaa45e0 (thiscall; the original also takes the allocator, which it does not read): resize to `size` passes (more than the
        // capacity) in a new block: capacity grown by half, or to `size` when that is more; the new passes default
        // (FillDefault), the old ones copied over (ShaderPass::CopyConstruct) and then destructed, the old block freed.
        void Reallocate(uint32_t size);
    };

    cShader();           // 0xaa4a40 (the base constructor 0xaa4960 inlined)
    ~cShader() override; // slot 13 (0xaa4e60), body 0xaa4d70

    static void *operator new(size_t size) noexcept { return PoolNew(size); }
    static void operator delete(void *block) { PoolDelete(block); }
    static void *PoolNew(size_t size);   // 0xaa4d90 (cdecl; the size is ignored)
    static void PoolDelete(void *block); // 0xaa4dc0 (cdecl; null is ignored)
    static cShader *Create();            // 0xaa4fa0 (cdecl): a new shader from the pool, or null

    bool QueryInterface(uint32_t iid, void **out) override; // 0, 0xaa6950
    void Reset() override;                                  // 3, 0xaa6b30: every pass
    uint32_t GetHash() override;                            // 6 (0x24bde0)
    bool IsEquivalent(cIShader *other) override;            // 7, 0xaa6470
    // 8, 0xaa5030: build the passes from the cShaderInit's descriptors. Copies the init's 24 range dwords over pairs
    // 1..12, asks slot 10 (with the key twice, no device) whether the shader's support flags are consistent (false:
    // logged when `report`, result false). With a ready device and a table, it resizes the pass vector to the descriptor
    // count (0xaa47f0 / 0xaa45e0 grow it, the extra passes are destructed when it shrinks), has ShaderPass::Setup set
    // each pass up, sets the device's mode 3 and validates each pass (ShaderPass::Validate); a failing pass gives false at
    // once. Then, always: the info block (count, flags, first pass) and the hash of the range table combined with each
    // pass's hash are rebuilt.
    bool Build(nGZGraphic4::cIDeviceDX *device, const ShaderInitData *init, const ShaderBufferTable *table, const ShaderKey *key,
               bool report) override;
    ShaderInfo *GetInfo() override; // 9 (0xaa6b20)
    // 10, 0xaa6c80: can the device run this shader for `key` (`built` is the key it was built for)?
    bool Validate(const ShaderKey *built, const ShaderKey *key, const ShaderBufferTable *table,
                  nGZGraphic4::cIDeviceDX *device) override;
    void Apply(cGeometryRenderContext *ctx, ShaderFrame *frame) override; // 11, 0xaa69e0
    // 12, 0xaa65e0: write "Layer:", the pass count and, per pass, the disassembly the shader-programs manager has for
    // each of its three programs, indented by `indent` spaces, to a text stream.
    void Dump(cIGZOStream *stream, uint32_t indent) override;

    PassVec mPasses;          // +0xc
    uint32_t mRanges[26];     // +0x18
    ShaderInfo mInfo;         // +0x80
    uint32_t mHash;           // +0x94
};
static_assert(sizeof(cShaderComponentT<cIShader>) == 0xc, "shader base");
static_assert(offsetof(cShader, mPasses) == 0xc && offsetof(cShader, mRanges) == 0x18, "shader");
static_assert(offsetof(cShader, mInfo) == 0x80 && offsetof(cShader, mHash) == 0x94, "shader");
static_assert(sizeof(cShader) == 0x98, "shader size");

} // namespace nGZSceneGraph
