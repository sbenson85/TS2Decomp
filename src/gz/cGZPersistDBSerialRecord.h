#pragma once
#include "game/owned.h"
#include "gz/cGZPersistDBRecord.h"
#include "gz/cIGZPersistDBSerialRecord.h"
#include "rz/cRZIStream.h"
#include "rz/cRZOStream.h"

#include <cstddef>
#include <cstdint>

class cIGZString;
class cRZVariant;
struct cGZPersistResourceKey;

// cGZPersistDBSerialRecord: a record read from or written to a database package file as typed fields. Faces in the
// game's order: cIGZPersistDBSerialRecord at +0 (table 0xda6098), cGZPersistDBRecord at +4 (0xda6194), cRZOStream at
// +0x20 (0xda61ec) and cRZIStream at +0x30 (0xda6250); the reference count is the record's (+8). RVAs are 1.18.0.187.
//
// The typed field getters read through the raw read GetFieldVoid (slot 27), which subclasses supply, and byte-reverse
// multi-byte integers in place after the read unless mSkipByteSwap (+0x40) is nonzero, whether or not the read
// succeeded. Floats are never reversed. The setters write through the raw write SetFieldVoid (slot 51) and reverse
// integers the same way. The streams' raw read and write (their slot 17) are the record's raw read and write.
//
// Object: 0x44 bytes (base constructor 0x99b7c0, deleting destructor 0x1da060 frees 0x44). Subclasses: the packed file's
// read and write records (cGZDBReadRecord.h, cGZDBWriteRecordPackedFile.h), the speculative loader's cPreloadedRecord,
// the persist system's cRAMShadowRecord and the segment's SDF record.
//
// Build: every function of this class is /O2 ("speed"). The original translation unit has no C++ EH, so GetFieldString
// (std::u16string local), GetFieldVariant (new cRZVariant, a cRZString local), SetFieldVariant (a cRZString local) and
// SetRZCharStr carry no EH frame; ours do. The four are difftest work, not byte matches.
//
// Field codes. The variant getter and setter store a uint32 code before the value. Codes are NOT cRZVariant's type tags:
// SetFieldVariant maps tag & 0x7fff through the table at kVariantTypeToFieldCodeRva (u32[20], tags 0..0x13; a larger tag
// reads past it) and ORs 0x8000 back for array tags.
namespace SerialRecordField {
constexpr uint32_t kEmpty = 0;
constexpr uint32_t kUint8 = 1, kUint16 = 2, kUint32 = 3, kUint64 = 4;
constexpr uint32_t kSint8 = 5, kSint16 = 6, kSint32 = 7, kSint64 = 8;
constexpr uint32_t kFloat32 = 9, kFloat64 = 0xa, kBool = 0xb, kRZChar = 0xc;
constexpr uint32_t kUnknown = 0xd, kTag11 = 0xe, kTag12 = 0xf; // tags 0x10..0x12 (unknown, ...): Set writes, then fails
constexpr uint32_t kRZUnicodeChar = 0x10, kChar = 0x11;        // Set only: GetFieldVariant has no scalar case for these
constexpr uint32_t kVoidPtr = 0x12, kTag13 = 0x13;             // Set writes the code, then fails
constexpr uint32_t kArray = 0x8000;                            // | element code; 0x8000 alone: a void (byte) buffer
constexpr uint32_t kVariantTypeToFieldCodeRva = 0xe5e788;      // {0,0xb,1,5,2,6,3,7,4,8,9,0xa,0x11,0x10,0xc,0x12,0xd,0xe,0xf,0x13}
constexpr uint32_t kMaxCountedStringUnits = 200000;            // GetFieldString: a larger length returns false
constexpr uint32_t kStringStackBytes = 0x400;                  // GetFieldString: up to this many bytes on the stack, else new[]
constexpr uint32_t kArrayStackElements = 0x80;                 // GetFieldVariant: up to this many elements on the stack
} // namespace SerialRecordField

