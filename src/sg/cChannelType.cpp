// nGZSceneDBAnim::cChannelTypeF1..F4, cChannelTypeXYZ and cChannelTypeQ (lane 261117m, row AN-2a; real C++ since lane
// 261211d). Layout, interfaces and RVAs: src/sg/cChannelType.h.
#include "sg/cChannelType.h"

#include "gz/cIGZCOM.h"
#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistWriter.h"
#include "rz/StaticGetters.h"        // GZCOM
#include "sg/cIKStrategyCommon.h"    // At, the cIGZUnknown and persist iids
#include "sg/cObjectGraphNodeImpl.h" // NewTypeName

// The constructors' hook targets (cChannelType.h).
#pragma comment(linker, "/alternatename:_AN_cChannelTypeF1_Constructor=??0?$cChannelTypeF@$00@nGZSceneDBAnim@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cChannelTypeF2_Constructor=??0?$cChannelTypeF@$01@nGZSceneDBAnim@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cChannelTypeF3_Constructor=??0?$cChannelTypeF@$02@nGZSceneDBAnim@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cChannelTypeF4_Constructor=??0?$cChannelTypeF@$03@nGZSceneDBAnim@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cChannelTypeXYZ_Constructor=??0cChannelTypeXYZ@nGZSceneDBAnim@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cChannelTypeQ_Constructor=??0cChannelTypeQ@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

using ikstrategy::At;
using ikstrategy::kIidSerializable2;
using ikstrategy::kIidUnknown;

namespace {

// The singletons' cells (cChannelType.h), by component count.
template <uint32_t N> cIChannelTypeF<N> *&Cell();
template <> cIChannelTypeF<1> *&Cell<1>() { return ts2_rva_10f5b60; }
template <> cIChannelTypeF<2> *&Cell<2>() { return ts2_rva_10f5b64; }
template <> cIChannelTypeF<3> *&Cell<3>() { return ts2_rva_10f5b68; }
template <> cIChannelTypeF<4> *&Cell<4>() { return ts2_rva_10f5b6c; }

// A cell holds its type counted (the image's atexit thunks release it): a new type is counted and stored, then what the
// cell held is released. The type's constructor may have stored its own part there already: then nothing.
template <class Part, class Type> void Store(Part *&cell, Type *made)
{
    Part *const type = made;
    Part *const old = cell;
    if (type == old) return;
    type->AddRef();
    cell = type;
    if (old) old->Release();
}

} // namespace

uint32_t WriteNamedRecord(ifaces::cIGZPersistWriter *writer, cPersistTypeInfo info)
{
    uint32_t written;
    try {
        written = writer->WriteTypeInfo(&info);
    } catch (...) {
        if (info.mName) info.mName->Release();
        throw;
    }
    return info.mName ? info.mName->Release() : written;
}

// ---- cChannelTypeF<N>: life ----

// 0x9dbf30 F1, 0x9dc500 F2, 0x9dc9b0 F3, 0x9dce60 F4: the count cleared, then the framework's cChannelStrategy asked
// straight into the strategy (released if the ask throws).
template <uint32_t N> cChannelTypeF<N>::cChannelTypeF()
{
    GZCOM()->GetClassObject(kStrategyClassId, cIChannelStrategy::kIid, mStrategy.Address());
}

// 0x9dc040 F1, 0x9dc610 F2, 0x9dcac0 F3, 0x9dcf70 F4: the strategy cleared, then released.
template <uint32_t N> cChannelTypeF<N>::~cChannelTypeF()
{
    mStrategy.Reset();
}

// 0x9dc390 (folded with cAnimResourceConst's SetHeld): the new strategy counted, stored, the old one released.
template <uint32_t N> void cChannelTypeF<N>::SetStrategy(cIChannelStrategy *strategy)
{
    mStrategy.Assign(strategy);
}

// 0x9dc160 F1, 0x9dc710 F2, 0x9dcbc0 F3, 0x9dd070 F4: built on first use (operator new throws, so never null) and kept
// in the cell, counted, as its interface part.
template <uint32_t N> cIChannelTypeF<N> *__cdecl cChannelTypeF<N>::Instance()
{
    cIChannelTypeF<N> *&cell = Cell<N>();
    if (!cell) Store(cell, new cChannelTypeF);
    return cell;
}

// 0x9dc130 F1, 0x9dc6e0 F2, 0x9dcb90 F3, 0x9dd040 F4.
template <uint32_t N> cIGZUnknown *__cdecl cChannelTypeF<N>::InstanceUnknown()
{
    return static_cast<cIGZUnknown *>(Instance()); // never null (the cell is filled first)
}

