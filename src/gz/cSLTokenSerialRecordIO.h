#pragma once
#include "game/owned.h"

#include <cstddef>
#include <cstdint>

class cIGZPersistDBSerialRecord;
class cRZString;
struct cGZPersistResourceKey;
struct cGZPersistTokenDef;

// cSLTokenSerialRecordIO (vtable 0xe606ec, 0x10 bytes) and cSLTokenSerialRecordIO_Text (0xe6075c): the codec between a
// token record's values and the serial record they are stored in, binary and text. cSLTokenRecord makes one on the stack
// per load or save. RVAs are 1.18.0.187.
//
// The Read and Write overloads are declared in the original's order: MSVC lays a group of overloads out backwards, so
// slot 2 is the last one here (the resource key) and slot 13 the first (uint8_t).
class cSLTokenSerialRecordIO {
public:
    static constexpr uint32_t kVTable = 0xe606ec;
    static const void *OwnVTable();

    explicit cSLTokenSerialRecordIO(cIGZPersistDBSerialRecord *record); // 0x9b9b80

    virtual ~cSLTokenSerialRecordIO() = default; // slot 0, 0x9b9fa0 (both classes)

    virtual bool ReadDef(cGZPersistTokenDef *def); // slot 1, 0x9bb8e0

    // A value that reaches or passes the record's end is refused.
    virtual bool Read(uint8_t *out);               // slot 13, 0x9baf40
    virtual bool Read(int8_t *out);                // slot 12, 0x9baf20
    virtual bool Read(uint16_t *out);              // slot 11, 0x9baf80
    virtual bool Read(int16_t *out);               // slot 10, 0x9baf60
    virtual bool Read(uint32_t *out);              // slot 9, 0x9bafc0
    virtual bool Read(int32_t *out);               // slot 8, 0x9bafa0
    virtual bool Read(uint64_t *out);              // slot 7, 0x9bb0b0
    virtual bool Read(int64_t *out);               // slot 6, 0x9bb090
    virtual bool Read(float *out);                 // slot 5, 0x9bafe0
    virtual bool Read(double *out);                // slot 4, 0x9bb000
    virtual bool Read(cRZString *out);             // slot 3, 0x9bb040
    virtual bool Read(cGZPersistResourceKey *out); // slot 2, 0x9bb020

    virtual bool WriteDef(const cRZString &name, const cGZPersistTokenDef &def); // slot 14, 0x9bcfb0

    virtual bool Write(const uint8_t *value);               // slot 26, 0x9bc220
    virtual bool Write(const int8_t *value);                // slot 25, 0x9bc200
    virtual bool Write(const uint16_t *value);              // slot 24, 0x9bc260
    virtual bool Write(const int16_t *value);               // slot 23, 0x9bc240
    virtual bool Write(const uint32_t *value);              // slot 22, 0x9bc2a0
    virtual bool Write(const int32_t *value);               // slot 21, 0x9bc280
    virtual bool Write(const uint64_t *value);              // slot 20, 0x9bc340
    virtual bool Write(const int64_t *value);               // slot 19, 0x9bc320
    virtual bool Write(const float *value);                 // slot 18, 0x9bc2c0
    virtual bool Write(const double *value);                // slot 17, 0x9bc2e0
    virtual bool Write(const cRZString *value);             // slot 16, 0x9bc310
    virtual bool Write(const cGZPersistResourceKey *value); // slot 15, 0x9bc300

protected:
    friend struct cSLTokenSerialRecordIOAdapters;

    // Moves past a value of `size` bytes; false when that reaches the record's end.
    bool Advance(uint32_t size);

    cIGZPersistDBSerialRecord *mpRecord; // +4, not owned
    uint32_t mPosition;                  // +8: of the last value read; starts behind the type id
    uint32_t mLimit;                     // +0xc: the record's size
};
static_assert(sizeof(cSLTokenSerialRecordIO) == 0x10, "cSLTokenSerialRecordIO layout");

// The text form. A token is `name[ id, type, count ]= value, value, ...` on its own line; ';' starts a comment that runs
// to the end of the line.
class cSLTokenSerialRecordIO_Text : public cSLTokenSerialRecordIO {
public:
    static constexpr uint32_t kVTable = 0xe6075c;
    static const void *OwnVTable();

    using cSLTokenSerialRecordIO::cSLTokenSerialRecordIO;

    bool ReadDef(cGZPersistTokenDef *def) override; // slot 1, 0x9bb940

