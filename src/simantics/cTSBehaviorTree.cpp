#include "simantics/cTSBehaviorTree.h"

#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "ifaces/cTSBehavior.h"

#include <algorithm>
#include <corecrt.h>
#include <cstring>
#include <map>
#include <new>
#include <set>
#include <string>
#include <vector>

namespace {

constexpr uint32_t kNameBytes = 0x40;
constexpr uint32_t kMaxNodes = 0xfffb;

// A reference held on a cIGZUnknown object for the duration of a scope (AddRef when non-null at
// construction, Release when non-null at destruction), as the original's unwind frames do.
struct Held {
    struct AdoptTag {};
    static constexpr AdoptTag kAdopt{};
    cIGZUnknown *p;
    explicit Held(cIGZUnknown *obj) : p(obj)
    {
        if (p) p->AddRef();
    }
    Held(cIGZUnknown *obj, AdoptTag) : p(obj) {}
    ~Held()
    {
        if (p) p->Release();
    }
    Held(const Held &) = delete;
    Held &operator=(const Held &) = delete;
};

// push_back of an AddRef'd node pointer: the room-left path is inline in the original; growing is the shared
// reallocating function.
void PushNode(RefPtrVector &v, cITSBehaviorNode *node)
{
    if (v.mLast != v.mEnd) {
        *v.mLast = node;
        node->AddRef();
        ++v.mLast;
        return;
    }
    void *raw = node;
    v.EmplaceReallocate(v.mLast, &raw);
}

} // namespace

// ----- RefPtrVector --------------------------------------------------------------------------------

void RefPtrVector::Clear() noexcept
{
    void **first = mFirst;
    void **last = mLast;
    if (first == last) return;
    for (void **p = first; p != last; ++p)
        if (*p) static_cast<cIGZUnknown *>(*p)->Release();
    mLast = mFirst;
}

void RefPtrVector::Destroy() noexcept
{
    void **first = mFirst;
    if (!first) return;
    for (void **p = first; p != mLast; ++p)
        if (*p) static_cast<cIGZUnknown *>(*p)->Release();
    uint32_t bytes = static_cast<uint32_t>(mEnd - mFirst) * sizeof(void *);
    void *block = first;
    if (bytes >= 0x1000) {
        // Large blocks were allocated 32-byte aligned with the real pointer stored just before them.
        block = first[-1];
        if (reinterpret_cast<uintptr_t>(first) - reinterpret_cast<uintptr_t>(block) - 4 > 0x1f) _invalid_parameter_noinfo_noreturn();
        bytes += 0x23; // the padding and the stored pointer, as the original's sized delete is passed
    }
    ::operator delete(block, bytes);
    mFirst = nullptr;
    mLast = nullptr;
    mEnd = nullptr;
}

// ----- cTSPersistResourceImpl ----------------------------------------------------------------------

bool cTSPersistResourceImpl::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kIidUnknown && riid != kIidPersistResource) return false;
    *out = this;
    AddRef();
    return true;
}

cGZPersistResourceKey cTSPersistResourceImpl::GetKey()
{
    return mKey;
}

bool cTSPersistResourceImpl::SetKey(const cGZPersistResourceKey &key)
{
    mKey = key;
    return true;
}

uint32_t cTSPersistResourceImpl::GetType()
{
    return mKey.type;
}

uint32_t cTSPersistResourceImpl::GetGroup()
{
    return mKey.group;
}

uint32_t cTSPersistResourceImpl::GetInstance()
{
    return mKey.instance;
}

bool cTSPersistResourceImpl::SetType(uint32_t type)
{
    mKey.type = type;
    return true;
}

bool cTSPersistResourceImpl::SetGroup(uint32_t group)
{
    mKey.group = group;
    return true;
}

bool cTSPersistResourceImpl::SetInstance(uint32_t instance)
{
    mKey.instance = instance;
    return true;
}

uint32_t cTSPersistResourceImpl::GetRefCount()
{
    return 0;
}

// ----- construction & destruction ------------------------------------------------------------------

