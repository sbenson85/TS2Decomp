#pragma once
#include <cstddef>
#include <cstdint>

#include "game/owned.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZSerializableStream.h"
#include "rz/cRZString.h"
#include "ts/cITSPersistDBRecord.h"

// cTSPersistDBRecord: the Sims' in-memory package record. A cRZSerializableStream whose buffer starts with a header of
// GetHeaderSize() bytes (the record's name, NUL-terminated) followed by the data, with a resource key, a cached copy of
// the name and an optional child object. RVAs are 1.18.0.187.
//
// Its faces are its bases, in the game's order:
//   +0x00  cRZSerializableStream's three (tables 0xda6b20 with 32 slots, 0xda6ba4, 0xda6c08)
//   +0x38  cITSPersistDBRecord, 0xda6c44 (28 slots)
//   +0x3c  cIGZPersistDBRecord, 0xda6cb8 (19 slots)
// The slots both record interfaces share with the stream ones (reference counting, byte order, reset, SetVoid, the data
// accessors, the key) are one member each here. Each pure slot of the record interfaces that the stream already
// implements is overridden with a call to the stream's member: that is the original's jmp thunks (0x1f0dc0 Release,
// 0x1f0c40 SetByteOrder, 0x1f1010 Reset, 0x1f0fd0 SetVoid).
//
// The record is created by Create (0x1f0900, cTSPersistSystem::CreateRecord) and freed by its last Release.
class cTSPersistDBRecord : public cRZSerializableStream, public cITSPersistDBRecord, public cIGZPersistDBRecord {
public:
    static constexpr uint32_t kVTable = 0xda6b20;
    static constexpr uint32_t kVTableIStream = 0xda6ba4;
    static constexpr uint32_t kVTableSerializable = 0xda6c08;
    static constexpr uint32_t kVTableRecord = 0xda6c44;   // the cITSPersistDBRecord face
    static constexpr uint32_t kVTableGZRecord = 0xda6cb8; // the cIGZPersistDBRecord face
    static constexpr uint32_t kIdTSRecord = 0x3b2271c0;   // cITSPersistDBRecord
    static constexpr uint32_t kIdGZRecord = 0xe56b8f03;   // cIGZPersistDBRecord
    // Ours (vtable pairs, tests/vt_pairs.cpp): the words our constructor stores at +0, +0x10, +0x20, +0x38 and +0x3c.
    static const void *OwnVTable();
    static const void *OwnIStreamVTable();
    static const void *OwnSerializableVTable();
    static const void *OwnRecordVTable();
    static const void *OwnGZRecordVTable();

    // 0x1f0900: a new record in byte order 1, as its cITSPersistDBRecord face (no reference added).
    static cITSPersistDBRecord *Create();

    // 0x1f0690 (ret 4): the stream in byte order `order`, no header, a zero key, no name and no child.
    explicit cTSPersistDBRecord(uint32_t order);
    // Releases the child, then the cached name, then the stream. The deleting destructor (slot 21, 0x1f0740) frees 0x64.
    ~cTSPersistDBRecord() noexcept(false) override;

    // Slot 0, 0x1f0c60 (ret 8): the two record ids give the record faces with a reference added; anything else is the
    // stream's answer.
    bool QueryInterface(uint32_t riid, void **out) override;
    uint32_t AddRef() override;  // slot 1 (0x1f07f0, shared): the stream's
    uint32_t Release() override; // slot 2 (0x1f0dc0, a jmp to the stream's)

    // The stream members the record interfaces declare again: the stream's.
    uint32_t SetVoid(const void *src, uint32_t n) override; // primary slot 17, record slot 18 (0x1f0fd0)
    bool SetByteOrder(uint32_t order) override;            // primary slot 22, record slot 7 (0x1f0c40)
    bool Reset() override;                                 // primary slot 23, record slot 8 (0x1f1010)
    cIGZOStream *GetOStream() override;                    // serializable slot 6, record slot 3 (0x1f0880, shared)
    cIGZIStream *GetIStream() override;                    // serializable slot 7, record slot 4 (0x1f0860)

    // Serializable slot 10 / record slot 9, 0x1f0a10: the data past the header.
    uint8_t *GetData() override;
    // Serializable slot 11 / record slot 10, 0x1f09e0: the bytes past the header.
    uint32_t GetDataSize() override;

