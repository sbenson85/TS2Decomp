#include "gz/cGZPersistSurveyorWriter.h"

#include "game/vtable.h"
#include "gz/cIGZOStream.h"
#include "ifaces/cIGZPersistWriter.h"
#include "rz/cRZNullStreams.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cSGResource.h"

#include <new>

namespace {

void AssignRef(cGZPersistSurveyorWriter::Ref &slot, void *next)
{
    void *prev = slot.Get();
    if (next == prev) return;
    if (next != nullptr) static_cast<cIGZUnknown *>(next)->AddRef();
    *slot.Out() = next;
    if (prev != nullptr) static_cast<cIGZUnknown *>(prev)->Release();
}

} // namespace

cGZPersistSurveyorWriter *__cdecl cGZPersistSurveyorWriter::Create()
{
    return new cGZPersistSurveyorWriter();
}

cGZPersistSurveyorWriter::cGZPersistSurveyorWriter()
    : mRefCount(0), mStream(), mRoot(), mObjects(), mObjectIndex(), mResources(), mResourceIndex()
{
}

cGZPersistSurveyorWriter::~cGZPersistSurveyorWriter() = default;

bool cGZPersistSurveyorWriter::QueryInterface(uint32_t riid, void **ppvObj)
{
    if (ppvObj != nullptr && (riid == kIidUnknown || riid == kIidPersistWriter || riid == kIidSurveyorWriter)) {
        *ppvObj = this;
        AddRef();
        return true;
    }
    return false;
}

uint32_t cGZPersistSurveyorWriter::Release()
{
    const uint32_t next = --mRefCount;
    if (next == 0) {
        delete this;
        return 0;
    }
    return next;
}

void cGZPersistSurveyorWriter::WriteRoot(cIGZPersistResource2 *root, cIGZOStream *stream, cIGZUnknown * /*context*/)
{
    Clear();
    AssignRef(mRoot, root);
    AddObject(root);
    for (uint32_t i = 0; i < mObjects.size(); ++i) {
        auto *obj = static_cast<cIGZPersistSerializableReferent *>(mObjects[i].Get());
        // Narrowing vs ORIGINAL-BUG (0x9bf80d): original dereferences mObjects[i] unchecked if root was null;
        // guard against null here (documented in tests/gz_persist_surveyor_writer.cpp, db/status, and persistence.md).
        if (obj != nullptr) obj->Write(As<ifaces::cIGZPersistWriter>(this));
    }
    AssignRef(mStream, stream);
}

void cGZPersistSurveyorWriter::WriteSerialized(cIGZPersistSerializableReferent *object)
{
    if (object != nullptr) object->Write(As<ifaces::cIGZPersistWriter>(this));
}

void cGZPersistSurveyorWriter::WriteObjectRef(cIGZUnknown *object)
{
    void *referent = nullptr;
    if (object != nullptr) object->QueryInterface(cGZPersistBinaryReader::kSerializableIid, &referent);
    auto *face = static_cast<cIGZPersistSerializableReferent *>(referent);
    WriteFlaggedObject(face);
    if (face != nullptr) face->Release();
}

uint32_t cGZPersistSurveyorWriter::WriteFlaggedObject(cIGZPersistSerializableReferent *object)
{
    if (object == nullptr) return 0;
    void *owner = object->GetOwnerInfo();
    if (owner == mRoot.Get()) {
        AddObject(object);
        return 0;
    }
    if (mResourceIndex.find(owner) == mResourceIndex.end()) {
        mResources.push_back(Ref(owner));
        mResourceIndex[owner] = static_cast<uint32_t>(mResources.size() - 1);
    }
    return 0;
}

cIGZOStream *cGZPersistSurveyorWriter::GetCurrent()
{
    if (mStream.Get() != nullptr) return static_cast<cIGZOStream *>(mStream.Get());
    static Ref sNullStream = []() {
        auto *stream = new cRZNullOStream();
        return Ref(static_cast<cIGZOStream *>(stream));
    }();
    return static_cast<cIGZOStream *>(sNullStream.Get());
}

void cGZPersistSurveyorWriter::Clear()
{
    mRoot.Reset();
    mObjects.clear();
    mObjectIndex.clear();
    mResources.clear();
    mResourceIndex.clear();
}

cIGZPersistSerializableReferent *cGZPersistSurveyorWriter::GetObject(uint32_t index)
{
    return static_cast<cIGZPersistSerializableReferent *>(mObjects[index].Get());
}

uint32_t cGZPersistSurveyorWriter::GetObjectIndex(cIGZPersistSerializableReferent *object)
{
    auto it = mObjectIndex.find(object);
    return it != mObjectIndex.end() ? it->second : 0xffffffffu;
}

