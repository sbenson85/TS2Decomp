#include "simantics/cTSBehaviorNode.h"

#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"

namespace {

// The old files stored a jump target in one byte: the top three values are the special targets, kept
// sign-extended in the 16-bit field (0xfd -> 0xfffc, 0xfe -> 0xfffd, 0xff -> 0xfffe).
uint16_t WidenTarget(uint8_t b)
{
    if (b == 0xfe) return 0xfffd;
    if (b == 0xff) return 0xfffe;
    if (b == 0xfd) return 0xfffc;
    return b;
}

} // namespace

cTSBehaviorNode::cTSBehaviorNode()
    : mRefCount(0), mOpcode(0), mTrue(0), mFalse(0), mParam(nullptr)
{
}

cTSBehaviorNode::~cTSBehaviorNode()
{
    XPrimParam::FreeBlock(mParam);
}

cTSBehaviorNode *cTSBehaviorNode::Create()
{
    return new cTSBehaviorNode();
}

void *cTSBehaviorNode::operator new(size_t)
{
    auto &pool = BehaviorNodePool();
    void *block = pool.mCurrent->freeList;
    if (!block) block = pool.TakeFreePage();
    RZFixedPage *page = pool.mCurrent; // read again: TakeFreePage moved it
    page->freeList = *static_cast<void **>(block);
    ++page->used;
    return block;
}

void cTSBehaviorNode::operator delete(void *block)
{
    if (!block) return;
    BehaviorNodePool().cRZFastFixedAllocator2<0x10>::Free(block);
}

bool cTSBehaviorNode::QueryInterface(uint32_t iid, void **out)
{
    if (iid != kIidUnknown && iid != kIidBehaviorNode) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cTSBehaviorNode::AddRef()
{
    return ++mRefCount;
}

uint32_t cTSBehaviorNode::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    --mRefCount;
    return mRefCount;
}

uint16_t cTSBehaviorNode::GetOpcode()
{
    return static_cast<uint16_t>(mOpcode & 0x7fff);
}

uint16_t *cTSBehaviorNode::GetOpcodeWord()
{
    return &mOpcode;
}

void cTSBehaviorNode::SetOpcode(uint32_t opcode)
{
    const bool flag = GetFlag();
    mOpcode = static_cast<uint16_t>(opcode);
    XPrimParam::FreeBlock(mParam);
    mParam = XPrimParam::BuildForOpcode(mOpcode);
    SetFlag(flag);
}

uint16_t cTSBehaviorNode::GetTrueTarget()
{
    return mTrue;
}

uint16_t *cTSBehaviorNode::GetTrueTargetPtr()
{
    return &mTrue;
}

uint16_t cTSBehaviorNode::GetFalseTarget()
{
    return mFalse;
}

uint16_t *cTSBehaviorNode::GetFalseTargetPtr()
{
    return &mFalse;
}

void cTSBehaviorNode::SetTrueTarget(uint32_t v)
{
    mTrue = static_cast<uint16_t>(v);
}

void cTSBehaviorNode::SetFalseTarget(uint32_t v)
{
    mFalse = static_cast<uint16_t>(v);
}

uint32_t cTSBehaviorNode::GetOperandCount()
{
    return 8;
}

uint16_t cTSBehaviorNode::GetOperand(int32_t index)
{
    if (index < 0) return 0;
    if (index >= static_cast<int32_t>(GetOperandCount())) return 0;
    if (static_cast<uint32_t>(index) > 7) return 0;
    return mParam->Word(4 + 2 * static_cast<uint32_t>(index));
}

void cTSBehaviorNode::SetOperand(int32_t index, uint32_t v)
{
    if (index < 0) return;
    if (index >= static_cast<int32_t>(GetOperandCount())) return;
    if (static_cast<uint32_t>(index) > 7) return;
    mParam->Word(4 + 2 * static_cast<uint32_t>(index)) = static_cast<uint16_t>(v);
}

XPrimParam *cTSBehaviorNode::CopyParamTo(XPrimParam *dest)
{
    dest->CopyConstruct(*mParam);
    return dest;
}

XPrimParam *cTSBehaviorNode::GetParam()
{
    return mParam;
}

void cTSBehaviorNode::CopyParamFrom(const XPrimParam *src)
{
    // A forward byte loop, as the original: it matters if the two overlap.
    const uint8_t *from = src->mData;
    uint8_t *to = mParam->mData;
    for (int i = 0; i < 0x10; ++i) to[i] = from[i];
    mParam->mVersion = src->mVersion;
}

bool cTSBehaviorNode::GetFlag()
{
    return (mOpcode >> 15) != 0;
}

void cTSBehaviorNode::SetFlag(bool value)
{
    if (value) mOpcode |= 0x8000;
    else mOpcode &= 0x7fff;
}

bool cTSBehaviorNode::Write(ifaces::cIGZOStream *stream)
{
    stream->SetSint16(static_cast<int16_t>(mOpcode));
    stream->SetUint16(mTrue);
    stream->SetUint16(mFalse);
    mParam->Write(stream);
    return stream->GetError() == 0;
}

