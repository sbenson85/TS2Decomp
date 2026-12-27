// nGZSceneGraph::cShader, part 1 (lane RT). See the header.
#include "sg/cShader.h"
#include "game/vtable.h"

#include "game/game.h"
#include "game/owned.h"
#include "rz/RZFastFixedAllocators.h"
#include "sg/cShaderInit.h"
#include "simantics/cTSBehaviorTree.h"
#include "gz/GraphicServices.h"
#include "gz/cDeviceDX.h"
#include "gz/cDeviceStateDX.h"
#include "gz/cIGZOStream.h"
#include "gz/cShaderProgramsDX.h"
#include "gz/cStateBlockDX.h"
#include "gz/cVertexFormat.h"
#include "rz/cRZStd.h"
#include "rz/cRZString.h"
#include "misc/UtilitiesE.h"
#include "sg/cStringPool.h"
#include "sg/SGVectorBlocks.h"
#include "sg/cShaderDynamicRectPreRenderStrategy.h"
#include "sg/cTextureImage.h"
#include "sg/cTextureManager.h"

#include <cstring>
#include <new>
#include <stdexcept>
#include <string>

namespace nGZSceneGraph {

namespace {

constexpr const char kShaderFile[] = "C:\\dev\\sims2remaster\\DL\\GZFrame\\SceneDB\\GZSceneGraph\\source\\GZSceneGraphShader.cpp";

void SayShader(uint32_t line, const char *format, uint32_t pass)
{
    cRZStd log(8, kShaderFile, line);
    cRZStd *const report = &log; // Report through the table, as the original
    report->Report("Shader validation", 4, format, pass);
}

void SayShader(uint32_t line, const char *format)
{
    cRZStd log(8, kShaderFile, line);
    cRZStd *const report = &log; // Report through the table, as the original
    report->Report("Shader validation", 4, format);
}

// Nibble n of a key (the keys are arrays of dwords of eight 4-bit fields).
uint32_t Nibble(const ShaderKey *k, uint32_t n) { return (k->w[n >> 3] >> ((n & 7) * 4)) & 0xf; }

// Release a counted object and clear the member first (the original stores the null before the call).
template <class T> void ReleaseMember(T *&member)
{
    if (T *const object = member) {
        member = nullptr;
        object->Release();
    }
}

template <class T> void ReleaseIfHeld(T *held)
{
    if (held) held->Release();
}

void ResetAll(const ShaderPartVec &vec)
{
    for (cIShaderComponent **p = vec.mBegin; p != vec.mEnd; ++p) (*p)->Reset();
}

} // namespace

// 0xaa3d20
bool ShaderPartVecDiffer(const ShaderPartVec *a, const ShaderPartVec *b)
{
    if (a->mEnd - a->mBegin != b->mEnd - b->mBegin) return true;
    for (cIShaderComponent *const *p = a->mBegin, *const *q = b->mBegin; p != a->mEnd; ++p, ++q)
        if (*p != *q) return true;
    return false;
}

// 0x98bf40: Thomas Wang's 32-bit integer mix.
uint32_t ShaderHashMix(uint32_t x)
{
    x = x + ~(x << 15);
    x = x ^ (x >> 10);
    x = x * 9;
    x = x ^ (x >> 6);
    x = x + ~(x << 11);
    return x ^ (x >> 16);
}

// 0x98c220: a 64-bit mix of (high:low) whose low dword is the result. The first step adds the all-ones low dword and the
// complement of the low dword as the high one (as the image's code does).
uint32_t ShaderHashCombine(uint32_t low, uint32_t high)
{
    uint64_t x = (uint64_t(high) << 32 | low) + (uint64_t(~low) << 32 | 0xffffffffu);
    x ^= x >> 22;
    x += ~(x << 13);
    x ^= x >> 8;
    x += x << 3;
    x ^= x >> 15;
    x += ~(x << 27);
    return uint32_t(x ^ (x >> 31));
}

// 0xaa4980
ShaderPartVec *ShaderPartVec::CopyConstruct(const ShaderPartVec *from)
{
    mBegin = mEnd = mCap = nullptr;
    const size_t count = size_t(from->mEnd - from->mBegin);
    if (count == 0) return this;
    // (A count above 0x3fffffff is a length error in the original; no valid vector has one.)
    const uint32_t bytes = uint32_t(count * sizeof(cIShaderComponent *));
    cIShaderComponent **const block = vectorblocks::Allocate<cIShaderComponent *>(bytes);
    mBegin = block;
    mEnd = block;
    mCap = block + count;
    cIShaderComponent **to = block;
    for (cIShaderComponent *const *p = from->mBegin; p != from->mEnd; ++p, ++to) {
        *to = *p;
        if (*to) (*to)->AddRef();
    }
    mEnd = to;
    return this;
}

void ShaderPartVec::PushBack(cIShaderComponent *const *value)
{
    if (mEnd != mCap) {
        cIShaderComponent *const part = *value;
        *mEnd = part;
        if (part) part->AddRef();
        ++mEnd;
    } else {
        // The image shares one reallocating emplace among all vectors of counted pointers.
        As<RefPtrVector>(this)->EmplaceReallocate(As<void *>(mEnd), As<void *>(const_cast<cIShaderComponent **>(value)));
    }
}

void ShaderPartVec::Destroy()
{
    As<RefPtrVector>(this)->Destroy();
}

// 0xaa4ae0
ShaderPass *ShaderPass::CopyConstruct(const ShaderPass *from)
{
    const auto counted = [](auto *&to, auto *object) {
        to = object;
        if (object) object->AddRef();
    };
    mApply = from->mApply;
    mAlwaysApplyStateBlock = from->mAlwaysApplyStateBlock;
    mHardware = from->mHardware;
    mHardwareVertexProcessing = from->mHardwareVertexProcessing;
    mWholeVertexFormat = from->mWholeVertexFormat;
    counted(mStrategy, from->mStrategy);
    counted(mPreprocessProgram, from->mPreprocessProgram);
    counted(mPreprocessDeclaration, from->mPreprocessDeclaration);
    mPreprocessControllers.CopyConstruct(&from->mPreprocessControllers);
    counted(mStateBlock, from->mStateBlock);
    mDynamicControllers.CopyConstruct(&from->mDynamicControllers);
    mEndStateControllers.CopyConstruct(&from->mEndStateControllers);
    mModifiedEachFrame = from->mModifiedEachFrame; // the byte after (+0x3f) is not copied
    mRenderEachFrame = from->mRenderEachFrame;
    mClipAlways = from->mClipAlways;
    mLayer = from->mLayer;
    mHash = from->mHash;
    counted(mDeclaration, from->mDeclaration);
    counted(mHardwareDeclaration, from->mHardwareDeclaration);
    counted(mVertexProgram, from->mVertexProgram);
    counted(mPixelProgram, from->mPixelProgram);
    mControllers.CopyConstruct(&from->mControllers);
    for (int i = 0; i < 16; ++i) cTextureHandle::At(&mHandles[i])->CopyFrom(cTextureHandle::At(&from->mHandles[i]));
    return this;
}

// 0xaa6b60: let go of everything the pass holds, keeping the pass itself.
void ShaderPass::Reset()
{
    if (mStrategy) mStrategy->Reset(); // not cleared
    ReleaseMember(mPreprocessProgram);
    ReleaseMember(mPreprocessDeclaration);
    ResetAll(mPreprocessControllers);
    ReleaseMember(mStateBlock);
    ResetAll(mDynamicControllers);
    ReleaseMember(mDeclaration);
    ReleaseMember(mHardwareDeclaration);
    ReleaseMember(mVertexProgram);
    ReleaseMember(mPixelProgram);
    ResetAll(mControllers);
    for (uint32_t &handle : mHandles) {
        if (handle == 0xffffffffu) continue; // cInvalidDwordTag::IsInvalid (0x18c080)
        static_cast<cITexture *>(cTextureHandle::At(&handle)->Get())->ReleaseResource();
    }
}

// 0xaa6510
bool ShaderPass::Equals(const ShaderPass *o) const
{
    if (mAlwaysApplyStateBlock != o->mAlwaysApplyStateBlock || mHardware != o->mHardware || mHardwareVertexProcessing != o->mHardwareVertexProcessing || mWholeVertexFormat != o->mWholeVertexFormat) return false;
    if (mModifiedEachFrame != o->mModifiedEachFrame || mRenderEachFrame != o->mRenderEachFrame || mClipAlways != o->mClipAlways) return false;
    if (mStrategy != o->mStrategy || mPreprocessProgram != o->mPreprocessProgram || mPreprocessDeclaration != o->mPreprocessDeclaration) return false;
    if (ShaderPartVecDiffer(&mPreprocessControllers, &o->mPreprocessControllers)) return false;
    if (mStateBlock != o->mStateBlock) return false;
    if (ShaderPartVecDiffer(&mDynamicControllers, &o->mDynamicControllers)) return false;
    if (ShaderPartVecDiffer(&mEndStateControllers, &o->mEndStateControllers)) return false;
    return mLayer == o->mLayer;
}

// 0xaa6e50
void ShaderPass::EndState(cGeometryRenderContext *ctx)
{
    for (cIShaderComponent **p = mEndStateControllers.mBegin; p != mEndStateControllers.mEnd; ++p) (*p)->EndState(ctx);
}

// 0xaa4ea0
ShaderPass *ShaderPass::Destruct(uint32_t flags)
{
    for (int i = 15; i >= 0; --i) cTextureHandle::At(&mHandles[i])->Destroy();
    mControllers.Destroy();
    ReleaseIfHeld(mPixelProgram);
    ReleaseIfHeld(mVertexProgram);
    ReleaseIfHeld(mHardwareDeclaration);
    ReleaseIfHeld(mDeclaration);
    mEndStateControllers.Destroy();
    mDynamicControllers.Destroy();
    ReleaseIfHeld(mStateBlock);
    mPreprocessControllers.Destroy();
    ReleaseIfHeld(mPreprocessDeclaration);
    ReleaseIfHeld(mPreprocessProgram);
    ReleaseIfHeld(mStrategy);
    if (flags & 1) ::operator delete(this, sizeof(ShaderPass));
    return this;
}

namespace {

constexpr uint32_t kMaxPasses = 0xffffffffu / sizeof(ShaderPass); // 0x18f9c18

} // namespace

// 0xaa4ce0
void cShader::PassVec::Destroy()
{
    ShaderPass *first = mBegin;
    if (!first) return;
    for (ShaderPass *p = first; p != mEnd; ++p) p->Destruct(0);
    vectorblocks::Free(first, mCap);
    mBegin = nullptr;
    mEnd = nullptr;
    mCap = nullptr;
}

// 0xaa47f0
ShaderPass *cShader::PassVec::FillDefault(ShaderPass *first, uint32_t count)
{
    for (; count != 0; --count, ++first) {
        first->mApply = nullptr;
        first->mAlwaysApplyStateBlock = 1;
        first->mHardware = first->mHardwareVertexProcessing = first->mWholeVertexFormat = 0;
        first->mStrategy = nullptr;
        first->mPreprocessProgram = nullptr;
        first->mPreprocessDeclaration = nullptr;
        first->mPreprocessControllers = ShaderPartVec{};
        first->mStateBlock = nullptr;
        first->mDynamicControllers = ShaderPartVec{};
        first->mEndStateControllers = ShaderPartVec{};
        first->mModifiedEachFrame = first->mRenderEachFrame = first->mClipAlways = 0; // the pad byte +0x3f is left as it was
        first->mLayer = first->mHash = 0;
        first->mDeclaration = first->mHardwareDeclaration = nullptr;
        first->mVertexProgram = first->mPixelProgram = nullptr;
        first->mControllers = ShaderPartVec{};
        for (uint32_t &handle : first->mHandles) handle = cTextureHandle::kNone;
    }
    return first;
}

// 0xaa45e0
void cShader::PassVec::Reallocate(uint32_t size)
{
    if (size > kMaxPasses) throw std::length_error("vector too long");
    const uint32_t oldSize = uint32_t(mEnd - mBegin);
    const uint32_t oldCap = uint32_t(mCap - mBegin);
    uint32_t newCap;
    if (oldCap > kMaxPasses - (oldCap >> 1)) {
        newCap = kMaxPasses;
    } else {
        newCap = oldCap + (oldCap >> 1);
        if (newCap < size) newCap = size;
    }
    const uint32_t bytes = newCap * uint32_t(sizeof(ShaderPass));
    ShaderPass *const block = vectorblocks::Allocate<ShaderPass>(bytes);
    FillDefault(block + oldSize, size - oldSize);
    ShaderPass *to = block;
    for (ShaderPass *p = mBegin; p != mEnd; ++p, ++to) to->CopyConstruct(p);
    if (mBegin) {
        for (ShaderPass *p = mBegin; p != mEnd; ++p) p->Destruct(0);
        vectorblocks::Free(mBegin, mCap);
    }
    mBegin = block;
    mEnd = block + size;
    mCap = block + newCap;
}

TS2_OWNED_STATIC(rz::cRZFastFixedAllocator2<0x98>, 10f6654); // cShader's pool (PoolNew / PoolDelete)

// 0xaa4d90
void *cShader::PoolNew(size_t)
{
    return ts2_rva_10f6654.Alloc();
}

// 0xaa4dc0
void cShader::PoolDelete(void *block)
{
    if (block) ts2_rva_10f6654.Free(block);
}

// Slot 12, 0xaa65e0. The text pieces are the game's strings.
void cShader::Dump(cIGZOStream *stream, uint32_t indent)
{
    const std::string pad(indent, ' ');
    stream->SetRZCharStr(pad.c_str());
    stream->SetRZCharStr("Layer:");
    stream->SetSint32(int32_t(mInfo.mLayer));
    stream->SetRZCharStr(" Passes:");
    stream->SetSint32(int32_t(mInfo.mCount));
    stream->SetRZCharStr("\n");
    cRZString local;
    for (uint32_t index = 0; index < mInfo.mCount; ++index) {
        const ShaderPass &pass = mInfo.mFirstPass[index];
        const struct {
            nGZGraphic4::cIShaderProgram *program;
            const char *label;
        } blocks[3] = {{pass.mPreprocessProgram, " preprocess vertex program disassembly:\n"},
                       {pass.mVertexProgram, " vertex program disassembly:\n"},
                       {pass.mPixelProgram, " pixel program disassembly:\n"}};
        for (const auto &block : blocks) {
            if (!block.program) continue;
            stream->SetRZCharStr(pad.c_str());
            stream->SetRZCharStr("   Pass ");
            stream->SetUint32(index);
            stream->SetRZCharStr(block.label);
            static_cast<nGZGraphic4::cIShaderProgramsManager *>(nGZGraphic4::GetShaderProgramsManagerCached())
                ->Disassemble(&local, block.program);
            stream->SetGZStr(&local);
        }
    }
}

// 0xaa4a40. The padding bytes after the registered byte and after +0x90 are left alone.
cShader::cShader() : mPasses{}, mHash(0)
{
    std::memset(mRanges, 0xff, sizeof(mRanges));
    mInfo.mFirstPass = nullptr;
    mInfo.mLayer = 0;
    mInfo.mCount = 0;
    std::memset(mInfo.mFlags, 0, sizeof(mInfo.mFlags));
    mInfo.mHasEndState = 0;
}

// 0xaa4fa0
cShader *cShader::Create()
{
    return new cShader;
}

// 0xaa4d70
cShader::~cShader()
{
    mPasses.Destroy();
}

// 0xaa6e80
// The original's catch handler (0xaa70e0, line 0x23a: "...failed with exception '%s' when validating device state for
// pass %d") is not reproduced: nothing in our code throws there.
bool ShaderPass::Validate(nGZGraphic4::cIDeviceState *device, uint32_t index, const ShaderBufferTable *table,
                          const ShaderKey *key, bool report)
{
    ShaderKey scratch;
    const ShaderKey local = *(mStrategy ? mStrategy->MapKey(&scratch, key) : key);
    if (mPreprocessProgram) {
        device->SetVertexShader(mPreprocessProgram);
        for (cIShaderComponent **p = mPreprocessControllers.mBegin; p != mPreprocessControllers.mEnd; ++p)
            (*p)->PrepareDevice(device, &local);
        device->Reset(2);
        device->SetVertexDeclaration(mDeclaration);
        const uint32_t count = mDeclaration->GetFormat()->GetStreamCount();
        for (uint32_t i = 0; i < count; ++i)
            device->SetStreamSource(i, table->mSoftwareVertices[i], mDeclaration->GetStreamSize(i), 0);
        if (!device->CheckVertexProcessing(mPreprocessDeclaration, report)) {
            if (report) SayShader(0x211, "...failed validating preprocess vertex program for pass %d\n", index);
            return false;
        }
        device->SetVertexDeclaration(mPreprocessDeclaration);
        cIGZUnknown *const output = mHardwareVertexProcessing ? table->mHardwareVertices[0] : table->mSoftwareVertices[0];
        device->SetStreamSource(0, output, mPreprocessDeclaration->GetStreamSize(0), 0);
    }
    device->ApplyStateBlock(mStateBlock);
    for (cIShaderComponent **p = mDynamicControllers.mBegin; p != mDynamicControllers.mEnd; ++p)
        (*p)->PrepareDevice(device, &local);
    if (mHardware) {
        device->SetVertexDeclaration(mHardwareDeclaration);
        const uint32_t count = mHardwareDeclaration->GetFormat()->GetStreamCount();
        for (uint32_t i = 0; i < count; ++i) {
            cIGZUnknown *const vertices = mHardwareVertexProcessing ? table->mHardwareVertices[i] : table->mSoftwareVertices[i];
            device->SetStreamSource(i, vertices, mHardwareDeclaration->GetStreamSize(i), 0);
        }
    }
    device->SetIndices(mHardwareVertexProcessing ? table->mHardwareIndices : table->mSoftwareIndices);
    if (!device->Validate(report)) {
        if (report) SayShader(0x234, "...failed validating device state for pass %d\n", index);
        return false;
    }
    return true;
}

// Slot 10, 0xaa6c80
bool cShader::Validate(const ShaderKey *built, const ShaderKey *key, const ShaderBufferTable *table, nGZGraphic4::cIDeviceDX *context)
{
    // Only the third dword of the keys is compared; the nibble tests read the keys themselves.
    if (built->w[2] != key->w[2]) return false;
    for (uint32_t i = 1; i < 13; ++i) {
        const uint32_t d2 = Nibble(key, i) - Nibble(key, i - 1);
        const uint32_t lo = mRanges[2 * i], hi = mRanges[2 * i + 1];
        if (int32_t(lo) < 0) {
            if (d2 != Nibble(built, i) - Nibble(built, i - 1)) return false;
        } else if (d2 < lo || d2 > hi) {
            return false;
        }
    }
    if (context && context->IsDeviceReady() && table) {
        nGZGraphic4::cIDeviceState *const device = context->GetStateConst();
        device->Reset(3);
        for (uint32_t i = 0; i < uint32_t(mPasses.mEnd - mPasses.mBegin); ++i)
            if (!mPasses.mBegin[i].Validate(device, i, table, key, false)) return false;
    }
    return true;
}

// Slot 0, 0xaa6950 (the base class's 0xaa6920 is the template's).
bool cShader::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid == kIidA || iid == kIidB) {
        *out = this;
        return true;
    }
    if (iid == cIShader::kIid || iid == 1 || iid == cIShaderComponent::kIid) {
        *out = this;
        AddRef();
        return true;
    }
    return false;
}

