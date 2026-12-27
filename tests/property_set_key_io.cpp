// Differential tests for the resource key helpers of the string-keyed property set (src/world/PropertySetKeyIO.h).
//
// Both sides get the same logging property set and the same persist services (tests/logging_property_set.h). Compared: every
// call of the set (names, value types, values) and of the services in order, the references they are left with, the
// result, and the key's four words. Directed by the generator: each of the three properties missing or of another type, every
// kind of group (own file, temporary, packed file, the file's own, plain), a null segment, one that is no database
// segment, a namespace that is missing or has no group, and a manager that finds no file.
#include "difftest.h"
#include "logging_property_set.h"
#include "world/PropertySetKeyIO.h"

#include <array>

namespace {

using propfx::KeyServices;
using svcfx::Blob;

const char *const kPrefixes[] = {"resource", "stringset", "", "a prefix of more than one small string's length "};

using ReadFn = bool(__cdecl *)(cGZPersistResourceKey *, const char *, cIGZPropertySetString *, cIGZUnknown *);
using WriteFn = bool(__cdecl *)(const cGZPersistResourceKey *, const char *, cIGZPropertySetString *);

void LogKey(const cGZPersistResourceKey &key)
{
    for (const uint32_t word : {key.type, key.group, key.instance, key.resource}) svcfx::Ev(word);
}

Blob RunRead(ReadFn read, uint32_t seed)
{
    std::mt19937 rng(seed);
    svcfx::ResetAll();
    svcfx::Globals globals;
    const uint32_t fileGroup = rng() % 2 ? 0x7f000000u | (rng() & 0xffffff) : rng();
    KeyServices::Install(globals, rng, fileGroup);

    const std::string prefix = kPrefixes[rng() % std::size(kPrefixes)];
    propfx::LoggingPropertySet set;
    if (rng() % 5) set.Put(prefix + "restypeid", uint32_t(rng()));
    if (rng() % 8) set.Put(prefix + "groupid", KeyServices::Group(rng, fileGroup));
    else if (rng() % 2) set.Put(prefix + "groupid", std::string("text"));
    if (rng() % 5) set.Put(prefix + "id", uint32_t(rng()));

    cGZPersistResourceKey key = {uint32_t(rng()), uint32_t(rng()), uint32_t(rng()), uint32_t(rng())};
    svcfx::Ev(read(&key, prefix.c_str(), &set, rng() % 4 ? KeyServices::Segment() : nullptr));
    LogKey(key);
    svcfx::CaptureFakes(svcfx::gEv);
    return svcfx::gEv;
}

Blob RunWrite(WriteFn write, uint32_t seed)
{
    std::mt19937 rng(seed);
    svcfx::ResetAll();
    svcfx::Globals globals;
    const uint32_t fileGroup = rng();
    KeyServices::Install(globals, rng, fileGroup);

    propfx::LoggingPropertySet set;
    const cGZPersistResourceKey key = {uint32_t(rng()), KeyServices::Group(rng, fileGroup), uint32_t(rng()), uint32_t(rng())};
    svcfx::Ev(write(&key, kPrefixes[rng() % std::size(kPrefixes)], &set));
    LogKey(key);
    svcfx::CaptureFakes(svcfx::gEv);
    return svcfx::gEv;
}

} // namespace

DIFF_TEST(PropertySetKeyIO_Read, 0xb42460)
{
    svcfx::AllocatorScope allocators;
    const propfx::ImageHeap heap;
    const auto original = ctx.Original<ReadFn>(0xb42460);
    for (uint32_t seed = 1; seed <= 3000; ++seed)
        svcfx::Same(ctx, RunRead(original, seed), RunRead(&ReadResourceKeyFromPropertySet, seed), "read key", seed);
}

DIFF_TEST(PropertySetKeyIO_Write, 0xb42750)
{
    svcfx::AllocatorScope allocators;
    const propfx::ImageHeap heap;
    const auto original = ctx.Original<WriteFn>(0xb42750);
    for (uint32_t seed = 1; seed <= 1500; ++seed)
        svcfx::Same(ctx, RunWrite(original, seed), RunWrite(&WriteResourceKeyToPropertySet, seed), "write key", seed);
}