bool cTSBehaviorNode::Read(ifaces::cIGZIStream *stream, int32_t version)
{
    auto replaceParam = [&]() {
        XPrimParam::FreeBlock(mParam);
        mParam = XPrimParam::BuildForOpcode(mOpcode);
    };

    if (version == 1 || version == static_cast<int32_t>(0xffff8000) || version == static_cast<int32_t>(0xffff8001) ||
        version == static_cast<int32_t>(0xffff8002)) {
        // Oldest layouts: targets are single bytes, the operands are four 16-bit values, read into a
        // fresh object that is then converted (slot 2) from its version-0 form.
        // Narrowing (0x46d2b0): original reused stream's stack slot if GetUint8 wrote nothing; zero-init cleanly.
        uint8_t targetByte = 0;
        stream->GetSint16(reinterpret_cast<int16_t *>(&mOpcode));
        stream->GetUint8(&targetByte);
        mTrue = WidenTarget(targetByte);
        stream->GetUint8(&targetByte);
        mFalse = WidenTarget(targetByte);
        replaceParam();
        mParam->mVersion = 0;
        for (uint32_t off = 4; off <= 0xa; off += 2) {
            stream->GetSint16(reinterpret_cast<int16_t *>(&mParam->Word(off)));
        }
        mParam->Word(0xc) = 0;
        mParam->Word(0xe) = 0;
        mParam->Word(0x10) = 0;
        mParam->Word(0x12) = 0;
        mParam->Convert();
        return stream->GetError() == 0;
    }
    if (version >= static_cast<int32_t>(0xffff8007)) {
        stream->GetSint16(reinterpret_cast<int16_t *>(&mOpcode));
        stream->GetUint16(&mTrue);
        stream->GetUint16(&mFalse);
    } else if (version >= static_cast<int32_t>(0xffff8003)) {
        // Narrowing (0x46d2b0): zero-init targetByte cleanly instead of reusing stream's stack slot.
        uint8_t targetByte = 0;
        stream->GetSint16(reinterpret_cast<int16_t *>(&mOpcode));
        stream->GetUint8(&targetByte);
        mTrue = WidenTarget(targetByte);
        stream->GetUint8(&targetByte);
        mFalse = WidenTarget(targetByte);
    } else {
        return false;
    }
    replaceParam();
    mParam->Read(stream, version);
    return stream->GetError() == 0;
}

cITSBehaviorNode *cTSBehaviorNode::AsBehaviorNode()
{
    return this;
}

cITSBehaviorNode *cTSBehaviorNode::AsBehaviorNodeConst()
{
    return this;
}

uint32_t cTSBehaviorNode::GetClassId()
{
    return kClassId;
}

// ----- RVA hook adapters ----------------------------------------------------------------------------

using NA = cTSBehaviorNodeAdapters;

[[msvc::forceinline_calls]] bool __fastcall NA::QueryInterface(Self *self, void *, uint32_t iid, void **out)
{
    return self->Self::QueryInterface(iid, out);
}

[[msvc::forceinline_calls]] uint32_t __fastcall NA::Release(Self *self, void *)
{
    return self->Self::Release();
}

[[msvc::forceinline_calls]] uint16_t __fastcall NA::GetOpcode(Self *self, void *)
{
    return self->Self::GetOpcode();
}

[[msvc::forceinline_calls]] void __fastcall NA::SetOpcode(Self *self, void *, uint32_t opcode)
{
    self->Self::SetOpcode(opcode);
}

[[msvc::forceinline_calls]] uint16_t __fastcall NA::GetOperand(Self *self, void *, int32_t index)
{
    return self->Self::GetOperand(index);
}

[[msvc::forceinline_calls]] void __fastcall NA::SetOperand(Self *self, void *, int32_t index, uint32_t v)
{
    self->Self::SetOperand(index, v);
}

[[msvc::forceinline_calls]] XPrimParam *__fastcall NA::CopyParamTo(Self *self, void *, XPrimParam *dest)
{
    return self->Self::CopyParamTo(dest);
}

[[msvc::forceinline_calls]] void __fastcall NA::CopyParamFrom(Self *self, void *, const XPrimParam *src)
{
    self->Self::CopyParamFrom(src);
}

[[msvc::forceinline_calls]] bool __fastcall NA::GetFlag(Self *self, void *)
{
    return self->Self::GetFlag();
}

[[msvc::forceinline_calls]] void __fastcall NA::SetFlag(Self *self, void *, uint32_t value)
{
    self->Self::SetFlag(static_cast<uint8_t>(value) != 0);
}

[[msvc::forceinline_calls]] bool __fastcall NA::Write(Self *self, void *, ifaces::cIGZOStream *stream)
{
    return self->Self::Write(stream);
}

[[msvc::forceinline_calls]] bool __fastcall NA::Read(Self *self, void *, ifaces::cIGZIStream *stream, int32_t version)
{
    return self->Self::Read(stream, version);
}

[[msvc::forceinline_calls]] uint32_t __fastcall NA::GetClassId(Self *self, void *)
{
    return self->Self::GetClassId();
}

[[msvc::forceinline_calls]] cTSBehaviorNode *__fastcall NA::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~cTSBehaviorNode();
    // Bit 2 marks an object that isn't pool memory (the original calls a do-nothing function).
    if ((flags & 1) && !(flags & 4)) Self::operator delete(self);
    return self;
}
