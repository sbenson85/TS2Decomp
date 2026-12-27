#pragma once
#include "gz/cIGZUnknown.h"

#include <cstddef>
#include <cstdint>

class cIGZPersistDBSerialRecord;
class cIGZString;
struct cGZPersistResourceKey;

// cGZPersistTokenDef: what identifies a token of a token record: its id, the type of its values and how many there are.
struct cGZPersistTokenDef {
    // The value types (the types cSLTokenRecord makes fields for).
    enum Type : uint16_t {
        kUint8 = 1,
        kUint16 = 2,
        kUint32 = 3,
        kSint32 = 4,
        kFloat32 = 5,
        kSint64 = 6,
        kString = 7,
        kResKey = 8,
        kSint8 = 9,
        kSint16 = 10,
        kUint64 = 11,
        kFloat64 = 12,
    };

    uint32_t id;
    uint16_t type;
    uint16_t count;

    bool operator==(const cGZPersistTokenDef &) const = default;
};
static_assert(sizeof(cGZPersistTokenDef) == 8, "cGZPersistTokenDef layout");

// cIGZPersistTokenRecord (interface id 0xa2ace662): a serial record seen as a set of tokens, each a named array of
// values, stored as text or binary. The original's name; slot order from cSLTokenRecord's table 0xe6061c, its only
// implementer. The accessors follow the order of cIGZPersistDBSerialRecord's fields, which is what names them: no caller
// of this interface is known. `index` counts the values of the token.
class cIGZPersistTokenRecord : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xa2ace662;

    // Slots 3-6 attach a serial record, once; false when one is open already. Reading loads every token.
    virtual bool OpenForRead(cIGZPersistDBSerialRecord *record) = 0;                     // slot 3: reads the type id first
    virtual bool OpenForReadAs(cIGZPersistDBSerialRecord *record, uint32_t typeId) = 0;  // slot 4: the type id is known
    virtual bool OpenForTextWrite(cIGZPersistDBSerialRecord *record) = 0;                // slot 5
    virtual bool OpenForBinaryWrite(cIGZPersistDBSerialRecord *record) = 0;              // slot 6
    virtual bool GetKey(cGZPersistResourceKey &key) = 0;                                 // slot 7
    virtual uint32_t GetTypeId() = 0;                                                    // slot 8: 0 when not open
    virtual bool IsText() = 0;                                                           // slot 9
    virtual bool HasToken(const cGZPersistTokenDef &def) = 0;                            // slot 10
    virtual bool SetTokenName(const cGZPersistTokenDef &def, const cIGZString *name) = 0; // slot 11

    virtual bool GetUint8(const cGZPersistTokenDef &def, uint8_t *out, uint32_t index) = 0;             // slot 12
    virtual bool GetSint8(const cGZPersistTokenDef &def, int8_t *out, uint32_t index) = 0;              // slot 13
    virtual bool GetUint16(const cGZPersistTokenDef &def, uint16_t *out, uint32_t index) = 0;           // slot 14
    virtual bool GetSint16(const cGZPersistTokenDef &def, int16_t *out, uint32_t index) = 0;            // slot 15
    virtual bool GetUint32(const cGZPersistTokenDef &def, uint32_t *out, uint32_t index) = 0;           // slot 16
    virtual bool GetSint32(const cGZPersistTokenDef &def, int32_t *out, uint32_t index) = 0;            // slot 17
    virtual bool GetUint64(const cGZPersistTokenDef &def, uint64_t *out, uint32_t index) = 0;           // slot 18
    virtual bool GetSint64(const cGZPersistTokenDef &def, int64_t *out, uint32_t index) = 0;            // slot 19
    virtual bool GetFloat32(const cGZPersistTokenDef &def, float *out, uint32_t index) = 0;             // slot 20
    virtual bool GetFloat64(const cGZPersistTokenDef &def, double *out, uint32_t index) = 0;            // slot 21
    virtual bool GetString(const cGZPersistTokenDef &def, cIGZString *out, uint32_t index) = 0;         // slot 22
    virtual bool GetResKey(const cGZPersistTokenDef &def, cGZPersistResourceKey *out, uint32_t index) = 0; // slot 23

    // Slots 24-35: as above, making the token when the record has none with this definition.
    virtual bool SetUint8(const cGZPersistTokenDef &def, const uint8_t *value, uint32_t index) = 0;     // slot 24
    virtual bool SetSint8(const cGZPersistTokenDef &def, const int8_t *value, uint32_t index) = 0;      // slot 25
    virtual bool SetUint16(const cGZPersistTokenDef &def, const uint16_t *value, uint32_t index) = 0;   // slot 26
    virtual bool SetSint16(const cGZPersistTokenDef &def, const int16_t *value, uint32_t index) = 0;    // slot 27
    virtual bool SetUint32(const cGZPersistTokenDef &def, const uint32_t *value, uint32_t index) = 0;   // slot 28
    virtual bool SetSint32(const cGZPersistTokenDef &def, const int32_t *value, uint32_t index) = 0;    // slot 29
    virtual bool SetUint64(const cGZPersistTokenDef &def, const uint64_t *value, uint32_t index) = 0;   // slot 30
    virtual bool SetSint64(const cGZPersistTokenDef &def, const int64_t *value, uint32_t index) = 0;    // slot 31
    virtual bool SetFloat32(const cGZPersistTokenDef &def, const float *value, uint32_t index) = 0;     // slot 32
    virtual bool SetFloat64(const cGZPersistTokenDef &def, const double *value, uint32_t index) = 0;    // slot 33
    virtual bool SetString(const cGZPersistTokenDef &def, const cIGZString *value, uint32_t index) = 0; // slot 34
    virtual bool SetResKey(const cGZPersistTokenDef &def, const cGZPersistResourceKey *value, uint32_t index) = 0; // slot 35
};
