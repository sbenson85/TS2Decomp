#include "ts/cTSString.h"

#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZPersistResourceManager.h"
#include "rz/RZAutoRef.h"

#include <cstring>
#include <new>

namespace {

// Real polymorphic layout of cTSString (deriving from cRZString) so the compiler emits its 34-slot vtable
// (cRZString's slots, with operator= forwarded and ~TSStringObject deleting 0x34 bytes) and installs it in
// constructors without raw vtable stores or GameAddress references.
class TSStringObject : public cRZString {
public:
    TSStringObject()
        : cRZString(), mResourceType(0), mGroup(0), mEntry(0), mTable(0), mKeyWord3(0), mLoaded(0), mLoadFlags(0)
    {
    }
    TSStringObject(uint16_t table, uint16_t entry, uint32_t group, int8_t loadFlags, uint32_t resourceType)
        : cRZString(), mResourceType(resourceType), mGroup(group), mEntry(entry), mTable(table), mKeyWord3(0),
          mLoaded(0), mLoadFlags(loadFlags)
    {
        reinterpret_cast<cTSString *>(this)->Load();
    }
    explicit TSStringObject(const cGZPersistResourceKey &key)
        : cRZString(), mResourceType(key.type), mGroup(key.group), mEntry(static_cast<uint16_t>(key.instance)),
          mTable(static_cast<uint16_t>(key.instance >> 16)), mKeyWord3(key.resource), mLoaded(0), mLoadFlags(0)
    {
        reinterpret_cast<cTSString *>(this)->Load();
    }
    cRZString &operator=(const cIGZString &other) override { return cRZString::operator=(other); }
    ~TSStringObject() override = default;

    uint32_t mResourceType;
    uint32_t mGroup;
    uint16_t mEntry;
    uint16_t mTable;
    uint32_t mKeyWord3;
    uint8_t mLoaded;
    int8_t mLoadFlags;
};
static_assert(sizeof(TSStringObject) == sizeof(cTSString), "TSStringObject layout");
static_assert(offsetof(TSStringObject, mResourceType) == offsetof(cTSString, mResourceType), "TSStringObject layout");
static_assert(offsetof(TSStringObject, mLoadFlags) == offsetof(cTSString, mLoadFlags), "TSStringObject layout");

// Strings the loader searches and replaces with (their text is UTF-8).
constexpr char kBulletUtf8[] = "\xe2\x80\xa2";        // U+2022 BULLET
constexpr char kZeroWidthSpaceUtf8[] = "\xe2\x80\x8b"; // U+200B ZERO WIDTH SPACE

// A string that lives until the process ends (the original builds these on first use and destroys them at exit).
struct StaticText {
    cRZString mText;
    explicit StaticText(const char *utf8) { mText.Construct(utf8); }
    StaticText(const StaticText &) = delete;
    StaticText &operator=(const StaticText &) = delete;
    ~StaticText() noexcept { mText.Destruct(); }
};

// Owns the reference a resource lookup hands out: released when the scope ends, also while an error unwinds. As in the original, an
// error from Release itself ends the process.
struct HeldResource {
    RZAutoRef mRef = {nullptr};
    HeldResource() = default;
    HeldResource(const HeldResource &) = delete;
    HeldResource &operator=(const HeldResource &) = delete;
    ~HeldResource() noexcept { mRef.ReleaseUnguarded(); }
};

} // namespace

const void *cTSString::OwnVTable()
{
    TSStringObject probe;
    const void *vt = nullptr;
    std::memcpy(&vt, &probe, sizeof(vt));
    return vt;
}

cTSString *cTSString::ConstructEmpty()
{
    ::new (this) TSStringObject();
    return this;
}

cTSString *cTSString::Construct(uint16_t table, uint16_t entry, uint32_t group, uint8_t loadFlags, uint32_t resourceType)
{
    ::new (this) TSStringObject(table, entry, group, static_cast<int8_t>(loadFlags), resourceType);
    return this;
}

cTSString *cTSString::Construct(uint16_t table, uint16_t entry, uint32_t group, uint32_t resourceType)
{
    ::new (this) TSStringObject(table, entry, group, 0, resourceType);
    return this;
}

cTSString *cTSString::Construct(const cGZPersistResourceKey &key)
{
    ::new (this) TSStringObject(key);
    return this;
}

bool cTSString::Load()
{
    bool found = false;
    void *const manager = tsstring::GetResourceManager();
    if (manager != nullptr) {
        {
            HeldResource held;
            found = (static_cast<cIGZPersistResourceManager *>(manager)->GetResource(
                         *static_cast<const cGZPersistResourceKey *>(ResourceKey()), cRZString::kGZIID_cIGZString,
                         &held.mRef.mObject, mLoadFlags, 0) & 0xff) != 0;
            if (found) {
                mLoaded = 1;
                const cIGZString *const resourceText = static_cast<const cIGZString *>(held.mRef.mObject);
                // (The length is asked before the data, as in the original.)
                const uint32_t length = resourceText->Strlen();
                const char *const data = resourceText->Data();
                mString.mString.assign(data, length);

                // The string tables mark list items with a bullet; the game shows a zero width space there instead.
                static StaticText bullet(kBulletUtf8);
                static StaticText zeroWidthSpace(kZeroWidthSpaceUtf8);
                int32_t position = mString.Find(*bullet.mText.AsInterface(), 0, true);
                while (position != -1) {
                    mString.Replace(static_cast<uint32_t>(position), *zeroWidthSpace.mText.AsInterface());
                    position = mString.Find(*bullet.mText.AsInterface(), static_cast<uint32_t>(position), true);
                }
            }
        } // the resource is released here, before a failed load clears the text
        if (found) return true;
    }
    mString.mString.clear();
    return false;
}

cTSString *cTSString::Assign(const cTSString *other)
{
    if (other != this) {
        mString.mString.assign(other->mString.mString.data(), other->mString.mString.size());
        mResourceType = other->mResourceType;
        mGroup = other->mGroup;
        mEntry = other->mEntry;
        mTable = other->mTable;
        mKeyWord3 = other->mKeyWord3;
        mLoaded = other->mLoaded;
        mLoadFlags = other->mLoadFlags;
    }
    return this;
}

cRZString *cTSString::AssignString(const cIGZString &other)
{
    return &(mString = other);
}

cTSString *cTSString::DeletingDestructor(uint32_t flags)
{
    mString.Destruct();
    if (flags & 1) operator delete(this, sizeof(cTSString));
    return this;
}