    // The primary table's own slots, past the stream's (the key's first three fields).
    virtual void Unused(uint32_t value);        // slot 25 (0x300a0, shared): nothing
    virtual uint32_t GetKeyType();              // slot 26 (0x145520, shared)
    virtual uint32_t GetKeyGroup();             // slot 27 (0x169f60, shared)
    virtual uint32_t GetKeyInstance();          // slot 28 (0x1e0950, shared)
    virtual bool SetKeyType(uint32_t type);     // slot 29 (0x1f0f90, shared): true
    virtual bool SetKeyGroup(uint32_t group);   // slot 30, 0x1f0e50 (ret 4): true
    virtual bool SetKeyInstance(uint32_t inst); // slot 31 (0x1f0e60, shared): true

    // cITSPersistDBRecord.
    cIGZSerializableStream *GetSerializableStream() override; // slot 5, 0x1f08a0: the +0x20 face
    cIGZPersistDBRecord *GetPersistDBRecord() override;       // slot 6, 0x1f0890: the +0x3c face
    uint8_t *GetRawData() override;                           // slot 11 (0x1f0a60): the buffer
    uint32_t GetHeaderSize() override;                        // slot 12 (0x46390, shared)
    void SetHeaderSize(uint32_t size) override;               // slot 13 (0x14a260, shared)
    // Slot 14, 0x1f0fe0 (ret 4): the size becomes header + `size`, with room reserved first when the capacity is short.
    void SetDataSize(uint32_t size) override;
    uint32_t GetDataLength() override;                        // slot 15, 0x1f0c20: size - header
    uint32_t SetDataPosition(uint32_t position) override;     // slot 16, 0x1f0ed0 (ret 4): position = header + it
    uint32_t GetDataPosition() override;                      // slot 17, 0x1f0ab0: position - header
    // Slot 19, 0x1f08b0 (ret 8): appends `count` bytes of `value` after growing the buffer; then !GetError().
    bool Fill(uint8_t value, uint32_t count) override;
    // Slot 20, 0x1f0cd0 (ret 4): reads a NUL-terminated string at the position into *out and moves the position past
    // it and its NUL, then to an even offset. False (error flag set, the position past the size) when the string runs
    // past the data.
    bool GetPaddedCString(cIGZString *out) override;
    // Slot 21, 0x1f0820 (ret 4): room for header + `dataSize` bytes, and that size; false (size unchanged) without room.
    bool Resize(uint32_t dataSize) override;
    // Slot 22, 0x1f0ef0 (ret 4): the cached name becomes a copy of `name`. True. (The header is not written.)
    bool SetName(const cIGZString &name) override;
    // Slot 23, 0x1f0ad0 (ret 4): the cached name, read from the header (at most GetHeaderSize() characters) the first
    // time when the header is not empty, copied into *out. False when there is none (or no buffer).
    bool GetName(cIGZString *out) override;
    const cGZPersistResourceKey &GetKey() const override;       // slot 24 (0x147780, shared); gz record slot 3
    void SetKey(const cGZPersistResourceKey &key) override;     // slot 25 (0x1f0e70, shared); gz record slot 4
    void SetMarker(uint8_t marker) override;                    // slot 26 (0x1f0e90, shared)
    uint8_t GetMarker() override;                               // slot 27 (0x1b7090, shared)

    // cIGZPersistDBRecord.
    uint32_t GetAccessFlags() const override;                   // slot 5 (0x18c4d0, shared): 3, read and write
    bool Close() override;                                      // slot 6, 0x1f07e0: Reset()
    bool Abort() override;                                      // slot 7, 0x1f07e0 (the same function)
    uint32_t ReadBytes(void *buffer, uint32_t size) override;   // slot 8, 0x1f0a50 (ret 8): the stream's GetVoid
    uint32_t WriteBytes(const void *data, uint32_t size) override; // slot 9, 0x1f0e40 (ret 8): the stream's SetVoid
    uint32_t GetSize() override;                                // slot 10, 0x1f0be0: GetDataSize()
    bool SetSize(uint32_t size) override;                       // slot 11 (0x18a7a0, shared): false, nothing changed
    uint32_t GetPosition() override;                            // slot 12, 0x1f0aa0: GetDataPosition()
    bool SeekAbsolute(uint32_t position) override;              // slot 13, 0x1f0df0 (ret 4): SetDataPosition. True
    bool SeekRelative(int32_t offset) override;                 // slot 14, 0x1f0e10 (ret 4): from GetPosition(). True
    // Slot 15, 0x1f0a70 (ret 8): the child's QueryInterface; false (and *out null) without a child, false without out.
    bool QueryChild(uint32_t riid, void **out) override;
    void SetChild(cIGZUnknown *child) override;                 // slot 16 (0x1f0ea0, shared): held counted
    bool TestHighFlags(uint8_t mask) override;                  // slot 17, 0x1f0bf0 (ret 4): all of `mask` set
    void SetHighFlags(uint8_t bits, bool set) override;         // slot 18, 0x1f0fa0 (ret 8): sets or clears `bits`

private:
    uint32_t mHeaderSize = 0;                  // +0x40
    uint8_t mMarker = 0;                       // +0x44 (only its own slots touch it)
    cGZPersistResourceKey mKey{};              // +0x48
    cRZAutoRefCount<cRZString> mName;          // +0x58: the name, cached
    cRZAutoRefCount<cIGZUnknown> mChild;       // +0x5c
    uint8_t mFlags = 0;                        // +0x60

