#pragma once
#include "game/owned.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZPersistTokenRecord.h"
#include "gz/cSLTokenSerialRecordIO.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <new>
#include <type_traits>

// cSLTokenFieldBase (vtable 0xe60824) and cSLTokenField<T> (12 instantiations): one token of a token record, that is its
// definition, its name and its array of values. RVAs are 1.18.0.187.
//
// Reads and writes through the accessor of any other type than the field's own are refused (the folded 0x1474b0). The
// overloads are declared in the original's order, which MSVC lays out backwards: slots 3-11 run from the resource key to
// uint8_t, slots 12-20 likewise.
class cSLTokenFieldBase : public cGZPersistTokenDef {
public:
    static constexpr uint32_t kVTable = 0xe60824;
    static const void *OwnVTable();

    explicit cSLTokenFieldBase(const cGZPersistTokenDef &def) : cGZPersistTokenDef(def) {}
    cSLTokenFieldBase(const cSLTokenFieldBase &) = delete;
    cSLTokenFieldBase &operator=(const cSLTokenFieldBase &) = delete;

    virtual ~cSLTokenFieldBase() = default; // 0x9b9bb0; slot 0 the deleting destructor 0x9b9f20

    // All values, in order, until one fails.
    virtual bool Read(cSLTokenSerialRecordIO *io) = 0;  // slot 1
    virtual bool Write(cSLTokenSerialRecordIO *io) = 0; // slot 2

    virtual bool GetValue(uint8_t *out, uint32_t index) = 0;               // slot 11
    virtual bool GetValue(uint16_t *out, uint32_t index) = 0;              // slot 10
    virtual bool GetValue(uint32_t *out, uint32_t index) = 0;              // slot 9
    virtual bool GetValue(int32_t *out, uint32_t index) = 0;               // slot 8
    virtual bool GetValue(int64_t *out, uint32_t index) = 0;               // slot 7
    virtual bool GetValue(float *out, uint32_t index) = 0;                 // slot 6
    virtual bool GetValue(double *out, uint32_t index) = 0;                // slot 5
    virtual bool GetValue(cIGZString *out, uint32_t index) = 0;            // slot 4
    virtual bool GetValue(cGZPersistResourceKey *out, uint32_t index) = 0; // slot 3

    virtual bool SetValue(const uint8_t *value, uint32_t index) = 0;               // slot 20
    virtual bool SetValue(const uint16_t *value, uint32_t index) = 0;              // slot 19
    virtual bool SetValue(const uint32_t *value, uint32_t index) = 0;              // slot 18
    virtual bool SetValue(const int32_t *value, uint32_t index) = 0;               // slot 17
    virtual bool SetValue(const int64_t *value, uint32_t index) = 0;               // slot 16
    virtual bool SetValue(const float *value, uint32_t index) = 0;                 // slot 15
    virtual bool SetValue(const double *value, uint32_t index) = 0;                // slot 14
    virtual bool SetValue(const cIGZString *value, uint32_t index) = 0;            // slot 13
    virtual bool SetValue(const cGZPersistResourceKey *value, uint32_t index) = 0; // slot 12

    const cGZPersistTokenDef &GetDef() const { return *this; }

    cRZString mName; // +0xc
};
static_assert(sizeof(cSLTokenFieldBase) == 0x2c && offsetof(cSLTokenFieldBase, mName) == 0xc, "cSLTokenFieldBase layout");

