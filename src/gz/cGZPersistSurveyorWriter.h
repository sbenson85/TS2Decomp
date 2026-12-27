#pragma once
#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

#include "gz/cGZPersistBinaryReader.h"
#include "gz/cIGZPersistWriter.h"

// cGZPersistSurveyorWriter (COM class 0xbb194c78, interface 0x9b194c66; vtable 0xe60e84, 40 slots).
// Surveys a persisted resource graph before cGZPersistBinaryWriter serializes it: all typed write slots are no-ops,
// while WriteRoot / WriteSerialized / WriteObjectRef / WriteFlaggedObject collect all reachable in-root objects and
// external resource owners in encounter order with O(log N) pointer-to-index maps. RVAs are 1.18.0.187.
class cGZPersistSurveyorWriter : public cIGZPersistSurveyorWriter {
public:
    static constexpr uint32_t kVTable = 0xe60e84;
    static constexpr uint32_t kIidUnknown = 0x00000001;
    static constexpr uint32_t kIidPersistWriter = 0x1b0aab0e;
    static constexpr uint32_t kIidSurveyorWriter = 0x9b194c66;
    static const void *OwnVTable();

    static cGZPersistSurveyorWriter *__cdecl Create(); // COM factory 0x9b3170

    cGZPersistSurveyorWriter();          // 0x9bf180
    virtual ~cGZPersistSurveyorWriter(); // slot 39, 0x9bf310

    bool QueryInterface(uint32_t riid, void **ppvObj) override;                      // slot 0, 0x9bf640
    uint32_t AddRef() override { return ++mRefCount; }                               // slot 1, folded 0x148fb0
    uint32_t Release() override;                                                     // slot 2, 0x9bf670
    void WriteRoot(cIGZPersistResource2 *root, cIGZOStream *stream,
                   cIGZUnknown *context) override;                                   // slot 3, 0x9bf7c0

    uint32_t SetUint8(uint8_t) override { return 0; }                                // slot 4, folded 0x300a0
    uint32_t SetSint8(int8_t) override { return 0; }                                 // slot 5, folded 0x300a0
    uint32_t SetByte(uint8_t) override { return 0; }                                 // slot 6, folded 0x300a0
    uint32_t SetSint16(int16_t) override { return 0; }                               // slot 7, folded 0x300a0
    uint32_t SetUint16(uint16_t) override { return 0; }                              // slot 8, folded 0x300a0
    uint32_t SetSint32(int32_t) override { return 0; }                               // slot 9, folded 0x300a0
    uint32_t SetUint32(uint32_t) override { return 0; }                              // slot 10, folded 0x300a0
    uint32_t SetFloat32(float) override { return 0; }                                // slot 11, folded 0x300a0
    uint32_t SetFloat64(double) override { return 0; }                               // slot 12, folded 0x1b9a50
    uint32_t SetUint8Array(const uint8_t *, uint32_t) override { return 0; }         // slot 13, folded 0x1b9a50
    uint32_t SetBytesA(const void *, uint32_t) override { return 0; }                // slot 14, folded 0x1b9a50
    uint32_t SetBytesB(const void *, uint32_t) override { return 0; }                // slot 15, folded 0x1b9a50
    uint32_t SetSint16Array(const int16_t *, uint32_t) override { return 0; }        // slot 16, folded 0x1b9a50
    uint32_t SetUint16Array(const uint16_t *, uint32_t) override { return 0; }       // slot 17, folded 0x1b9a50
    uint32_t SetSint32Array(const int32_t *, uint32_t) override { return 0; }        // slot 18, folded 0x1b9a50
    uint32_t SetUint32Array(const uint32_t *, uint32_t) override { return 0; }       // slot 19, folded 0x1b9a50
    uint32_t SetFloat32Array(const float *, uint32_t) override { return 0; }         // slot 20, folded 0x1b9a50
    uint32_t SetFloat64Array(const double *, uint32_t) override { return 0; }        // slot 21, folded 0x1b9a50
    uint32_t SetVoid(const void *, uint32_t) override { return 0; }                  // slot 22, folded 0x1b9a50
    uint32_t WriteRZCharStr(const char *) override { return 0; }                     // slot 23, folded 0x300a0
    uint32_t WriteGZStr(const cIGZString *) override { return 0; }                   // slot 24, folded 0x300a0
    void WriteSerialized(cIGZPersistSerializableReferent *object) override;          // slot 25, 0x9bf690
    void WriteObjectRef(cIGZUnknown *object) override;                               // slot 26, folded 0x9bf780
    uint32_t WriteFlaggedObject(cIGZPersistSerializableReferent *object) override;   // slot 27, 0x9bf6b0
    uint32_t WriteTypeInfo(const cPersistTypeInfo *) override { return 0; }          // slot 28, folded 0x300a0
    cIGZOStream *GetCurrent() override;                                              // slot 29, 0x9bf5b0
    uint32_t GetGroup() override { return 0; }                                       // slot 30, folded 0x6c6b0
    void Clear() override;                                                           // slot 31, 0x9bf410
    void *GetOwner() override { return mRoot.Get(); }                                // slot 32, folded 0x145770
    uint32_t GetObjectCount() override { return static_cast<uint32_t>(mObjects.size()); } // slot 33, folded 0x806c60
    cIGZPersistSerializableReferent *GetObject(uint32_t index) override;             // slot 34, folded 0x808d30
    uint32_t GetObjectIndex(cIGZPersistSerializableReferent *object) override;       // slot 35, 0x9bf560
    uint32_t GetResourceCount() override { return static_cast<uint32_t>(mResources.size()); } // slot 36, folded 0x44c3b0
    nGZSceneGraph::cISGResource *GetResource(uint32_t index) override;               // slot 37, 0x9bf500
    uint32_t GetResourceIndex(void *owner) override;                                 // slot 38, 0x9bf510