    friend struct cTSPersistDBRecordLayoutCheck;
};

struct cTSPersistDBRecordLayoutCheck {
    static_assert(sizeof(cTSPersistDBRecord) == 0x64, "the size 0x1f0900 allocates and 0x1f0740 frees");
    static_assert(offsetof(cTSPersistDBRecord, mHeaderSize) == 0x40, "header size at +0x40");
    static_assert(offsetof(cTSPersistDBRecord, mMarker) == 0x44, "marker at +0x44");
    static_assert(offsetof(cTSPersistDBRecord, mKey) == 0x48, "key at +0x48");
    static_assert(offsetof(cTSPersistDBRecord, mName) == 0x58, "name at +0x58");
    static_assert(offsetof(cTSPersistDBRecord, mChild) == 0x5c, "child at +0x5c");
    static_assert(offsetof(cTSPersistDBRecord, mFlags) == 0x60, "flags at +0x60");
};

// The hook rows' entry points (__thiscall bodies as __fastcall with the unused edx): each runs our member, qualified,
// on the face it is given (the game's object or ours), so the slots the body calls go through the object's own tables.
// The suffix names the face a thunk row adjusts from: IS +0x10, SS +0x20, TS +0x38, GZ +0x3c.
struct cTSPersistDBRecordAdapters {
    // The primary face.
    static cTSPersistDBRecord *__fastcall DeletingDestructor(cTSPersistDBRecord *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(cTSPersistDBRecord *self, void *, uint32_t riid, void **out);
    static bool __fastcall SetKeyGroup(cTSPersistDBRecord *self, void *, uint32_t group);
    // The +0x10 face.
    static bool __fastcall QueryInterfaceIS(cRZIStream *face, void *, uint32_t riid, void **out);
    static uint32_t __fastcall ReleaseIS(cRZIStream *face, void *);
    static uint32_t __fastcall GetErrorIS(cRZIStream *face, void *);
    static cTSPersistDBRecord *__fastcall DeletingDestructorIS(cRZIStream *face, void *, uint32_t flags);
    static bool __fastcall SetByteOrderIS(cRZIStream *face, void *, uint32_t order);
    static bool __fastcall ResetIS(cRZIStream *face, void *);
    // The +0x20 face.
    static bool __fastcall QueryInterfaceSS(cIGZSerializableStream *face, void *, uint32_t riid, void **out);
    static uint32_t __fastcall ReleaseSS(cIGZSerializableStream *face, void *);
    static cIGZIStream *__fastcall GetIStream(cIGZSerializableStream *face, void *);
    static bool __fastcall SetByteOrderSS(cIGZSerializableStream *face, void *, uint32_t order);
    static bool __fastcall ResetSS(cIGZSerializableStream *face, void *);
    static uint8_t *__fastcall GetData(cIGZSerializableStream *face, void *);
    static uint32_t __fastcall GetDataSize(cIGZSerializableStream *face, void *);
    static uint32_t __fastcall GetErrorSS(cIGZSerializableStream *face, void *);
    // The +0x38 face.
    static bool __fastcall QueryInterfaceTS(cITSPersistDBRecord *face, void *, uint32_t riid, void **out);
    static uint32_t __fastcall AddRefTS(cITSPersistDBRecord *face, void *);
    static uint32_t __fastcall ReleaseTS(cITSPersistDBRecord *face, void *);
    static cIGZOStream *__fastcall GetOStreamTS(cITSPersistDBRecord *face, void *);
    static cIGZIStream *__fastcall GetIStreamTS(cITSPersistDBRecord *face, void *);
    static cIGZSerializableStream *__fastcall GetSerializableStream(cITSPersistDBRecord *face, void *);
    static cIGZPersistDBRecord *__fastcall GetPersistDBRecord(cITSPersistDBRecord *face, void *);
    static bool __fastcall SetByteOrderTS(cITSPersistDBRecord *face, void *, uint32_t order);
    static bool __fastcall ResetTS(cITSPersistDBRecord *face, void *);
    static uint8_t *__fastcall GetDataTS(cITSPersistDBRecord *face, void *);
    static uint32_t __fastcall GetDataSizeTS(cITSPersistDBRecord *face, void *);
    static uint8_t *__fastcall GetRawData(cITSPersistDBRecord *face, void *);
    static void __fastcall SetDataSize(cITSPersistDBRecord *face, void *, uint32_t size);
    static uint32_t __fastcall GetDataLength(cITSPersistDBRecord *face, void *);
    static uint32_t __fastcall SetDataPosition(cITSPersistDBRecord *face, void *, uint32_t position);
    static uint32_t __fastcall GetDataPosition(cITSPersistDBRecord *face, void *);
    static uint32_t __fastcall SetVoidTS(cITSPersistDBRecord *face, void *, const void *src, uint32_t n);
    static bool __fastcall Fill(cITSPersistDBRecord *face, void *, uint8_t value, uint32_t count);
    static bool __fastcall GetPaddedCString(cITSPersistDBRecord *face, void *, cIGZString *out);
    static bool __fastcall Resize(cITSPersistDBRecord *face, void *, uint32_t dataSize);
    static bool __fastcall SetName(cITSPersistDBRecord *face, void *, const cIGZString &name);
    static bool __fastcall GetName(cITSPersistDBRecord *face, void *, cIGZString *out);
    // The +0x3c face.
    static bool __fastcall QueryInterfaceGZ(cIGZPersistDBRecord *face, void *, uint32_t riid, void **out);
    static uint32_t __fastcall AddRefGZ(cIGZPersistDBRecord *face, void *);
    static uint32_t __fastcall ReleaseGZ(cIGZPersistDBRecord *face, void *);
    static const cGZPersistResourceKey &__fastcall GetKeyGZ(cIGZPersistDBRecord *face, void *);
    static void __fastcall SetKeyGZ(cIGZPersistDBRecord *face, void *, const cGZPersistResourceKey &key);
    static bool __fastcall Close(cIGZPersistDBRecord *face, void *);
    static uint32_t __fastcall ReadBytes(cIGZPersistDBRecord *face, void *, void *buffer, uint32_t size);
    static uint32_t __fastcall WriteBytes(cIGZPersistDBRecord *face, void *, const void *data, uint32_t size);
    static uint32_t __fastcall GetSize(cIGZPersistDBRecord *face, void *);
    static uint32_t __fastcall GetPosition(cIGZPersistDBRecord *face, void *);
    static bool __fastcall SeekAbsolute(cIGZPersistDBRecord *face, void *, uint32_t position);
    static bool __fastcall SeekRelative(cIGZPersistDBRecord *face, void *, int32_t offset);
    static bool __fastcall QueryChild(cIGZPersistDBRecord *face, void *, uint32_t riid, void **out);
    static bool __fastcall TestHighFlags(cIGZPersistDBRecord *face, void *, uint8_t mask);
    static void __fastcall SetHighFlags(cIGZPersistDBRecord *face, void *, uint8_t bits, bool set);
};

// Our tables and the constructor under a C name (cTSPersistDBRecord.cpp, /alternatename).
extern "C" const OwnedVTable ts2_cTSPersistDBRecord_vftable;              // ??_7...@@6BcRZOStream@@@
extern "C" const OwnedVTable ts2_cTSPersistDBRecord_istream_vftable;      // ??_7...@@6BcRZIStream@@@
extern "C" const OwnedVTable ts2_cTSPersistDBRecord_serializable_vftable; // ??_7...@@6BcIGZSerializableStream@@@
extern "C" const OwnedVTable ts2_cTSPersistDBRecord_record_vftable;       // ??_7...@@6BcITSPersistDBRecord@@@
extern "C" const OwnedVTable ts2_cTSPersistDBRecord_gzrecord_vftable;     // ??_7...@@6BcIGZPersistDBRecord@@@
extern "C" const uint8_t cTSPersistDBRecord_Constructor;                  // ??0cTSPersistDBRecord@@QAE@I@Z
inline const void *cTSPersistDBRecord::OwnVTable() { return &ts2_cTSPersistDBRecord_vftable; }
inline const void *cTSPersistDBRecord::OwnIStreamVTable() { return &ts2_cTSPersistDBRecord_istream_vftable; }
inline const void *cTSPersistDBRecord::OwnSerializableVTable() { return &ts2_cTSPersistDBRecord_serializable_vftable; }
inline const void *cTSPersistDBRecord::OwnRecordVTable() { return &ts2_cTSPersistDBRecord_record_vftable; }
inline const void *cTSPersistDBRecord::OwnGZRecordVTable() { return &ts2_cTSPersistDBRecord_gzrecord_vftable; }