cTSBehaviorTree::cTSBehaviorTree()
    : cTSPersistResourceImpl(),
      mRefCount(0),
      mVersion(0),
      mNodeCount(0),
      mType(0),
      mArgCount(0),
      mLocalCount(0),
      mFlags(0),
      mCacheFlags(0),
      mTreeVersion(0xffff8009u),
      mNodes{nullptr, nullptr, nullptr},
      mUnidentified38(nullptr),
      mPrimitives(nullptr),
      mName()
{
}

cTSBehaviorTree::~cTSBehaviorTree()
{
    if (mPrimitives) mPrimitives->Release();
    if (mUnidentified38) mUnidentified38->Release();
    mNodes.Destroy();
}

cTSBehaviorTree *cTSBehaviorTree::Create()
{
    return new (std::nothrow) cTSBehaviorTree();
}

// ----- interface -----------------------------------------------------------------------------------

bool cTSBehaviorTree::QueryInterface(uint32_t iid, void **out)
{
    cIGZUnknown *face = static_cast<cITSBehaviorTree *>(this);
    if (iid != kIidTree && iid != kIidSerializable) {
        face = static_cast<cTSPersistResourceImpl *>(this);
        if (iid != kIidUnknown && iid != kIidPersistResource) return false;
    }
    *out = face;
    face->AddRef();
    return true;
}

uint32_t cTSBehaviorTree::AddRef()
{
    return ++mRefCount;
}

uint32_t cTSBehaviorTree::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    --mRefCount;
    return mRefCount;
}

uint32_t cTSBehaviorTree::GetGZCLSID()
{
    return kClassId;
}

int16_t cTSBehaviorTree::GetFormatVersion()
{
    return mVersion;
}

void cTSBehaviorTree::SetFormatVersion(int16_t version)
{
    mVersion = version;
}

uint32_t cTSBehaviorTree::GetTreeVersion()
{
    return mTreeVersion;
}

void cTSBehaviorTree::SetTreeVersion(uint32_t version)
{
    mTreeVersion = version;
}

uint8_t cTSBehaviorTree::GetTreeType()
{
    return mType;
}

void cTSBehaviorTree::SetTreeType(uint8_t type)
{
    mType = type;
}

// The format word compares as a signed 16-bit value against 0x8002 and 0x8001.
// Narrowing (0x46bd30 / 0x46a7d0): original builds al over zero-extended mVersion, leaving mVersion's high
// byte in ah; no caller reads above the low byte, so return uint8_t cleanly.
uint8_t cTSBehaviorTree::GetArgCount()
{
    if (mVersion >= static_cast<int16_t>(0x8002)) return mArgCount;
    if (mVersion == static_cast<int16_t>(0x8001)) return mArgCount > 4 ? 4u : mArgCount;
    return 8u;
}

void cTSBehaviorTree::SetArgCount(uint8_t count)
{
    mArgCount = count;
}

uint8_t cTSBehaviorTree::GetLocalCount()
{
    if (mVersion >= static_cast<int16_t>(0x8002)) return mLocalCount;
    if (mVersion == static_cast<int16_t>(0x8001)) return mLocalCount > 4 ? 4u : mLocalCount;
    return 0u;
}

void cTSBehaviorTree::SetLocalCount(uint32_t v)
{
    mLocalCount = static_cast<uint8_t>(v);
}

uint8_t cTSBehaviorTree::GetFlags()
{
    return mFlags;
}

void cTSBehaviorTree::SetFlags(uint32_t v)
{
    mFlags = static_cast<uint8_t>(v);
}

uint8_t cTSBehaviorTree::GetCacheFlags()
{
    return mCacheFlags;
}

void cTSBehaviorTree::SetCacheFlags(uint8_t flags)
{
    mCacheFlags = flags;
}

uint16_t cTSBehaviorTree::GetNodeCount()
{
    return mNodeCount;
}

void cTSBehaviorTree::SetNodeCount(uint16_t)
{
}

cITSBehaviorNode *cTSBehaviorTree::GetNode(uint32_t index)
{
    if (index >= mNodes.Size()) return nullptr;
    return static_cast<cITSBehaviorNode *>(mNodes.mFirst[index]);
}