// 0x9dc150 F1, 0x9dc700 F2, 0x9dcbb0 F3, 0x9dd060 F4.
template <uint32_t N> uint32_t __cdecl cChannelTypeF<N>::ClassId()
{
    return kClassId;
}

// ---- cIGZUnknown ----

// 0x9dc280 F1, 0x9dc800 F2, 0x9dccb0 F3, 0x9dd160 F4 (ret 8). cIGZUnknown (1) and cIGZPersistSerializable2 answer the
// persist face, cIChannelType its face, the type's own cIChannelTypeF<N> iid its part; each counted through the
// cIGZUnknown. Any other iid, or no out pointer: false.
template <uint32_t N> bool cChannelTypeF<N>::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    switch (riid) {
    case kIidUnknown:
    case kIidSerializable2: *ppv = static_cast<cIGZPersistSerializable2 *>(this); break;
    case cIChannelType::kIid: *ppv = static_cast<cIChannelType *>(this); break;
    case cIChannelTypeF<N>::kIid: *ppv = static_cast<cIChannelTypeF<N> *>(this); break;
    default: return false;
    }
    static_cast<cIGZUnknown *>(this)->AddRef();
    return true;
}

// 0x9dc120 and 0x9dc370 (folded): the count up; the count down, the object deleting itself (primary slot 0) at 0.
template <uint32_t N> uint32_t cChannelTypeF<N>::AddRef()
{
    return ++mRefCount;
}
template <uint32_t N> uint32_t cChannelTypeF<N>::Release()
{
    const uint32_t left = --mRefCount;
    if (left) return left;
    delete this;
    return 0;
}

// ---- cIGZPersistSerializable2 ----

// 0x9dc310 (folded): the type record is read and its name released; nothing else.
template <uint32_t N> void cChannelTypeF<N>::Read(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo info;
    reader->ReadTypeInfo(&info);
    if (info.mName) info.mName->Release();
}

// 0x9dc3e0 F1, 0x9dc890 F2, 0x9dcd40 F3, 0x9dd1f0 F4 (hidden out): {the type's name (a new counted name), its type id,
// version 1}.
template <uint32_t N> cPersistTypeInfo cChannelTypeF<N>::GetTypeInfo()
{
    cPersistTypeInfo info;
    info.mName = nGZSceneGraph::NewTypeName(kChannelTypeFName[N]);
    info.mTypeId = kClassId;
    info.mVersion = kVersion;
    return info;
}

// 0x9dc4a0 F1, 0x9dc950 F2, 0x9dce00 F3, 0x9dd2b0 F4: the type record written (writer slot 28) and its name released.
template <uint32_t N> uint32_t cChannelTypeF<N>::WriteTypeRecord(ifaces::cIGZPersistWriter *writer)
{
    return WriteNamedRecord(writer, cChannelTypeF::GetTypeInfo());
}
template <uint32_t N> void cChannelTypeF<N>::Write(ifaces::cIGZPersistWriter *writer)
{
    WriteTypeRecord(writer);
}

// ---- cIChannelType ----

// 0x2bc28f F1 (folded: 1), F2's, 0x9dcc94 F3 (folded: 3), 0x9dd144 F4 (folded: 4).
template <uint32_t N> uint32_t cChannelTypeF<N>::ComponentCount()
{
    return N;
}
// 0x9dc260: slot 0's answer.
template <uint32_t N> uint32_t cChannelTypeF<N>::Count()
{
    return ComponentCount();
}
// 0x9dc240: Count floats, in bytes.
template <uint32_t N> uint32_t cChannelTypeF<N>::ByteSize()
{
    return Count() * sizeof(float);
}
// The F types key every component (slot 3 shares the component count's body).
template <uint32_t N> int32_t cChannelTypeF<N>::KeyChannelCount()
{
    return static_cast<int32_t>(N);
}
// 0x7d8120 (folded): the strategy, uncounted.
template <uint32_t N> cIChannelStrategy *cChannelTypeF<N>::GetHandler()
{
    return mStrategy.Get();
}

template class cChannelTypeF<1>;
template class cChannelTypeF<2>;
template class cChannelTypeF<3>;
template class cChannelTypeF<4>;

// ---- cChannelTypeXYZ ----