// Slot 3, 0xaa6b30
void cShader::Reset()
{
    for (ShaderPass *pass = mPasses.mBegin; pass != mPasses.mEnd; ++pass) pass->Reset();
}

// Slot 7, 0xaa6470
bool cShader::IsEquivalent(cIShader *other)
{
    void *answer; // written whenever QueryInterface answers true
    if (!other->QueryInterface(kIidA, &answer)) return false;
    cShader *o = static_cast<cShader *>(answer);
    if (o == this) return true;
    for (int i = 0; i < 26; ++i)
        if (mRanges[i] != o->mRanges[i]) return false;
    if (mInfo.mCount != o->mInfo.mCount) return false;
    const int32_t count = int32_t(mInfo.mCount);
    for (int32_t i = 0; i < count; ++i)
        if (!mInfo.mFirstPass[i].Equals(&o->mInfo.mFirstPass[i])) return false;
    return true;
}

// Slot 11, 0xaa69e0: make this shader the renderer's current one and run each pass's apply function.
void cShader::Apply(cGeometryRenderContext *ctx, ShaderFrame *frame)
{
    // The flag handed to the apply functions is a dword of the original's stack: the argument slot that held the
    // context pointer, whose low byte was overwritten with the flag. The functions read only the byte, so ours leaves
    // the upper bytes zero.
    uint32_t flag = 0;
    uint8_t same;
    cShader *previous = ctx->mShader;
    if (this != previous) {
        flag |= 1;
        if (previous) {
            ShaderInfo *info = previous->GetInfo();
            if (info->mHasEndState) {
                for (uint32_t i = 0; i < info->mCount; ++i) info->mFirstPass[i].EndState(ctx);
            }
        }
        ++ctx->mShaderChanges;
        ctx->mShader = this;
        ctx->mPassCount += mInfo.mCount;
        same = 0;
    } else {
        ctx->mPassCount += mInfo.mCount;
        same = mInfo.mCount == 1 && ctx->mLastGeometry == frame->mGeometry && ctx->mLastNode == *frame->mNodeRecord && !(frame->mDrawFlags & 8) &&
               !((frame->mStateBits >> 1) & 1);
    }
    ctx->mSamePass = same;
    ShaderPass *pass = mInfo.mFirstPass;
    uint32_t count = mInfo.mCount;
    uint32_t out = 0;
    // ORIGINAL-BUG: 0xaa69e0: a shader with no passes loops 2^32 times (the count is decremented before it is tested).
    do {
        pass->mApply(pass, ctx, frame, &out, flag);
        ++pass;
    } while (--count != 0);
    ctx->mLastGeometry = frame->mGeometry;
    ctx->mLastNode = *frame->mNodeRecord;
}