cITSBehaviorNode *cTSBehaviorTree::UnidentifiedSlot23(uint32_t)
{
    return nullptr;
}

bool cTSBehaviorTree::UnidentifiedSlot25(uint32_t)
{
    return false;
}

cITSBehaviorPrimitives *cTSBehaviorTree::GetPrimitives()
{
    return mPrimitives;
}

void cTSBehaviorTree::SetPrimitives(cITSBehaviorPrimitives *primitives)
{
    cITSBehaviorPrimitives *old = mPrimitives;
    if (primitives == old) return;
    if (primitives) primitives->AddRef();
    mPrimitives = primitives;
    if (old) old->Release();
}

cIGZString *cTSBehaviorTree::GetName()
{
    return &mName;
}

cIGZString *cTSBehaviorTree::SetName(const cIGZString *name)
{
    // Virtual dispatch through mName's vtable slot 16 (0x46e170 tail-jumps to cIGZString::operator=).
    return &static_cast<cIGZString &>(mName).operator=(*name);
}

cITSBehaviorTree *cTSBehaviorTree::AsBehaviorTree()
{
    return this;
}

cITSBehaviorTree *cTSBehaviorTree::AsBehaviorTreeConst()
{
    return this;
}

uint32_t cTSBehaviorTree::GetRefCount()
{
    return mRefCount;
}

// ----- nodes ---------------------------------------------------------------------------------------

bool cTSBehaviorTree::AddNode(uint32_t opcode, uint32_t trueTarget, uint32_t falseTarget, const XPrimParam *param)
{
    if (mNodes.Size() >= kMaxNodes) return false;
    cTSBehaviorNode *node = new cTSBehaviorNode();
    ++node->mRefCount; // the slot-1 AddRef of the new block (0x469a20)
    node->SetOpcode(opcode);
    node->SetTrueTarget(trueTarget);
    node->SetFalseTarget(falseTarget);
    node->CopyParamFrom(param);
    PushNode(mNodes, node);
    mNodeCount = static_cast<uint16_t>(mNodes.Size());
    node->Release();
    return true;
}

void cTSBehaviorTree::ClearNodes()
{
    mNodes.Clear();
    mNodeCount = static_cast<uint16_t>(mNodes.Size());
}

// ORIGINAL-BUG: IsJumpTarget (0x46c3f0), CheckNode (0x46c470), AnalyseFlags (0x469a30), VisitGraph (0x46e3f0),
// ExportTo (0x469cb0), and Read (0x46d530) compare the 16-bit node count as signed int16_t, so trees with
// 0x8000..0xfffb nodes compare negative and behave as empty in these loops (benign value bug, matched).
bool cTSBehaviorTree::IsJumpTarget(int32_t index)
{
    if (index < 0) return false;
    if (index >= static_cast<int16_t>(GetNodeCount())) return false;
    // GetNodeCount() is intentionally re-read before and after each iteration (observable via virtual dispatch).
    int32_t count = static_cast<int16_t>(GetNodeCount());
    for (int32_t i = 0; i < count;) {
        if (i != index) {
            cITSBehaviorNode *node = GetNode(static_cast<uint32_t>(i));
            // UB-guard narrowing (0x46c3f0): failed Read can leave mNodeCount > mNodes.Size(), yielding nullptr.
            if (node && node->GetTrueTarget() == static_cast<uint32_t>(index)) return true;
            node = GetNode(static_cast<uint32_t>(i));
            if (node && node->GetFalseTarget() == static_cast<uint32_t>(index)) return true;
        }
        ++i;
        count = static_cast<int16_t>(GetNodeCount());
    }
    return false;
}

