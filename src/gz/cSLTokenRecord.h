#pragma once
#include "game/owned.h"
#include "gz/cIGZPersistTokenRecord.h"

#include <cstddef>
#include <cstdint>
#include <map>

class cSLTokenFieldBase;
class cSLTokenSerialRecordIO;

// cSLTokenRecord (vtable 0xe6061c, 0x1c bytes): the token record. It keeps its tokens as fields by id; a record opened
// for reading loads them all, one opened for writing stores them when it is closed or destroyed. Made by
// cSLTokenResourceFactory around each resource it reads or writes. RVAs are 1.18.0.187.
class cSLTokenRecord : public cIGZPersistTokenRecord {
public:
    static constexpr uint32_t kVTable = 0xe6061c;
    static const void *OwnVTable();

    // The serial record starts with one of these.
    static constexpr uint32_t kTextTypeId = 0x31544b54;   // "TKT1"
    static constexpr uint32_t kBinaryTypeId = 0x31424b54; // "TKB1"

    cSLTokenRecord() = default; // 0x9b9b00
    cSLTokenRecord(const cSLTokenRecord &) = delete;
    cSLTokenRecord &operator=(const cSLTokenRecord &) = delete;

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x9baef0
    uint32_t AddRef() override { return ++mRefCount; }       // slot 1, folded 0x148fb0
    uint32_t Release() override;                             // slot 2, 0x9bbac0

    bool OpenForRead(cIGZPersistDBSerialRecord *record) override;                    // slot 3, 0x9bac90
    bool OpenForReadAs(cIGZPersistDBSerialRecord *record, uint32_t typeId) override; // slot 4, 0x9bad70
    bool OpenForTextWrite(cIGZPersistDBSerialRecord *record) override;               // slot 5, 0x9bae50
    bool OpenForBinaryWrite(cIGZPersistDBSerialRecord *record) override;             // slot 6, 0x9bae20
    bool GetKey(cGZPersistResourceKey &key) override;                                // slot 7, 0x9baa50
    uint32_t GetTypeId() override { return mOpen ? mTypeId : 0; }                    // slot 8, 0x9ba790
    bool IsText() override { return mText; }                                         // slot 9, folded 0x4576f0
    bool HasToken(const cGZPersistTokenDef &def) override;                           // slot 10, 0x9bae80
    bool SetTokenName(const cGZPersistTokenDef &def, const cIGZString *name) override; // slot 11, 0x9bc010

    bool GetUint8(const cGZPersistTokenDef &def, uint8_t *out, uint32_t index) override;   // slot 12, 0x9ba990
    bool GetSint8(const cGZPersistTokenDef &def, int8_t *out, uint32_t index) override;    // slot 13, 0x9ba990
    bool GetUint16(const cGZPersistTokenDef &def, uint16_t *out, uint32_t index) override; // slot 14, 0x9ba8d0
    bool GetSint16(const cGZPersistTokenDef &def, int16_t *out, uint32_t index) override;  // slot 15, 0x9ba8d0
    bool GetUint32(const cGZPersistTokenDef &def, uint32_t *out, uint32_t index) override; // slot 16, 0x9baa10
    bool GetSint32(const cGZPersistTokenDef &def, int32_t *out, uint32_t index) override;  // slot 17, 0x9ba910
    bool GetUint64(const cGZPersistTokenDef &def, uint64_t *out, uint32_t index) override; // slot 18, 0x9ba950
    bool GetSint64(const cGZPersistTokenDef &def, int64_t *out, uint32_t index) override;  // slot 19, 0x9ba950
    bool GetFloat32(const cGZPersistTokenDef &def, float *out, uint32_t index) override;   // slot 20, 0x9ba810
    bool GetFloat64(const cGZPersistTokenDef &def, double *out, uint32_t index) override;  // slot 21, 0x9ba850
    bool GetString(const cGZPersistTokenDef &def, cIGZString *out, uint32_t index) override; // slot 22, 0x9ba9d0
    bool GetResKey(const cGZPersistTokenDef &def, cGZPersistResourceKey *out, uint32_t index) override; // slot 23, 0x9ba890