nGZSceneGraph::cISGResource *cGZPersistSurveyorWriter::GetResource(uint32_t index)
{
    return static_cast<nGZSceneGraph::cISGResource *>(mResources[index].Get());
}

uint32_t cGZPersistSurveyorWriter::GetResourceIndex(void *owner)
{
    auto it = mResourceIndex.find(owner);
    return it != mResourceIndex.end() ? it->second : 0xffffffffu;
}

void cGZPersistSurveyorWriter::AddObject(cIGZPersistSerializableReferent *object)
{
    if (mObjectIndex.find(object) == mObjectIndex.end()) {
        mObjects.push_back(Ref(object));
        mObjectIndex[object] = static_cast<uint32_t>(mObjects.size() - 1);
    }
}

cGZPersistSurveyorWriter *__cdecl cGZPersistSurveyorWriterAdapters::Create()
{
    return cGZPersistSurveyorWriter::Create();
}

cGZPersistSurveyorWriter *__fastcall cGZPersistSurveyorWriterAdapters::Construct(cGZPersistSurveyorWriter *self, void *)
{
    return new (self) cGZPersistSurveyorWriter();
}

cGZPersistSurveyorWriter *__fastcall cGZPersistSurveyorWriterAdapters::DeletingDestruct(cGZPersistSurveyorWriter *self,
                                                                                        void *, uint32_t flags)
{
    self->cGZPersistSurveyorWriter::~cGZPersistSurveyorWriter();
    if ((flags & 1u) != 0) ::operator delete(self, sizeof(cGZPersistSurveyorWriter));
    return self;
}

bool __fastcall cGZPersistSurveyorWriterAdapters::QueryInterface(cGZPersistSurveyorWriter *self, void *, uint32_t riid,
                                                                 void **ppvObj)
{
    return self->cGZPersistSurveyorWriter::QueryInterface(riid, ppvObj);
}

uint32_t __fastcall cGZPersistSurveyorWriterAdapters::Release(cGZPersistSurveyorWriter *self, void *)
{
    return self->cGZPersistSurveyorWriter::Release();
}

void __fastcall cGZPersistSurveyorWriterAdapters::WriteRoot(cGZPersistSurveyorWriter *self, void *,
                                                            cIGZPersistResource2 *root, cIGZOStream *stream,
                                                            cIGZUnknown *context)
{
    self->cGZPersistSurveyorWriter::WriteRoot(root, stream, context);
}

void __fastcall cGZPersistSurveyorWriterAdapters::WriteSerialized(cGZPersistSurveyorWriter *self, void *,
                                                                  cIGZPersistSerializableReferent *object)
{
    self->cGZPersistSurveyorWriter::WriteSerialized(object);
}

uint32_t __fastcall cGZPersistSurveyorWriterAdapters::WriteFlaggedObject(cGZPersistSurveyorWriter *self, void *,
                                                                         cIGZPersistSerializableReferent *object)
{
    return self->cGZPersistSurveyorWriter::WriteFlaggedObject(object);
}

cIGZOStream *__fastcall cGZPersistSurveyorWriterAdapters::GetCurrent(cGZPersistSurveyorWriter *self, void *)
{
    return self->cGZPersistSurveyorWriter::GetCurrent();
}

void __fastcall cGZPersistSurveyorWriterAdapters::Clear(cGZPersistSurveyorWriter *self, void *)
{
    self->cGZPersistSurveyorWriter::Clear();
}

uint32_t __fastcall cGZPersistSurveyorWriterAdapters::GetObjectIndex(cGZPersistSurveyorWriter *self, void *,
                                                                     cIGZPersistSerializableReferent *object)
{
    return self->cGZPersistSurveyorWriter::GetObjectIndex(object);
}

nGZSceneGraph::cISGResource *__fastcall cGZPersistSurveyorWriterAdapters::GetResource(cGZPersistSurveyorWriter *self,
                                                                                      void *, uint32_t index)
{
    return self->cGZPersistSurveyorWriter::GetResource(index);
}

uint32_t __fastcall cGZPersistSurveyorWriterAdapters::GetResourceIndex(cGZPersistSurveyorWriter *self, void *,
                                                                       void *owner)
{
    return self->cGZPersistSurveyorWriter::GetResourceIndex(owner);
}

void __fastcall cGZPersistSurveyorWriterAdapters::AddObject(cGZPersistSurveyorWriter *self, void *,
                                                            cIGZPersistSerializableReferent *object)
{
    self->cGZPersistSurveyorWriter::AddObject(object);
}