uint8_t cTSBehaviorTree::CheckNode(int16_t index)
{
    cITSBehaviorNode *node = GetNode(static_cast<uint32_t>(static_cast<int32_t>(index)));
    Held hold(node);
    if (!node) return 1;
    int16_t opcode = static_cast<int16_t>(node->GetOpcode());
    if (opcode < 0x100) {
        // Precondition in game: SetPrimitives precedes CheckNode for primitive opcodes (0x46c470 does not check null).
        return mPrimitives->CheckNode(node);
    }
    // A subroutine call: no node may jump to the error exit (0xfffe).
    int32_t i = 0;
    if (0 >= static_cast<int16_t>(GetNodeCount())) return 1;
    do {
        cITSBehaviorNode *n = GetNode(static_cast<uint32_t>(i));
        Held holdN(n);
        // UB-guard narrowing (0x46c470): failed Read can leave mNodeCount > mNodes.Size(), yielding nullptr.
        if (n) {
            if (n->GetTrueTarget() == 0xfffe) return 0;
            if (n->GetFalseTarget() == 0xfffe) return 0;
        }
        ++i;
    } while (i < static_cast<int16_t>(GetNodeCount()));
    return 1;
}

// ----- analysis, graph traversal, and export -------------------------------------------------------

void cTSBehaviorTree::AnalyseFlags(ifaces::cTSBehavior *provider)
{
    mFlags = (mFlags & 0xf9) | 1;
    int32_t count = static_cast<int16_t>(mNodeCount);
    if (count <= 0) return;
    for (int32_t i = 0; i < count; ++i) {
        cITSBehaviorNode *node = static_cast<uint32_t>(i) < mNodes.Size()
                                     ? static_cast<cITSBehaviorNode *>(mNodes.mFirst[i])
                                     : nullptr;
        // UB-guard narrowing (0x469a30): failed Read can leave mNodeCount > mNodes.Size(), yielding nullptr.
        if (!node) continue;
        int16_t opcode = static_cast<int16_t>(node->GetOpcode());
        switch (opcode) {
        case 2: {
            // Opcode 2: the operand bytes decide. Byte +0xa (12, 28 and 29 only) then byte +9 (anything in 3..21
            // except 8, 14, 15 and 16).
            const uint8_t *param = reinterpret_cast<const uint8_t *>(node->GetParam());
            uint32_t a = static_cast<uint32_t>(param[0xa]) - 12;
            if (a <= 0x11 && (a == 0 || a == 16 || a == 17)) {
                uint32_t b = static_cast<uint32_t>(param[9]) - 3;
                if (b <= 0x12 && b != 5 && b != 11 && b != 12 && b != 13) mFlags |= 2;
            }
            break;
        }
        case 20:
        case 28:
            mFlags |= 6;
            break;
        case 50:
            mFlags |= 4;
            break;
        case 126:
            mFlags |= 2;
            break;
        default:
            if (opcode > 0xff) {
                cITSBehaviorTree *tree = static_cast<cITSBehaviorTree *>(provider->GetTree(static_cast<uint16_t>(opcode)));
                Held hold(tree);
                if (tree) {
                    uint8_t flags = tree->GetFlags();
                    if (!(flags & 1)) {
                        tree->AnalyseFlags(provider);
                        flags = tree->GetFlags();
                    }
                    if (flags & 4) mFlags |= 4;
                    if (flags & 2) mFlags |= 2;
                }
            }
            break;
        }
        if ((mFlags & 6) == 6) return;
    }
}

