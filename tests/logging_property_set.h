#pragma once
// A string-keyed property set for differential tests whose code under test stores and reads named values: it keeps the
// values itself and logs every call with the key's text and the value's type and content, so both sides can share it. The
// values it is handed and fills are Any objects of either side (the game's or ours: same layout, each with its own vtable).
// Also the persist services behind the resource keys in such a set (KeyServices), on svcfx fakes.
#include "code_patch.h"
#include "gz/cGZAny.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cIGZString.h"
#include "ts_services_fixture.h"

#include <bit>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <random>
#include <string>

namespace propfx {

inline void *__cdecl NewForImage(size_t size) { return ::operator new(size); }
inline void __cdecl DeleteForImage(void *block) { ::operator delete(block); }

// The image's operator new and deletes over ours for the scope of a test, so either side can free the other's strings.
struct ImageHeap {
    shape::CodePatch allocate{0x824632u, shape::CodeOf(&NewForImage)};
    shape::CodePatch freeSized{0x824624u, shape::CodeOf(&DeleteForImage)};
    shape::CodePatch freeUnsized{0x82540fu, shape::CodeOf(&DeleteForImage)};
};

inline void LogText(const char *text)
{
    if (!text) return svcfx::Ev(0xffffffff);
    const size_t length = std::strlen(text);
    svcfx::Ev(uint32_t(length));
    for (size_t i = 0; i < length; ++i) svcfx::Ev(uint8_t(text[i]));
}

class LoggingPropertySet : public cIGZPropertySetString {
public:
    struct Value {
        uint32_t type = 0;
        uint32_t word = 0; // a number's bits
        std::string text;
    };

    void Put(const std::string &key, uint32_t number) { mValues[key] = {kUint32, number, {}}; }
    void Put(const std::string &key, float number) { mValues[key] = {kFloat32, std::bit_cast<uint32_t>(number), {}}; }
    void Put(const std::string &key, const std::string &text) { mValues[key] = {kString, 0, text}; }
    const std::map<std::string, Value> &Values() const { return mValues; }

    // The calls the code under test makes.
    bool SetProperty(const GZServiceString *key, void *value) override
    {
        Value stored;
        const auto *any = static_cast<const cIGZAny *>(value);
        stored.type = any->GetType();
        if (stored.type == kUint32) stored.word = static_cast<const gz::AnyUint32 *>(any)->mValue;
        else if (stored.type == kFloat32) stored.word = std::bit_cast<uint32_t>(static_cast<const gz::AnyFloat32 *>(any)->mValue);
        else if (stored.type == kSint32) stored.word = uint32_t(static_cast<const gz::AnySint32 *>(any)->mValue);
        else if (stored.type == kBoolean) stored.word = static_cast<const gz::AnyBoolean *>(any)->mValue;
        else if (stored.type == kString) stored.text = static_cast<const gz::AnyString *>(any)->mString->ToChar();
        else Unexpected();
        svcfx::Ev(0x5e7);
        LogText(key->c_str());
        svcfx::Ev(stored.type);
        svcfx::Ev(stored.word);
        LogText(stored.text.c_str());
        mValues[key->c_str()] = stored;
        return true;
    }
    // As the game's set: false for a missing name or a value of another type, `out` left alone.
    bool GetPropertyValue(const GZServiceString *key, void *out) override
    {
        auto *any = static_cast<cIGZAny *>(out);
        svcfx::Ev(0x6e7);
        LogText(key->c_str());
        svcfx::Ev(any->GetType());
        const auto found = mValues.find(key->c_str());
        if (found == mValues.end() || found->second.type != any->GetType()) return false;
        const Value &value = found->second;
        if (value.type == kUint32) return any->Assign(gz::AnyUint32(value.word));
        if (value.type == kFloat32) return any->Assign(gz::AnyFloat32(std::bit_cast<float>(value.word)));
        if (value.type == kSint32) return any->Assign(gz::AnySint32(int32_t(value.word)));
        if (value.type == kBoolean) return any->Assign(gz::AnyBoolean(uint8_t(value.word)));
        return any->Assign(gz::AnyString(value.text.c_str()));
    }