// Slot 8, 0xaa5030
bool cShader::Build(nGZGraphic4::cIDeviceDX *context, const ShaderInitData *init, const ShaderBufferTable *table, const ShaderKey *key, bool report)
{
    std::memcpy(&mRanges[2], &init->mRanges[2], 24 * sizeof(uint32_t));
    // Slot 10 with the key twice and no context: the support flags are consistent.
    if (!Validate(key, key, table, nullptr)) {
        if (report) SayShader(0x342, "...failed due to inconsistent shader support flags\n");
        return false;
    }
    if (context && context->IsDeviceReady() && table) {
        nGZGraphic4::cIDeviceState *const device = context->GetStateConst();
        const uint32_t wanted = uint32_t(init->mDescs.mEnd - init->mDescs.mBegin);
        const uint32_t current = uint32_t(mPasses.mEnd - mPasses.mBegin);
        if (wanted < current) {
            ShaderPass *const newEnd = mPasses.mBegin + wanted;
            for (ShaderPass *p = newEnd; p != mPasses.mEnd; ++p) p->Destruct(0);
            mPasses.mEnd = newEnd;
        } else if (wanted > current) {
            if (wanted <= uint32_t(mPasses.mCap - mPasses.mBegin)) {
                // Room: construct the extra passes (the original's helper returns the new end).
                mPasses.mEnd = PassVec::FillDefault(mPasses.mEnd, wanted - current);
            } else {
                // No room: the vector's reallocating resize.
                mPasses.Reallocate(wanted);
            }
        }
        for (uint32_t i = 0; i < uint32_t(mPasses.mEnd - mPasses.mBegin); ++i) {
            if (!mPasses.mBegin[i].Setup(context, i, init, key, report)) return false;
        }
        device->Reset(3);
        for (uint32_t i = 0; i < uint32_t(mPasses.mEnd - mPasses.mBegin); ++i)
            if (!mPasses.mBegin[i].Validate(device, i, table, key, report)) return false;
    }
    mInfo.mFirstPass = nullptr;
    mInfo.mLayer = 0;
    std::memset(mInfo.mFlags, 0, sizeof(mInfo.mFlags));
    mInfo.mHasEndState = 0;
    mInfo.mCount = uint32_t(mPasses.mEnd - mPasses.mBegin);
    mHash = JenkinsHash(mRanges, sizeof(mRanges), 0);
    if (mPasses.mBegin != mPasses.mEnd) {
        mInfo.mFirstPass = mPasses.mBegin;
        mInfo.mLayer = mPasses.mBegin->mLayer;
        mHash = ShaderHashCombine(ShaderHashMix(mPasses.mBegin->mHash), ShaderHashMix(mHash));
    }
    for (int32_t i = 0; i < int32_t(mInfo.mCount); ++i) {
        const ShaderPass &pass = mPasses.mBegin[i];
        if (pass.mModifiedEachFrame) mInfo.mFlags[2] = 1;
        if (pass.mRenderEachFrame) mInfo.mFlags[3] = 1;
        if (pass.mHardwareVertexProcessing) {
            mInfo.mFlags[1] = 1;
            if (pass.mHardware) mInfo.mFlags[0] = 1;
        }
        if (pass.mEndStateControllers.mBegin != pass.mEndStateControllers.mEnd) mInfo.mHasEndState = 1;
        if (i != 0) mHash = ShaderHashCombine(ShaderHashMix(pass.mHash), ShaderHashMix(mHash));
    }
    return true;
}

// Slot 6 (0x24bde0)
uint32_t cShader::GetHash()
{
    return mHash;
}

// Slot 9 (0xaa6b20)
ShaderInfo *cShader::GetInfo()
{
    return &mInfo;
}

} // namespace nGZSceneGraph