// 0x9dd310: F3's constructor, then the framework's cChannelStrategyXYZ asked into a local and handed to SetStrategy
// (released after; on unwind F3's destructor runs).
cChannelTypeXYZ::cChannelTypeXYZ()
{
    fx::CountedRef<cIChannelStrategy> strategy;
    GZCOM()->GetClassObject(kStrategyClassId, cIChannelStrategy::kIid, strategy.Address());
    cChannelTypeF3::SetStrategy(strategy.Get());
}
// 0x9dd470: nothing of its own; F3's destructor releases the strategy.
cChannelTypeXYZ::~cChannelTypeXYZ() = default;

// 0x9dd510: as F3's, in its own cell.
cIChannelTypeXYZ *__cdecl cChannelTypeXYZ::Instance()
{
    cIChannelTypeXYZ *&cell = ts2_rva_10f5b74;
    if (!cell) Store(cell, new cChannelTypeXYZ);
    return cell;
}
// 0x9dd4e0.
cIGZUnknown *__cdecl cChannelTypeXYZ::InstanceUnknown()
{
    return static_cast<cIGZUnknown *>(Instance()); // never null (the cell is filled first)
}
// 0x9dd500.
uint32_t __cdecl cChannelTypeXYZ::ClassId()
{
    return kClassId;
}

// 0x9dd5f0 (ret 8): its own iid its part (counted), anything else F3's answer.
bool cChannelTypeXYZ::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == cIChannelTypeXYZ::kIid) {
        if (!ppv) return false;
        *ppv = static_cast<cIChannelTypeXYZ *>(this);
        static_cast<cIGZUnknown *>(this)->AddRef();
        return true;
    }
    return cChannelTypeF3::QueryInterface(riid, ppv);
}

// 0x3b7bd0 (folded): its own type record read, then F3's, then its own name released (on unwind too).
void cChannelTypeXYZ::Read(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo info;
    reader->ReadTypeInfo(&info);
    try {
        cChannelTypeF3::Read(reader);
    } catch (...) {
        if (info.mName) info.mName->Release();
        throw;
    }
    if (info.mName) info.mName->Release();
}

// 0x9dd650 (hidden out): {"cChannelTypeXYZ", 0x5b0aff38, version 1}.
cPersistTypeInfo cChannelTypeXYZ::GetTypeInfo()
{
    cPersistTypeInfo info;
    info.mName = nGZSceneGraph::NewTypeName("cChannelTypeXYZ");
    info.mTypeId = kClassId;
    info.mVersion = kVersion;
    return info;
}

// 0x9dd710: its own record written and its name released, then F3's (F3's answer).
uint32_t cChannelTypeXYZ::WriteTypeRecord(ifaces::cIGZPersistWriter *writer)
{
    WriteNamedRecord(writer, cChannelTypeXYZ::GetTypeInfo());
    return cChannelTypeF3::WriteTypeRecord(writer);
}
void cChannelTypeXYZ::Write(ifaces::cIGZPersistWriter *writer)
{
    WriteTypeRecord(writer);
}

// ---- cChannelTypeQ ----

// 0x9dd780: F4's constructor, then the framework's cChannelStrategyQ asked into a local and handed to SetStrategy.
cChannelTypeQ::cChannelTypeQ()
{
    fx::CountedRef<cIChannelStrategy> strategy;
    GZCOM()->GetClassObject(kStrategyClassId, cIChannelStrategy::kIid, strategy.Address());
    cChannelTypeF4::SetStrategy(strategy.Get());
}
// 0x9dd8e0: nothing of its own; F4's destructor releases the strategy.
cChannelTypeQ::~cChannelTypeQ() = default;

// 0x9dd9a0: as F4's, in its own cell.
cIChannelTypeQ *__cdecl cChannelTypeQ::Instance()
{
    cIChannelTypeQ *&cell = ts2_rva_10f5b88;
    if (!cell) Store(cell, new cChannelTypeQ);
    return cell;
}
// 0x9dd970.
cIGZUnknown *__cdecl cChannelTypeQ::InstanceUnknown()
{
    return static_cast<cIGZUnknown *>(Instance()); // never null (the cell is filled first)
}
// 0x9dd990.
uint32_t __cdecl cChannelTypeQ::ClassId()
{
    return kClassId;
}

// 0x9dda80 (ret 8): its own iid its part (counted), anything else F4's answer.
bool cChannelTypeQ::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == cIChannelTypeQ::kIid) {
        if (!ppv) return false;
        *ppv = static_cast<cIChannelTypeQ *>(this);
        static_cast<cIGZUnknown *>(this)->AddRef();
        return true;
    }
    return cChannelTypeF4::QueryInterface(riid, ppv);
}