void cTSBehaviorTree::VisitGraph(cITSBehaviorTreeVisitor *visitor)
{
    // The original (0x46e3f0) also maintains a fourth local vector (pushed/popped in Pass 2, never read); omitted.
    std::vector<int16_t> nodeStack;
    std::vector<int16_t> parentStack;
    std::vector<int16_t> depthStack;
    std::map<int16_t, int16_t> minDepth;

    visitor->Begin();

    // Pass 1: DFS from node 0 to find each reachable node's minimum depth.
    nodeStack.push_back(0);
    depthStack.push_back(0);
    while (!nodeStack.empty()) {
        int16_t nodeIdx = nodeStack.back();
        nodeStack.pop_back();
        int16_t depth = depthStack.back();
        depthStack.pop_back();

        if (minDepth.find(nodeIdx) == minDepth.end()) {
            minDepth[nodeIdx] = depth;
            cITSBehaviorNode *node = GetNode(static_cast<uint32_t>(static_cast<int32_t>(nodeIdx)));
            if (node) {
                uint16_t falseTarget = node->GetFalseTarget();
                uint16_t trueTarget = node->GetTrueTarget();
                if (falseTarget < 0xfffc &&
                    static_cast<uint32_t>(falseTarget) != static_cast<uint32_t>(static_cast<int32_t>(nodeIdx)) &&
                    falseTarget != trueTarget) {
                    nodeStack.push_back(static_cast<int16_t>(falseTarget));
                    depthStack.push_back(static_cast<int16_t>(depth + 1));
                }
                if (trueTarget < 0xfffc &&
                    static_cast<uint32_t>(trueTarget) != static_cast<uint32_t>(static_cast<int32_t>(nodeIdx))) {
                    nodeStack.push_back(static_cast<int16_t>(trueTarget));
                    depthStack.push_back(static_cast<int16_t>(depth + 1));
                }
            }
            if (nodeStack.size() > 0x1000) break;
        } else {
            if (depth < minDepth[nodeIdx]) minDepth[nodeIdx] = depth;
        }
    }

    // Pass 2: DFS from node 0 emitting tree nodes and back/cross edges.
    nodeStack.push_back(0);
    depthStack.push_back(0);
    parentStack.push_back(-1);
    std::set<uint16_t> visited;

    while (!nodeStack.empty()) {
        int16_t nodeIdx = nodeStack.back();
        nodeStack.pop_back();
        int16_t parent = parentStack.back();
        parentStack.pop_back();
        int16_t depth = depthStack.back();
        depthStack.pop_back();

        visited.insert(static_cast<uint16_t>(nodeIdx));

        if (minDepth[nodeIdx] < depth) {
            visitor->OnBackEdge(static_cast<uint16_t>(parent), static_cast<uint16_t>(minDepth[parent]),
                                static_cast<uint16_t>(nodeIdx), static_cast<uint16_t>(minDepth[nodeIdx]));
        } else {
            cITSBehaviorNode *node = GetNode(static_cast<uint32_t>(static_cast<int32_t>(nodeIdx)));
            if (node) {
                uint16_t falseTarget = node->GetFalseTarget();
                uint16_t trueTarget = node->GetTrueTarget();
                if (falseTarget < 0xfffc &&
                    static_cast<uint32_t>(falseTarget) != static_cast<uint32_t>(static_cast<int32_t>(nodeIdx)) &&
                    falseTarget != trueTarget) {
                    nodeStack.push_back(static_cast<int16_t>(falseTarget));
                    depthStack.push_back(static_cast<int16_t>(depth + 1));
                    parentStack.push_back(nodeIdx);
                }
                if (trueTarget < 0xfffc &&
                    static_cast<uint32_t>(trueTarget) != static_cast<uint32_t>(static_cast<int32_t>(nodeIdx))) {
                    nodeStack.push_back(static_cast<int16_t>(trueTarget));
                    depthStack.push_back(static_cast<int16_t>(depth + 1));
                    parentStack.push_back(nodeIdx);
                }
                visitor->OnNode(static_cast<uint16_t>(nodeIdx), trueTarget, falseTarget);
            }
            if (nodeStack.size() > 0x1000) break;
        }
    }

    // Pass 3: report unreachable nodes (1 .. count - 1).
    int16_t count = static_cast<int16_t>(GetNodeCount());
    for (int32_t i = 1; i < count; ++i) {
        (void)GetNode(static_cast<uint32_t>(i));
        uint16_t idx = static_cast<uint16_t>(i);
        if (visited.find(idx) == visited.end()) visitor->OnUnreachableNode(idx);
    }

    visitor->End();
}

