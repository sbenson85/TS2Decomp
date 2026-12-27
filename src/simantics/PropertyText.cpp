#include "app/AppInit.h"
#include "app/AppServices2.h"
#include "game/vtable.h"
#include "ifaces/ifaces.h"
#include "rz/Singleton_20ddfb.h"
#include "simantics/TokenExpander.h"

#include <cstring>

// FormatPropertyText (0x5307b0): the display form of a property text. Lane AJ.
//
// The framework service hands out the property service (query ids 0xac1887e / 0x4bb0d269); it parses the text (given as a
// string whose storage comes from the allocator service) into a typed value object, whose type id says how to print it:
// integers and floats go through the language service's formatters, a text is copied.

namespace tokens {

namespace {

constexpr uint32_t kQueryFirstId = 0x0ac1887e;
constexpr uint32_t kQuerySecondId = 0x4bb0d269;

// The type ids of the value objects (tentative names).
constexpr uint32_t kTypeInt32 = 0x0c264712;
constexpr uint32_t kTypeUint32 = 0xeb61e4f7;
constexpr uint32_t kTypeFloat = 0xabc78708;
constexpr uint32_t kTypeText = 0x0b8bea18;

// The value objects: the property value interface and one dword (a number, a float, or a pointer to the text object).
struct ValueObject : ifaces::PropertyValue {
    union {
        uint32_t mValue;
        float mFloat;
        cIGZString *mText;
    };
};

// The reference to the property service; released through its slot 2 when the function leaves (also by an exception).
struct HeldPropertyService {
    ScopedRef mRef{nullptr};
    HeldPropertyService()
    {
        if (cIGZFrameWork *framework = RZFramework()) {
            framework->GetSystemService(kQueryFirstId, kQuerySecondId, &mRef.mObject);
        }
    }
    HeldPropertyService(const HeldPropertyService &) = delete;
    HeldPropertyService &operator=(const HeldPropertyService &) = delete;
    ~HeldPropertyService() noexcept(false) { mRef.ReleaseObject(); }
};

// The property text as the service wants it: a std::string whose storage comes from the allocator service (the game's
// string constructor 0x1773e0 zeroes the object, then assigns). Tidied (buffer freed through the service) when it goes.
struct ServiceText {
    as2::RawString mString;
    explicit ServiceText(const char *text)
    {
        std::memset(&mString, 0, sizeof(mString));
        mString.Assign(text, static_cast<uint32_t>(std::strlen(text)));
    }
    ServiceText(const ServiceText &) = delete;
    ServiceText &operator=(const ServiceText &) = delete;
    ~ServiceText() { mString.Tidy(); }
};

// The format the float is printed with.
struct FloatFormat {
    cRZString mText;
    FloatFormat() { mText.Construct("%f"); }
    FloatFormat(const FloatFormat &) = delete;
    FloatFormat &operator=(const FloatFormat &) = delete;
    ~FloatFormat() noexcept { mText.Destruct(); }
};

} // namespace

uint8_t __cdecl FormatPropertyText(const char *source, cRZString *out)
{
    using namespace ifaces;
    HeldPropertyService service;

    // ORIGINAL-BUG: the service reference is not tested; with no property service the call below dereferences null.
    ValueObject *value;
    {
        ServiceText text(source);
        value = reinterpret_cast<ValueObject *>(As<cIGZPropertySetString>(service.mRef.mObject)->GetProperty(&text.mString));
    }
    if (!value) return 0;

    switch (value->GetTypeId()) {
    case kTypeInt32: {
        // A signed 32-bit number as a 64-bit one (the high half is the sign).
        const int32_t number = static_cast<int32_t>(value->mValue);
        return As<TokenLanguageService>(appinit::GetLanguageService())->GetLanguage(0)->FormatInteger(number, number >> 31, out);
    }
    case kTypeUint32: {
        return As<TokenLanguageService>(appinit::GetLanguageService())->GetLanguage(0)->FormatInteger(static_cast<int32_t>(value->mValue), 0, out);
    }
    case kTypeFloat: {
        FloatFormat format;
        return As<TokenLanguageService>(appinit::GetLanguageService())->GetLanguage(0)->FormatFloat(static_cast<double>(value->mFloat), out, &format.mText);
    }
    case kTypeText: {
        // The value holds a pointer to a text object; nothing printable when it is null.
        if (!value->mText) return 0;
        As<cIGZString>(out)->FromChar(value->mText->ToChar());
        return 1;
    }
    default:
        return 0;
    }
}

} // namespace tokens