// The variant-tag to field-code table as an owned static (owned.h): u32[20] at kVariantTypeToFieldCodeRva.
TS2_OWNED_STATIC(const uint32_t, e5e788)[20];
// The table by name: field code for each variant type tag (0..0x13), before the 0x8000 array bit.
inline const uint32_t (&VariantTypeToFieldCode())[20] { return ts2_rva_e5e788; }

class cGZPersistDBSerialRecord : public cIGZPersistDBSerialRecord,
                                 public cGZPersistDBRecord,
                                 public cRZOStream,
                                 public cRZIStream {
public:
    static constexpr uint32_t kVTable = 0xda6098;
    static constexpr uint32_t kRecordVTable = 0xda6194;  // +4 (cGZPersistDBRecord face)
    static constexpr uint32_t kOStreamVTable = 0xda61ec; // +0x20
    static constexpr uint32_t kIStreamVTable = 0xda6250; // +0x30
    // Ours, one per face (vtable pairs, tests/vt_pairs.cpp).
    static const void *OwnVTable();
    static const void *OwnRecordVTable();
    static const void *OwnOStreamVTable();
    static const void *OwnIStreamVTable();

    // Interface ids the original accepts (no subtraction: compared directly).
    static constexpr uint32_t kIdFirst = 1;            // cIGZUnknown: the record face (+4)
    static constexpr uint32_t kIdRecord = 0xe56b8f03;  // cIGZPersistDBRecord: +4
    static constexpr uint32_t kIdSerial = 0xc56b8f08;  // cIGZPersistDBSerialRecord: +0
    static constexpr uint32_t kIdOStream = 0xc51b11cb; // cIGZOStream: +0x20
    static constexpr uint32_t kIdIStream = 0x051b11bd; // cIGZIStream: +0x30

    // 0x99b7c0 (ret 0xc): no references or flags, `key`, `child` held with a reference added, both streams in the
    // order `skipByteSwap` gives (each gets the whole dword) and +0x40 its low byte (so 0x100 means "swap").
    cGZPersistDBSerialRecord(const cGZPersistResourceKey *key, cIGZUnknown *child, uint32_t skipByteSwap);
    // 0x99b840 (ret 8): same as above with a zeroed resource key.
    cGZPersistDBSerialRecord(cIGZUnknown *child, uint32_t skipByteSwap);
    // 0x1da060 (the deleting destructor, reached through the +4 slot 19 thunk 0x1da02b and the streams' slot 21 thunks
    // 0x1da033 / 0x1da03b): the streams' and the record's destructors; frees 0x44.
    ~cGZPersistDBSerialRecord() noexcept(false) override;

    // cIGZUnknown, for all four faces.
    bool QueryInterface(uint32_t riid, void **ppvObj) override; // slot 0, 0x99cfa0
    uint32_t AddRef() override;                                 // slot 1, 0x97b790: the record's count
    uint32_t Release() override;                                // slot 2, 0x99d0a0: deletes at a count <= 1

    cIGZPersistDBRecord *AsPersistDBRecord() override; // slot 3 (0x1c04e0, shared): the +4 face
    // The record face's raw read and write (+4 slots 8, 9): each subclass's table enters them through a thunk to its
    // own GetFieldVoid / SetFieldVoid (slots 27, 51); the result is that bool.
    uint32_t ReadBytes(void *buffer, uint32_t size) override;
    uint32_t WriteBytes(const void *data, uint32_t size) override;

    // The field getters. Each Sint form is its Uint form's body (the same slot entry).
    bool GetFieldUint8Array(uint8_t *dst, uint32_t count) override;   // slots 4, 6; 0x99beb0 (no swap)
    bool GetFieldUint8(uint8_t *dst) override;                        // slots 5, 7; 0x99bea0 (no swap)
    bool GetFieldSint8Array(int8_t *dst, uint32_t count) override;
    bool GetFieldSint8(int8_t *dst) override;
    bool GetFieldUint16Array(uint16_t *dst, uint32_t count) override; // slots 8, 10; 0x99bcc0
    bool GetFieldUint16(uint16_t *dst) override;                      // slots 9, 11; 0x99bc80
    bool GetFieldSint16Array(int16_t *dst, uint32_t count) override;
    bool GetFieldSint16(int16_t *dst) override;
    bool GetFieldUint32Array(uint32_t *dst, uint32_t count) override; // slots 12, 14; 0x99bd60
    bool GetFieldUint32(uint32_t *dst) override;                      // slots 13, 15; 0x99bd20
    bool GetFieldSint32Array(int32_t *dst, uint32_t count) override;
    bool GetFieldSint32(int32_t *dst) override;
    bool GetFieldUint64Array(uint64_t *dst, uint32_t count) override; // slots 16, 18; 0x99be20
    bool GetFieldUint64(uint64_t *dst) override;                      // slots 17, 19; 0x99bdc0
    bool GetFieldSint64Array(int64_t *dst, uint32_t count) override;
    bool GetFieldSint64(int64_t *dst) override;
    bool GetFieldFloat32Array(float *dst, uint32_t count) override;   // slot 20; 0x99bbc0 (no swap)
    bool GetFieldFloat32(float *dst) override;                        // slot 21; 0x99bbb0 (no swap)
    bool GetFieldFloat64Array(double *dst, uint32_t count) override;  // slot 22; 0x99bbf0 (no swap)
    bool GetFieldFloat64(double *dst) override;                       // slot 23; 0x99bbe0 (no swap)
    // Slot 24, 0x99bec0: a string in one of three encodings (see the body).
    bool GetFieldString(cIGZString *dst) override;
    bool GetFieldResKey(cGZPersistResourceKey *dst) override; // slot 25, 0x99bc10: type, group, instance
    // Slot 26, 0x99c280: a field code, then a new cRZVariant filled from the value that follows; *out only on success.
    bool GetFieldVariant(cRZVariant **out) override;
    bool GetFieldVoid(void *dst, uint32_t size) override = 0; // slot 27: the raw read

    // The field setters. Sint forms as for the getters, except the Sint16 and Sint64 singles (their own bodies).
    bool SetFieldUint8Array(const uint8_t *src, uint32_t count) override;   // slots 28, 30; 0x99d560 (no swap)
    bool SetFieldUint8(uint8_t value) override;                             // slots 29, 31; 0x99d540 (no swap)
    bool SetFieldSint8Array(const int8_t *src, uint32_t count) override;
    bool SetFieldSint8(int8_t value) override;
    bool SetFieldUint16Array(const uint16_t *src, uint32_t count) override; // slots 32, 34; 0x99d1d0
    bool SetFieldUint16(uint16_t value) override;                           // slot 33; 0x99d5c0
    bool SetFieldSint16Array(const int16_t *src, uint32_t count) override;
    bool SetFieldSint16(int16_t value) override;                            // slot 35; 0x99d190 (the Uint16 single's code)
    bool SetFieldUint32Array(const uint32_t *src, uint32_t count) override; // slots 36, 38; 0x99d2f0
    bool SetFieldUint32(uint32_t value) override;                           // slots 37, 39; 0x99d2b0
    bool SetFieldSint32Array(const int32_t *src, uint32_t count) override;
    bool SetFieldSint32(int32_t value) override;
    bool SetFieldUint64Array(const uint64_t *src, uint32_t count) override; // slots 40, 42; 0x99d3d0
    bool SetFieldUint64(uint64_t value) override;                           // slot 41; 0x99d600
    bool SetFieldSint64Array(const int64_t *src, uint32_t count) override;
    bool SetFieldSint64(int64_t value) override;                            // slot 43; 0x99d4d0 (the Uint64 single's bytes)
    bool SetFieldFloat32Array(const float *src, uint32_t count) override;   // slot 44; 0x99d0e0 (no swap)
    bool SetFieldFloat32(float value) override;                             // slot 45; 0x99d0c0 (no swap)
    bool SetFieldFloat64Array(const double *src, uint32_t count) override;  // slot 46; 0x99d120 (no swap)
    bool SetFieldFloat64(double value) override;                            // slot 47; 0x99d100 (no swap)
    // Slot 48, 0x99d570: the length (SetFieldUint32), then the characters through the raw write, not swapped.
    bool SetFieldString(const cIGZString *value) override;
    bool SetFieldResKey(const cGZPersistResourceKey *key) override; // slot 49, 0x99d140: type, group, instance
    // Slot 50, 0x99d660: the field code from the tag table, then the value.
    bool SetFieldVariant(const cRZVariant *value) override;
    bool SetFieldVoid(const void *src, uint32_t size) override = 0; // slot 51: the raw write

    // Slots 52-54 (and the record's 10-12) are the subclasses'. Seeking (slots 55, 56 and the record's 13, 14; the
    // folded 0x18a7a0) fails here.
    uint32_t GetSize() override = 0;
    bool SetSize(uint32_t size) override = 0;
    uint32_t GetPosition() override = 0;
    bool SeekAbsolute(uint32_t position) override;
    bool SeekRelative(int32_t offset) override;

    bool GetFieldBlob(void *dst, uint32_t size, uint32_t count) override;       // slot 57, 0x99cd60: size * count bytes
    bool SetFieldBlob(const void *src, uint32_t size, uint32_t count) override; // slot 58, 0x99dd40
    // Slots 59 and 61 do their string call (ignoring its result) and return the stream face; slot 60 only returns it.
    cIGZOStream *SetFieldStringThenOStream(const cIGZString *value) override; // slot 59, 0x99b930
    cIGZOStream *GetOStream(uint32_t unused) override;                        // slot 60, 0x99b950
    cIGZIStream *GetFieldStringThenIStream(cIGZString *dst) override;         // slot 61, 0x99b910

    // The output stream face (+0x20).
    uint32_t Flush() override;                                 // slot 3 (0x140fe0, shared): nothing to do
    uint8_t SetRZCharStr(const char *text) override;           // slot 14, 0x99dda0: as a cRZString, SetFieldString
    uint32_t SetGZStr(const cIGZString *text) override;        // slot 15, 0x99dd60: SetFieldString
    uint32_t SetVoid(const void *data, uint32_t size) override; // slot 17, 0x99de60: SetFieldVoid
    // Slot 18 of both streams (0x147480, shared; the input face's thunk 0x1dff06): no error.
    uint32_t GetError() override;

    // The input stream face (+0x30).
    uint32_t Skip(uint32_t count) override;                    // slot 3, 0x99dea0: SeekRelative
    uint8_t GetRZCharStr(char *buffer, uint32_t size) override; // slot 14 (0x1474b0, shared): 0, nothing read
    uint8_t GetGZStr(cIGZString *text) override;               // slot 15, 0x99cd80: GetFieldString
    uint32_t GetVoid(void *data, uint32_t size) override;      // slot 17, 0x99cee0: GetFieldVoid

protected:
    // +0x40: nonzero takes values as stored; zero byte-reverses them. Hides the input stream's flag of the same name,
    // which holds the same value.
    uint8_t mSkipByteSwap;

private:
    static void ReverseElements(void *data, uint32_t count, uint32_t width);
    bool WriteSwapped(const void *src, uint32_t count, uint32_t width);

    friend struct cGZPersistDBSerialRecordLayoutCheck;
};