    void AddObject(cIGZPersistSerializableReferent *object);                         // 0x9bf370

    using Ref = cGZPersistBinaryReader::Ref;

    uint32_t mRefCount;                                                 // +0x04
    Ref mStream;                                                        // +0x08
    Ref mRoot;                                                          // +0x0c
    std::vector<Ref> mObjects;                                          // +0x10
    std::map<cIGZPersistSerializableReferent *, uint32_t> mObjectIndex; // +0x1c
    std::vector<Ref> mResources;                                        // +0x24
    std::map<void *, uint32_t> mResourceIndex;                          // +0x30
};

static_assert(offsetof(cGZPersistSurveyorWriter, mRefCount) == 0x04, "cGZPersistSurveyorWriter: mRefCount at +0x04");
static_assert(offsetof(cGZPersistSurveyorWriter, mStream) == 0x08, "cGZPersistSurveyorWriter: mStream at +0x08");
static_assert(offsetof(cGZPersistSurveyorWriter, mRoot) == 0x0c, "cGZPersistSurveyorWriter: mRoot at +0x0c");
static_assert(offsetof(cGZPersistSurveyorWriter, mObjects) == 0x10, "cGZPersistSurveyorWriter: mObjects at +0x10");
static_assert(offsetof(cGZPersistSurveyorWriter, mObjectIndex) == 0x1c, "cGZPersistSurveyorWriter: mObjectIndex at +0x1c");
static_assert(offsetof(cGZPersistSurveyorWriter, mResources) == 0x24, "cGZPersistSurveyorWriter: mResources at +0x24");
static_assert(offsetof(cGZPersistSurveyorWriter, mResourceIndex) == 0x30, "cGZPersistSurveyorWriter: mResourceIndex at +0x30");
static_assert(sizeof(cGZPersistSurveyorWriter) == 0x38, "cGZPersistSurveyorWriter: size 0x38");

extern "C" const uint8_t ts2_cGZPersistSurveyorWriter_vftable;
#pragma comment(linker, "/alternatename:_ts2_cGZPersistSurveyorWriter_vftable=??_7cGZPersistSurveyorWriter@@6B@")
inline const void *cGZPersistSurveyorWriter::OwnVTable() { return &ts2_cGZPersistSurveyorWriter_vftable; }

struct cGZPersistSurveyorWriterAdapters {
    static cGZPersistSurveyorWriter *__cdecl Create();
    static cGZPersistSurveyorWriter *__fastcall Construct(cGZPersistSurveyorWriter *self, void *);
    static cGZPersistSurveyorWriter *__fastcall DeletingDestruct(cGZPersistSurveyorWriter *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(cGZPersistSurveyorWriter *self, void *, uint32_t riid, void **ppvObj);
    static uint32_t __fastcall Release(cGZPersistSurveyorWriter *self, void *);
    static void __fastcall WriteRoot(cGZPersistSurveyorWriter *self, void *, cIGZPersistResource2 *root,
                                     cIGZOStream *stream, cIGZUnknown *context);
    static void __fastcall WriteSerialized(cGZPersistSurveyorWriter *self, void *,
                                           cIGZPersistSerializableReferent *object);
    static uint32_t __fastcall WriteFlaggedObject(cGZPersistSurveyorWriter *self, void *,
                                                  cIGZPersistSerializableReferent *object);
    static cIGZOStream *__fastcall GetCurrent(cGZPersistSurveyorWriter *self, void *);
    static void __fastcall Clear(cGZPersistSurveyorWriter *self, void *);
    static uint32_t __fastcall GetObjectIndex(cGZPersistSurveyorWriter *self, void *,
                                              cIGZPersistSerializableReferent *object);
    static nGZSceneGraph::cISGResource *__fastcall GetResource(cGZPersistSurveyorWriter *self, void *, uint32_t index);
    static uint32_t __fastcall GetResourceIndex(cGZPersistSurveyorWriter *self, void *, void *owner);
    static void __fastcall AddObject(cGZPersistSurveyorWriter *self, void *, cIGZPersistSerializableReferent *object);
};