// 0x3b7bd0 (folded): its own type record read, then F4's, then its own name released (on unwind too).
void cChannelTypeQ::Read(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo info;
    reader->ReadTypeInfo(&info);
    try {
        cChannelTypeF4::Read(reader);
    } catch (...) {
        if (info.mName) info.mName->Release();
        throw;
    }
    if (info.mName) info.mName->Release();
}

// 0x9ddae0 (hidden out): {"cChannelTypeQ", 0x1b115b24, version 1}.
cPersistTypeInfo cChannelTypeQ::GetTypeInfo()
{
    cPersistTypeInfo info;
    info.mName = nGZSceneGraph::NewTypeName("cChannelTypeQ");
    info.mTypeId = kClassId;
    info.mVersion = kVersion;
    return info;
}

// 0x9ddba0: its own record written and its name released, then F4's (F4's answer).
uint32_t cChannelTypeQ::WriteTypeRecord(ifaces::cIGZPersistWriter *writer)
{
    WriteNamedRecord(writer, cChannelTypeQ::GetTypeInfo());
    return cChannelTypeF4::WriteTypeRecord(writer);
}
void cChannelTypeQ::Write(ifaces::cIGZPersistWriter *writer)
{
    WriteTypeRecord(writer);
}

// 0x9dcc94 (folded with F3's component count): a rotation is keyed as three angles.
int32_t cChannelTypeQ::KeyChannelCount()
{
    return 3;
}
// 0x9dd960 (its own copy of 0x7d8120): the strategy, uncounted.
cIChannelStrategy *cChannelTypeQ::GetHandler()
{
    return mStrategy.Get();
}

// ---- the hooks' adapters ----

namespace {
template <class C> C *FromPersist(void *face)
{
    return At<C>(face, -C::kPersistFaceOffset);
}
cChannelTypeF1 *FromType(void *face)
{
    return At<cChannelTypeF1>(face, -cChannelTypeF1::kTypeFaceOffset);
}
} // namespace

template <class C> void __fastcall cChannelTypeAdapters<C>::Destruct(void *self, void *)
{
    [[msvc::forceinline_calls]] static_cast<C *>(self)->C::~C();
}
// 0x9dc0f0 F1, 0x9dc6c0 F2, 0x9dcb70 F3, 0x9dd020 F4, 0x9dd4c0 XYZ, 0x9dd930 Q: the destructor, then flag 1 frees the
// block (sized delete).
template <class C> void *__fastcall cChannelTypeAdapters<C>::DeletingDestructor(void *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] static_cast<C *>(self)->C::~C();
    if (flags & 1) ::operator delete(self, C::kSize);
    return self;
}
template <class C>
bool __fastcall cChannelTypeAdapters<C>::QueryInterface(void *persist, void *, uint32_t riid, void **ppv)
{
    return FromPersist<C>(persist)->C::QueryInterface(riid, ppv);
}
template <class C>
cPersistTypeInfo *__fastcall cChannelTypeAdapters<C>::GetTypeInfo(void *persist, void *, cPersistTypeInfo *out)
{
    [[msvc::forceinline_calls]] *out = FromPersist<C>(persist)->C::GetTypeInfo();
    return out;
}
template <class C>
uint32_t __fastcall cChannelTypeAdapters<C>::Write(void *persist, void *, ifaces::cIGZPersistWriter *writer)
{
    [[msvc::forceinline_calls]] return FromPersist<C>(persist)->C::WriteTypeRecord(writer);
}

template struct cChannelTypeAdapters<cChannelTypeF1>;
template struct cChannelTypeAdapters<cChannelTypeF2>;
template struct cChannelTypeAdapters<cChannelTypeF3>;
template struct cChannelTypeAdapters<cChannelTypeF4>;
template struct cChannelTypeAdapters<cChannelTypeXYZ>;
template struct cChannelTypeAdapters<cChannelTypeQ>;

// The six types' one Count and ByteSize bodies: each asks its own slots (through the face), so F1's qualified bodies
// serve all six.
uint32_t __fastcall cChannelTypeFaceAdapters::Count(void *face, void *)
{
    return FromType(face)->cChannelTypeF1::Count();
}
uint32_t __fastcall cChannelTypeFaceAdapters::ByteSize(void *face, void *)
{
    return FromType(face)->cChannelTypeF1::ByteSize();
}

} // namespace nGZSceneDBAnim