    // ORIGINAL-BUG (0xe6075c): there is no text reader for uint64_t, so such a value is read in its binary form.
    using cSLTokenSerialRecordIO::Read;
    bool Read(uint8_t *out) override;               // slot 13, 0x9bb1a0 (shared with slot 12)
    bool Read(int8_t *out) override;                // slot 12, 0x9bb1a0
    bool Read(uint16_t *out) override;              // slot 11, 0x9bb1c0 (shared with slot 10)
    bool Read(int16_t *out) override;               // slot 10, 0x9bb1c0
    bool Read(uint32_t *out) override;              // slot 9, 0x9bb2b0
    bool Read(int32_t *out) override;               // slot 8, 0x9bb1e0
    bool Read(int64_t *out) override;               // slot 6, 0x9bb4e0
    bool Read(float *out) override;                 // slot 5, 0x9bb2c0
    bool Read(double *out) override;                // slot 4, 0x9bb3a0
    bool Read(cRZString *out) override;             // slot 3, 0x9bb4d0
    bool Read(cGZPersistResourceKey *out) override; // slot 2, 0x9bb470

    bool WriteDef(const cRZString &name, const cGZPersistTokenDef &def) override; // slot 14, 0x9bd000

    bool Write(const uint8_t *value) override;               // slot 26, 0x9bc430
    bool Write(const int8_t *value) override;                // slot 25, 0x9bc360
    bool Write(const uint16_t *value) override;              // slot 24, 0x9bc5d0
    bool Write(const int16_t *value) override;               // slot 23, 0x9bc500
    bool Write(const uint32_t *value) override;              // slot 22, 0x9bc770
    bool Write(const int32_t *value) override;               // slot 21, 0x9bc6a0
    bool Write(const uint64_t *value) override;              // slot 20, 0x9bcbe0
    bool Write(const int64_t *value) override;               // slot 19, 0x9bcb10
    bool Write(const float *value) override;                 // slot 18, 0x9bc840
    bool Write(const double *value) override;                // slot 17, 0x9bc910
    bool Write(const cRZString *value) override;             // slot 16, 0x9bca40
    bool Write(const cGZPersistResourceKey *value) override; // slot 15, 0x9bc9e0

private:
    friend struct cSLTokenSerialRecordIO_TextAdapters;

    // 0x9baa80: the text up to `delimiter`, without line feeds, comments and leading blanks.
    bool ReadToken(cRZString &token, char delimiter);
    // 0x9bb0d0: a token as a number; 0 and false when it is not one.
    bool ReadUint32(uint32_t *out, char delimiter);
    template <class T> bool ReadNumber(const char *format, T *out, char delimiter);
    bool NextChar(char &c);
    template <class T> bool WriteFormatted(const char *format, T value);
};
static_assert(sizeof(cSLTokenSerialRecordIO_Text) == 0x10, "cSLTokenSerialRecordIO_Text layout");

extern "C" const OwnedVTable ts2_cSLTokenSerialRecordIO_vftable;
extern "C" const OwnedVTable ts2_cSLTokenSerialRecordIO_Text_vftable;
inline const void *cSLTokenSerialRecordIO::OwnVTable() { return &ts2_cSLTokenSerialRecordIO_vftable; }
inline const void *cSLTokenSerialRecordIO_Text::OwnVTable() { return &ts2_cSLTokenSerialRecordIO_Text_vftable; }

// RVA hook entry points (src/hook/tables/cSLToken.cpp). Read<T> / Write<T> are the overload for T.
struct cSLTokenSerialRecordIOAdapters {
    using Self = cSLTokenSerialRecordIO;

    static Self *__fastcall Construct(Self *self, void *, cIGZPersistDBSerialRecord *record);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall ReadDef(Self *self, void *, cGZPersistTokenDef *def);
    static bool __fastcall WriteDef(Self *self, void *, const cRZString &name, const cGZPersistTokenDef &def);
    template <class T> static bool __fastcall Read(Self *self, void *, T *out)
    {
        [[msvc::forceinline_calls]] return self->Self::Read(out);
    }
    template <class T> static bool __fastcall Write(Self *self, void *, const T *value)
    {
        [[msvc::forceinline_calls]] return self->Self::Write(value);
    }
};

struct cSLTokenSerialRecordIO_TextAdapters {
    using Self = cSLTokenSerialRecordIO_Text;

    static bool __fastcall ReadDef(Self *self, void *, cGZPersistTokenDef *def);
    static bool __fastcall WriteDef(Self *self, void *, const cRZString &name, const cGZPersistTokenDef &def);
    static bool __fastcall ReadToken(Self *self, void *, cRZString &token, char delimiter);
    static bool __fastcall ReadUint32(Self *self, void *, uint32_t *out, char delimiter);
    template <class T> static bool __fastcall Read(Self *self, void *, T *out)
    {
        [[msvc::forceinline_calls]] return self->Self::Read(out);
    }
    template <class T> static bool __fastcall Write(Self *self, void *, const T *value)
    {
        [[msvc::forceinline_calls]] return self->Self::Write(value);
    }
};