template <class T> class cSLTokenField : public cSLTokenFieldBase {
public:
    static const void *OwnVTable();

    // 0x9b9a80 is the uint32_t one; the others are inlined.
    // ORIGINAL-BUG (0x9b9a80): numbers are left uninitialised there, so a value that is stored or read before it was set is
    // whatever the heap held. Here they start as 0 (the `()` below).
    explicit cSLTokenField(const cGZPersistTokenDef &def) : cSLTokenFieldBase(def), mpValues(new T[def.count]()) {}
    ~cSLTokenField() override { delete[] mpValues; }

    bool Read(cSLTokenSerialRecordIO *io) override
    {
        for (uint32_t i = 0; i < count; ++i)
            if (!io->Read(&mpValues[i])) return false;
        return true;
    }
    bool Write(cSLTokenSerialRecordIO *io) override
    {
        for (uint32_t i = 0; i < count; ++i)
            if (!io->Write(&mpValues[i])) return false;
        return true;
    }

    bool GetValue(uint8_t *out, uint32_t index) override { return Get(out, index); }
    bool GetValue(uint16_t *out, uint32_t index) override { return Get(out, index); }
    bool GetValue(uint32_t *out, uint32_t index) override { return Get(out, index); }
    bool GetValue(int32_t *out, uint32_t index) override { return Get(out, index); }
    bool GetValue(int64_t *out, uint32_t index) override { return Get(out, index); }
    bool GetValue(float *out, uint32_t index) override { return Get(out, index); }
    bool GetValue(double *out, uint32_t index) override { return Get(out, index); }
    bool GetValue(cIGZString *out, uint32_t index) override { return Get(out, index); }
    bool GetValue(cGZPersistResourceKey *out, uint32_t index) override { return Get(out, index); }

    bool SetValue(const uint8_t *value, uint32_t index) override { return Set(value, index); }
    bool SetValue(const uint16_t *value, uint32_t index) override { return Set(value, index); }
    bool SetValue(const uint32_t *value, uint32_t index) override { return Set(value, index); }
    bool SetValue(const int32_t *value, uint32_t index) override { return Set(value, index); }
    bool SetValue(const int64_t *value, uint32_t index) override { return Set(value, index); }
    bool SetValue(const float *value, uint32_t index) override { return Set(value, index); }
    bool SetValue(const double *value, uint32_t index) override { return Set(value, index); }
    bool SetValue(const cIGZString *value, uint32_t index) override { return Set(value, index); }
    bool SetValue(const cGZPersistResourceKey *value, uint32_t index) override { return Set(value, index); }

    T *mpValues; // +0x2c, `count` of them

private:
    // Whether the accessor for U reaches the values. There is none for int8_t, int16_t and uint64_t.
    // ORIGINAL-BUG (0xe60c50): a double field refuses the accessor for double as well.
    template <class U>
    static constexpr bool kHolds = (std::is_same_v<T, U> && !std::is_same_v<T, double>) ||
                                   (std::is_same_v<T, cRZString> && std::is_same_v<U, cIGZString>);

    template <class U> bool Get(U *out, uint32_t index) const
    {
        if constexpr (kHolds<U>) {
            if (index >= count) return false;
            if constexpr (std::is_same_v<U, cIGZString>)
                out->FromChar(mpValues[index].ToChar()); // up to the first NUL
            else
                *out = mpValues[index];
            return true;
        } else {
            return false;
        }
    }

    template <class U> bool Set(const U *value, uint32_t index)
    {
        if constexpr (kHolds<U>) {
            if (index >= count) return false;
            mpValues[index] = *value;
            return true;
        } else {
            return false;
        }
    }
};
static_assert(sizeof(cSLTokenField<uint32_t>) == 0x30 && sizeof(cSLTokenField<cRZString>) == 0x30, "cSLTokenField layout");

// The twelve instantiations' vtables (cSLTokenField.cpp).
template <> const void *cSLTokenField<uint8_t>::OwnVTable();
template <> const void *cSLTokenField<uint16_t>::OwnVTable();
template <> const void *cSLTokenField<uint32_t>::OwnVTable();
template <> const void *cSLTokenField<int32_t>::OwnVTable();
template <> const void *cSLTokenField<float>::OwnVTable();
template <> const void *cSLTokenField<int64_t>::OwnVTable();
template <> const void *cSLTokenField<cRZString>::OwnVTable();
template <> const void *cSLTokenField<cGZPersistResourceKey>::OwnVTable();
template <> const void *cSLTokenField<int8_t>::OwnVTable();
template <> const void *cSLTokenField<int16_t>::OwnVTable();
template <> const void *cSLTokenField<uint64_t>::OwnVTable();
template <> const void *cSLTokenField<double>::OwnVTable();

// RVA hook entry points (src/hook/tables/cSLToken.cpp).
struct cSLTokenFieldBaseAdapters {
    using Self = cSLTokenFieldBase;

    static void __fastcall Destruct(Self *self);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
};

template <class T> struct cSLTokenFieldAdapters {
    using Self = cSLTokenField<T>;

    static Self *__fastcall Construct(Self *self, void *, const cGZPersistTokenDef &def) { return ::new (self) Self(def); }
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags)
    {
        self->Self::~cSLTokenField();
        if (flags & 1) ::operator delete(self, sizeof(Self));
        return self;
    }
    static bool __fastcall Read(Self *self, void *, cSLTokenSerialRecordIO *io)
    {
        [[msvc::forceinline_calls]] return self->Self::Read(io);
    }
    static bool __fastcall Write(Self *self, void *, cSLTokenSerialRecordIO *io)
    {
        [[msvc::forceinline_calls]] return self->Self::Write(io);
    }
    template <class U> static bool __fastcall GetValue(Self *self, void *, U *out, uint32_t index)
    {
        [[msvc::forceinline_calls]] return self->Self::GetValue(out, index);
    }
    template <class U> static bool __fastcall SetValue(Self *self, void *, const U *value, uint32_t index)
    {
        [[msvc::forceinline_calls]] return self->Self::SetValue(value, index);
    }
};