struct cGZPersistDBSerialRecordLayoutCheck {
    static_assert(offsetof(cGZPersistDBSerialRecord, mSkipByteSwap) == 0x40, "byte-order flag at +0x40");
    static_assert(sizeof(cGZPersistDBSerialRecord) == 0x44, "the size 0x1da060 frees");
};

// Link-time names for the compiler's four tables (OwnedVTable, game/owned.h, aliased by /alternatename): the hook
// rows that install our tables, tests/vt_pairs.cpp, the lifetime test and standalone/owned_statics.cpp reference
// them, as for every owned class. They are names only; no object stores a table word by hand.
extern "C" const OwnedVTable ts2_cGZPersistDBSerialRecord_vftable;
extern "C" const OwnedVTable ts2_cGZPersistDBSerialRecord_record_vftable;
extern "C" const OwnedVTable ts2_cGZPersistDBSerialRecord_ostream_vftable;
extern "C" const OwnedVTable ts2_cGZPersistDBSerialRecord_istream_vftable;
extern "C" const uint8_t cGZPersistDBSerialRecord_Constructor;      // for the 0x99b7c0 row
extern "C" const uint8_t cGZPersistDBSerialRecord_ConstructorNoKey; // for the 0x99b840 row
inline const void *cGZPersistDBSerialRecord::OwnVTable() { return &ts2_cGZPersistDBSerialRecord_vftable; }
inline const void *cGZPersistDBSerialRecord::OwnRecordVTable() { return &ts2_cGZPersistDBSerialRecord_record_vftable; }
inline const void *cGZPersistDBSerialRecord::OwnOStreamVTable() { return &ts2_cGZPersistDBSerialRecord_ostream_vftable; }
inline const void *cGZPersistDBSerialRecord::OwnIStreamVTable() { return &ts2_cGZPersistDBSerialRecord_istream_vftable; }