    bool QueryInterface(uint32_t, void **) override { Unexpected(); }
    uint32_t AddRef() override { Unexpected(); }
    uint32_t Release() override { Unexpected(); }
    bool RemoveProperty(const GZServiceString *) override { Unexpected(); }
    void Clear() override { Unexpected(); }
    bool GetFirst(GZServiceString *, void **) override { Unexpected(); }
    bool GetNext(GZServiceString *, void **) override { Unexpected(); }
    void *GetProperty(const GZServiceString *) override { Unexpected(); }
    bool HasProperty(const GZServiceString *) override { Unexpected(); }
    uint32_t GetCount() override { Unexpected(); }
    void CopyFrom(cIGZPropertySetString *) override { Unexpected(); }
    const char *KeyToString(uint32_t, cIGZString *) override { Unexpected(); }

private:
    static constexpr uint32_t kUint32 = 0xeb61e4f7, kFloat32 = 0xabc78708, kString = 0x0b8bea18, kSint32 = 0x0c264712,
                              kBoolean = 0xcba908e1;
    [[noreturn]] static void Unexpected()
    {
        std::fprintf(stderr, "LoggingPropertySet: a call or value type the test does not expect\n");
        std::abort();
    }
    std::map<std::string, Value> mValues;
};

// The services a resource key in a property set goes through, on fakes F(1)..F(6): the resource manager (also what the
// framework answers), the persist system, and a database segment with its file segment and that one's namespace.
// What they answer is drawn from `rng`; call it alike for each side, after ResetAll.
struct KeyServices {
    // Answers through the caller's out pointer, given as an argument word.
    static void Give(uint32_t out, void *object)
    {
        static_assert(sizeof(object) == sizeof(uint32_t));
        std::memcpy(reinterpret_cast<void *>(uintptr_t(out)), &object, sizeof(object));
    }
    static constexpr uint32_t kFrameworkCell = 0x10c9378; // what RZFramework answers; the director answers F(0) too
    static svcfx::Obj &Manager() { return svcfx::F(1); }
    static svcfx::Obj &Persist() { return svcfx::F(2); }
    static cIGZUnknown *Segment() { return reinterpret_cast<cIGZUnknown *>(&svcfx::F(3)); }

    // `fileGroup`: the group the persist system knows every file by.
    static void Install(svcfx::Globals &globals, std::mt19937 &rng, uint32_t fileGroup)
    {
        using svcfx::F;
        using svcfx::Obj;
        F(0).Set(5, "ddx", 1, [](Obj *, uint32_t *a) -> uint32_t { // framework: GetSystemService; the out pointer is the caller's
            Give(a[2], &Manager());
            ++Manager().refs;
            return 1;
        });
        globals.Set(kFrameworkCell, &F(0));
        globals.Set(svcfx::kPersistCell, &Persist());
        Persist().Set(3, "", &Manager());
        Persist().Set(13, "p", fileGroup);
        // FindSegmentWithKey(key, out): the key is logged by content, the out pointer is the caller's.
        Manager().Values("d"); // finds the file
        Manager().value[0] = rng() % 3 != 0;
        Manager().Set(34, "xx", 0, [](Obj *self, uint32_t *a) -> uint32_t {
            for (unsigned i = 0; i < 4; ++i) svcfx::Ev(reinterpret_cast<const uint32_t *>(uintptr_t(a[0]))[i]);
            if (!self->value[0]) return 0;
            Give(a[1], &F(5));
            ++F(5).refs;
            return 1;
        });
        F(3).Values("dd"); // is a database segment; the junk above its answer
        F(3).value[0] = rng() % 4 != 0;
        F(3).value[1] = rng() << 8; // junk above the bool
        F(3).Set(0, "dx", 0, [](Obj *self, uint32_t *a) -> uint32_t {
            if (!self->value[0]) return self->value[1];
            Give(a[1], &F(4));
            ++F(4).refs;
            return self->value[1] | 1;
        });
        F(4).Set(3, "", &F(5));
        F(4).Set(4, "", rng());
        F(5).Values("dd"); // has a namespace; the junk above its answer
        F(5).value[0] = rng() % 3 != 0;
        F(5).value[1] = rng() << 8;
        F(5).Set(32, "x", 0, [](Obj *self, uint32_t *a) -> uint32_t {
            if (!self->value[0]) return self->value[1];
            Give(a[0], &F(6));
            ++F(6).refs;
            return self->value[1] | 1;
        });
        F(6).Set(5, "", rng() % 3 ? rng() : 0xffffffffu);
    }

    // A group of every kind the key helpers tell apart.
    static uint32_t Group(std::mt19937 &rng, uint32_t fileGroup)
    {
        switch (rng() % 6) {
        case 0: return 0xffffffffu;
        case 1: return 0x7f000000u | (rng() & 0xffffff);
        case 2: return 0x6f000000u | (rng() & 0xffffff);
        case 3: return fileGroup;
        case 4: return 0x7e000000u | (rng() & 0xffffff);
        default: return rng();
        }
    }
};

} // namespace propfx