void cTSBehaviorTree::ExportTo(cITSBehaviorTree *dest)
{
    dest->ClearNodes();
    dest->SetFormatVersion(mVersion);
    dest->SetTreeType(mType);
    dest->SetArgCount(mArgCount);
    dest->SetLocalCount(mLocalCount);
    dest->SetFlags(static_cast<uint8_t>(mFlags & 0xfe));
    dest->SetCacheFlags(mCacheFlags);
    dest->SetTreeVersion(mTreeVersion);
    if (0 >= static_cast<int16_t>(mNodeCount)) return;
    for (int32_t i = 0; i < static_cast<int16_t>(mNodeCount); ++i) {
        cITSBehaviorNode *node = GetNode(static_cast<uint32_t>(i));
        Held hold(node);
        // UB-guard narrowing (0x469cb0): failed Read can leave mNodeCount > mNodes.Size(), yielding nullptr.
        if (!node) continue;
        alignas(4) uint8_t param[XPrimParam::kSize] = {};
        XPrimParam *copy = node->CopyParamTo(reinterpret_cast<XPrimParam *>(param));
        uint16_t falseTarget = node->GetFalseTarget();
        uint16_t trueTarget = node->GetTrueTarget();
        uint16_t opcode = node->GetOpcode();
        dest->AddNode(opcode, trueTarget, falseTarget, copy);
    }
}

// ----- serialisation -------------------------------------------------------------------------------

bool cTSBehaviorTree::Write(ifaces::cIGZOStream *stream)
{
    // The name goes out as a zero-filled 0x40-byte block.
    struct Block {
        uint8_t *p;
        ~Block() { ::operator delete(p); }
    } block{static_cast<uint8_t *>(::operator new(kNameBytes))};
    std::memset(block.p, 0, kNameBytes);
    // UB-guard narrowing (0x46ef80): original memcpy'd full mName length into the 0x40-byte heap block,
    // overflowing on names > 0x40 bytes set via SetName; clamp copy to kNameBytes.
    const size_t copyLen = std::min<size_t>(mName.mString.size(), kNameBytes);
    std::memcpy(block.p, mName.mString.c_str(), copyLen);
    stream->SetVoid(block.p, kNameBytes);
    stream->SetSint16(static_cast<int16_t>(0x8009));
    stream->SetSint16(static_cast<int16_t>(mNodeCount));
    stream->SetUint8(mType);
    stream->SetUint8(mArgCount);
    stream->SetUint8(mLocalCount);
    stream->SetUint8(mFlags);
    stream->SetSint32(static_cast<int32_t>(mTreeVersion));
    stream->SetUint8(mCacheFlags);
    if (mNodes.Size() != 0) {
        uint32_t i = 0;
        do {
            if (stream->GetError() != 0) break;
            cITSBehaviorNode *node = static_cast<cITSBehaviorNode *>(mNodes.mFirst[i]);
            node->Write(stream);
            ++i;
        } while (i < mNodes.Size());
    }
    return stream->GetError() == 0;
}

bool cTSBehaviorTree::Read(ifaces::cIGZIStream *stream)
{
    mNodes.Clear();
    // UB-guard narrowing (0x46d530): original ran unbounded strlen over an uninitialized 0x40-byte stack buffer
    // (reading past the array when no NUL is present, or reading indeterminate bytes if GetVoid writes nothing);
    // zero-initialize and scan bounded to kNameBytes instead.
    char text[kNameBytes] = {};
    stream->GetVoid(text, kNameBytes);
    const char *end = std::find(text, text + kNameBytes, '\0');
    mName.mString.assign(text, static_cast<size_t>(end - text));
    stream->GetSint16(&mVersion);
    if (mVersion > 0) {
        // The old format has no signature: the first word is the node count.
        mNodeCount = static_cast<uint16_t>(mVersion);
        mType = 0;
        mArgCount = 4;
        mLocalCount = 4;
        mFlags = 0;
        mCacheFlags = 0;
        mTreeVersion = 0;
    } else {
        stream->GetSint16(reinterpret_cast<int16_t *>(&mNodeCount));
        stream->GetUint8(&mType);
        stream->GetUint8(&mArgCount);
        stream->GetUint8(&mLocalCount);
        stream->GetUint8(&mFlags);
        stream->GetSint32(reinterpret_cast<int32_t *>(&mTreeVersion));
        if (mVersion >= static_cast<int16_t>(0x8009))
            stream->GetUint8(&mCacheFlags);
        else
            mCacheFlags = 0;
        if (mVersion < static_cast<int16_t>(0x8008)) mFlags = 0;
        mFlags &= 0xfe;
    }
    if (0 < static_cast<int16_t>(mNodeCount)) {
        int32_t i = 0;
        do {
            if (stream->GetError() != 0) break;
            cTSBehaviorNode *node = new cTSBehaviorNode();
            ++node->mRefCount; // 0x469a20, the slot-1 AddRef called directly
            Held local(node, Held::kAdopt); // owns the reference just taken; Released at scope exit
            PushNode(mNodes, node);
            cITSBehaviorNode *element = static_cast<cITSBehaviorNode *>(mNodes.mFirst[i]);
            element->Read(stream, static_cast<int32_t>(mVersion));
            ++i;
        } while (i < static_cast<int16_t>(mNodeCount));
    }
    return stream->GetError() == 0;
}