// The hook rows' entry points (__thiscall bodies as __fastcall with the unused edx): each runs our member, qualified, on
// the object it is given (the game's or ours), so the slots the body calls go through the object's own tables. The face
// adapters take the face the game's thunk is entered with.
struct cGZPersistDBSerialRecordAdapters {
    using Self = cGZPersistDBSerialRecord;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppvObj);
    static uint32_t __fastcall AddRef(Self *self, void *);
    static uint32_t __fastcall Release(Self *self, void *);
    static bool __fastcall GetFieldUint8Array(Self *self, void *, uint8_t *dst, uint32_t count);
    static bool __fastcall GetFieldUint8(Self *self, void *, uint8_t *dst);
    static bool __fastcall GetFieldUint16Array(Self *self, void *, uint16_t *dst, uint32_t count);
    static bool __fastcall GetFieldUint16(Self *self, void *, uint16_t *dst);
    static bool __fastcall GetFieldUint32Array(Self *self, void *, uint32_t *dst, uint32_t count);
    static bool __fastcall GetFieldUint32(Self *self, void *, uint32_t *dst);
    static bool __fastcall GetFieldUint64Array(Self *self, void *, uint64_t *dst, uint32_t count);
    static bool __fastcall GetFieldUint64(Self *self, void *, uint64_t *dst);
    static bool __fastcall GetFieldFloat32Array(Self *self, void *, float *dst, uint32_t count);
    static bool __fastcall GetFieldFloat32(Self *self, void *, float *dst);
    static bool __fastcall GetFieldFloat64Array(Self *self, void *, double *dst, uint32_t count);
    static bool __fastcall GetFieldFloat64(Self *self, void *, double *dst);
    static bool __fastcall GetFieldString(Self *self, void *, cIGZString *dst);
    static bool __fastcall GetFieldResKey(Self *self, void *, cGZPersistResourceKey *dst);
    static bool __fastcall GetFieldVariant(Self *self, void *, cRZVariant **out);
    static bool __fastcall SetFieldUint8Array(Self *self, void *, const uint8_t *src, uint32_t count);
    static bool __fastcall SetFieldUint8(Self *self, void *, uint8_t value);
    static bool __fastcall SetFieldUint16Array(Self *self, void *, const uint16_t *src, uint32_t count);
    static bool __fastcall SetFieldUint16(Self *self, void *, uint16_t value);
    static bool __fastcall SetFieldSint16(Self *self, void *, int16_t value);
    static bool __fastcall SetFieldUint32Array(Self *self, void *, const uint32_t *src, uint32_t count);
    static bool __fastcall SetFieldUint32(Self *self, void *, uint32_t value);
    static bool __fastcall SetFieldUint64Array(Self *self, void *, const uint64_t *src, uint32_t count);
    static bool __fastcall SetFieldUint64(Self *self, void *, uint64_t value);
    static bool __fastcall SetFieldSint64(Self *self, void *, int64_t value);
    static bool __fastcall SetFieldFloat32Array(Self *self, void *, const float *src, uint32_t count);
    static bool __fastcall SetFieldFloat32(Self *self, void *, float value);
    static bool __fastcall SetFieldFloat64Array(Self *self, void *, const double *src, uint32_t count);
    static bool __fastcall SetFieldFloat64(Self *self, void *, double value);
    static bool __fastcall SetFieldString(Self *self, void *, const cIGZString *value);
    static bool __fastcall SetFieldResKey(Self *self, void *, const cGZPersistResourceKey *key);
    static bool __fastcall SetFieldVariant(Self *self, void *, const cRZVariant *value);
    static bool __fastcall GetFieldBlob(Self *self, void *, void *dst, uint32_t size, uint32_t count);
    static bool __fastcall SetFieldBlob(Self *self, void *, const void *src, uint32_t size, uint32_t count);
    static cIGZOStream *__fastcall SetFieldStringThenOStream(Self *self, void *, const cIGZString *value);
    static cIGZOStream *__fastcall GetOStream(Self *self, void *, uint32_t unused);
    static cIGZIStream *__fastcall GetFieldStringThenIStream(Self *self, void *, cIGZString *dst);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);

    // The +4 face's thunks.
    static bool __fastcall QueryInterfaceRecord(cGZPersistDBRecord *face, void *, uint32_t riid, void **ppvObj);
    static uint32_t __fastcall AddRefRecord(cGZPersistDBRecord *face, void *);
    static uint32_t __fastcall ReleaseRecord(cGZPersistDBRecord *face, void *);
    // The output stream face (+0x20). SetVoid and SetGZStr are the record's slot entered directly (the game's tail
    // jumps), so their result is the record slot's bool.
    static bool __fastcall QueryInterfaceOStream(cRZOStream *face, void *, uint32_t riid, void **ppvObj);
    static uint32_t __fastcall AddRefOStream(cRZOStream *face, void *);
    static uint32_t __fastcall ReleaseOStream(cRZOStream *face, void *);
    static uint8_t __fastcall SetRZCharStr(cRZOStream *face, void *, const char *text);
    static bool __fastcall SetGZStr(cRZOStream *face, void *, const cIGZString *text);
    static bool __fastcall SetVoid(cRZOStream *face, void *, const void *data, uint32_t size);
    // The input stream face (+0x30).
    static bool __fastcall QueryInterfaceIStream(cRZIStream *face, void *, uint32_t riid, void **ppvObj);
    static uint32_t __fastcall AddRefIStream(cRZIStream *face, void *);
    static uint32_t __fastcall ReleaseIStream(cRZIStream *face, void *);
    static bool __fastcall Skip(cRZIStream *face, void *, uint32_t count);
    static bool __fastcall GetGZStr(cRZIStream *face, void *, cIGZString *text);
    static bool __fastcall GetVoid(cRZIStream *face, void *, void *data, uint32_t size);
    // 0x1dff06: the original's shared target is `xor al, al; ret` (the upper bits of eax as they were); ours returns 0 in
    // all of eax. Callers read al only.
    static uint8_t __fastcall GetErrorIStream(cRZIStream *face, void *);
};