    bool SetUint8(const cGZPersistTokenDef &def, const uint8_t *value, uint32_t index) override;   // slot 24, 0x9bbf20
    bool SetSint8(const cGZPersistTokenDef &def, const int8_t *value, uint32_t index) override;    // slot 25, 0x9bbf20
    bool SetUint16(const cGZPersistTokenDef &def, const uint16_t *value, uint32_t index) override; // slot 26, 0x9bbe30
    bool SetSint16(const cGZPersistTokenDef &def, const int16_t *value, uint32_t index) override;  // slot 27, 0x9bbe30
    bool SetUint32(const cGZPersistTokenDef &def, const uint32_t *value, uint32_t index) override; // slot 28, 0x9bbfc0
    bool SetSint32(const cGZPersistTokenDef &def, const int32_t *value, uint32_t index) override;  // slot 29, 0x9bbe80
    bool SetUint64(const cGZPersistTokenDef &def, const uint64_t *value, uint32_t index) override; // slot 30, 0x9bbed0
    bool SetSint64(const cGZPersistTokenDef &def, const int64_t *value, uint32_t index) override;  // slot 31, 0x9bbed0
    bool SetFloat32(const cGZPersistTokenDef &def, const float *value, uint32_t index) override;   // slot 32, 0x9bbd40
    bool SetFloat64(const cGZPersistTokenDef &def, const double *value, uint32_t index) override;  // slot 33, 0x9bbd90
    bool SetString(const cGZPersistTokenDef &def, const cIGZString *value, uint32_t index) override; // slot 34, 0x9bbf70
    bool SetResKey(const cGZPersistTokenDef &def, const cGZPersistResourceKey *value, uint32_t index) override; // slot 35, 0x9bbde0

    virtual ~cSLTokenRecord(); // slot 36, 0x9b9f40

    uint32_t mRefCount = 0;                        // +4
    cIGZPersistDBSerialRecord *mpRecord = nullptr; // +8, a reference of ours while open
    uint32_t mTypeId = 0;                          // +0xc
    bool mOpen = false;                            // +0x10
    bool mText = false;                            // +0x11
    bool mWriting = false;                         // +0x12
    std::map<uint32_t, cSLTokenFieldBase *> mFields; // +0x14, owned, by token id

private:
    friend struct cSLTokenRecordAdapters;

    void Attach(cIGZPersistDBSerialRecord *record, bool writing);
    bool OpenForWrite(cIGZPersistDBSerialRecord *record, bool text);
    bool Load();                               // the tokens, as mTypeId says
    bool ReadAll(cSLTokenSerialRecordIO *io);  // 0x9bba60
    bool WriteAll(cSLTokenSerialRecordIO *io); // 0x9bd0e0
    void Close();                              // 0x9bc0a0: stores the tokens of a record being written, then drops all

    // 0x9ba7a0: the field with this id; null and false when its type or count is another one.
    bool FindField(const cGZPersistTokenDef &def, cSLTokenFieldBase *&field);
    // 0x9b9fd0: adds a field, in place of one with the same id; false when that has the same definition.
    bool CreateField(const cGZPersistTokenDef &def, cSLTokenFieldBase *&field);

    template <class T> bool GetValue(const cGZPersistTokenDef &def, T *out, uint32_t index);
    template <class T> bool SetValue(const cGZPersistTokenDef &def, const T *value, uint32_t index);
};
static_assert(sizeof(cSLTokenRecord) == 0x1c && offsetof(cSLTokenRecord, mOpen) == 0x10 &&
                  offsetof(cSLTokenRecord, mFields) == 0x14,
              "cSLTokenRecord layout");