// ----- RVA hook adapters ---------------------------------------------------------------------------

using TA = cTSBehaviorTreeAdapters;

[[msvc::forceinline_calls]] uint32_t __fastcall TA::GetGZCLSID(Self *self, void *)
{
    return self->Self::GetGZCLSID();
}

[[msvc::forceinline_calls]] bool __fastcall TA::QueryInterface(Self *self, void *, uint32_t iid, void **out)
{
    return self->Self::QueryInterface(iid, out);
}

[[msvc::forceinline_calls]] uint8_t __fastcall TA::GetArgCount(Self *self, void *)
{
    return self->Self::GetArgCount();
}

[[msvc::forceinline_calls]] uint8_t __fastcall TA::GetLocalCount(Self *self, void *)
{
    return self->Self::GetLocalCount();
}

[[msvc::forceinline_calls]] void __fastcall TA::SetLocalCount(Self *self, void *, uint32_t v)
{
    self->Self::SetLocalCount(v);
}

[[msvc::forceinline_calls]] void __fastcall TA::SetFlags(Self *self, void *, uint32_t v)
{
    self->Self::SetFlags(v);
}

[[msvc::forceinline_calls]] uint16_t __fastcall TA::GetNodeCount(Self *self, void *)
{
    return self->Self::GetNodeCount();
}

[[msvc::forceinline_calls]] cITSBehaviorNode *__fastcall TA::GetNode(Self *self, void *, uint32_t index)
{
    return self->Self::GetNode(index);
}

[[msvc::forceinline_calls]] bool __fastcall TA::AddNode(Self *self, void *, uint32_t opcode, uint32_t trueTarget,
                                                        uint32_t falseTarget, const XPrimParam *param)
{
    return self->Self::AddNode(opcode, trueTarget, falseTarget, param);
}

[[msvc::forceinline_calls]] void __fastcall TA::ClearNodes(Self *self, void *)
{
    self->Self::ClearNodes();
}

[[msvc::forceinline_calls]] bool __fastcall TA::IsJumpTarget(Self *self, void *, int32_t index)
{
    return self->Self::IsJumpTarget(index);
}

[[msvc::forceinline_calls]] uint8_t __fastcall TA::CheckNode(Self *self, void *, int16_t index)
{
    return self->Self::CheckNode(index);
}

[[msvc::forceinline_calls]] void __fastcall TA::ExportTo(Self *self, void *, cITSBehaviorTree *dest)
{
    self->Self::ExportTo(dest);
}

[[msvc::forceinline_calls]] cIGZString *__fastcall TA::SetName(Self *self, void *, const cIGZString *name)
{
    return self->Self::SetName(name);
}

[[msvc::forceinline_calls]] void __fastcall TA::AnalyseFlags(Self *self, void *, ifaces::cTSBehavior *provider)
{
    self->Self::AnalyseFlags(provider);
}

[[msvc::forceinline_calls]] void __fastcall TA::VisitGraph(Self *self, void *, cITSBehaviorTreeVisitor *visitor)
{
    self->Self::VisitGraph(visitor);
}

[[msvc::forceinline_calls]] bool __fastcall TA::Write(Self *self, void *, ifaces::cIGZOStream *stream)
{
    return self->Self::Write(stream);
}

[[msvc::forceinline_calls]] bool __fastcall TA::Read(Self *self, void *, ifaces::cIGZIStream *stream)
{
    return self->Self::Read(stream);
}

[[msvc::forceinline_calls]] cTSBehaviorTree *__fastcall TA::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~cTSBehaviorTree();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