extern "C" const OwnedVTable ts2_cSLTokenRecord_vftable;
inline const void *cSLTokenRecord::OwnVTable() { return &ts2_cSLTokenRecord_vftable; }

// RVA hook entry points (src/hook/tables/cSLToken.cpp).
struct cSLTokenRecordAdapters {
    using Self = cSLTokenRecord;
    using Def = cGZPersistTokenDef;

    static Self *__fastcall Construct(Self *self);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **out);
    static uint32_t __fastcall Release(Self *self);
    static bool __fastcall OpenForRead(Self *self, void *, cIGZPersistDBSerialRecord *record);
    static bool __fastcall OpenForReadAs(Self *self, void *, cIGZPersistDBSerialRecord *record, uint32_t typeId);
    static bool __fastcall OpenForTextWrite(Self *self, void *, cIGZPersistDBSerialRecord *record);
    static bool __fastcall OpenForBinaryWrite(Self *self, void *, cIGZPersistDBSerialRecord *record);
    static bool __fastcall GetKey(Self *self, void *, cGZPersistResourceKey &key);
    static uint32_t __fastcall GetTypeId(Self *self);
    static bool __fastcall HasToken(Self *self, void *, const Def &def);
    static bool __fastcall SetTokenName(Self *self, void *, const Def &def, const cIGZString *name);

    // Each serves the signed and the unsigned slot where the original has one body for both.
    static bool __fastcall GetUint8(Self *self, void *, const Def &def, uint8_t *out, uint32_t index);
    static bool __fastcall GetUint16(Self *self, void *, const Def &def, uint16_t *out, uint32_t index);
    static bool __fastcall GetUint32(Self *self, void *, const Def &def, uint32_t *out, uint32_t index);
    static bool __fastcall GetSint32(Self *self, void *, const Def &def, int32_t *out, uint32_t index);
    static bool __fastcall GetSint64(Self *self, void *, const Def &def, int64_t *out, uint32_t index);
    static bool __fastcall GetFloat32(Self *self, void *, const Def &def, float *out, uint32_t index);
    static bool __fastcall GetFloat64(Self *self, void *, const Def &def, double *out, uint32_t index);
    static bool __fastcall GetString(Self *self, void *, const Def &def, cIGZString *out, uint32_t index);
    static bool __fastcall GetResKey(Self *self, void *, const Def &def, cGZPersistResourceKey *out, uint32_t index);
    static bool __fastcall SetUint8(Self *self, void *, const Def &def, const uint8_t *value, uint32_t index);
    static bool __fastcall SetUint16(Self *self, void *, const Def &def, const uint16_t *value, uint32_t index);
    static bool __fastcall SetUint32(Self *self, void *, const Def &def, const uint32_t *value, uint32_t index);
    static bool __fastcall SetSint32(Self *self, void *, const Def &def, const int32_t *value, uint32_t index);
    static bool __fastcall SetSint64(Self *self, void *, const Def &def, const int64_t *value, uint32_t index);
    static bool __fastcall SetFloat32(Self *self, void *, const Def &def, const float *value, uint32_t index);
    static bool __fastcall SetFloat64(Self *self, void *, const Def &def, const double *value, uint32_t index);
    static bool __fastcall SetString(Self *self, void *, const Def &def, const cIGZString *value, uint32_t index);
    static bool __fastcall SetResKey(Self *self, void *, const Def &def, const cGZPersistResourceKey *value, uint32_t index);

    static bool __fastcall ReadAll(Self *self, void *, cSLTokenSerialRecordIO *io);
    static bool __fastcall WriteAll(Self *self, void *, cSLTokenSerialRecordIO *io);
    static void __fastcall Close(Self *self);
    static bool __fastcall FindField(Self *self, void *, const Def &def, cSLTokenFieldBase *&field);
    static bool __fastcall CreateField(Self *self, void *, const Def &def, cSLTokenFieldBase *&field);
};
