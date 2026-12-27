// Differential tests for the helpers of cTSObjectAssetCollector (src/ts/cTSObjectAssetCollectorHelpers.cpp): 0x270850, 0x380cc0,
// 0x380ce0, 0x380d70, 0x385160, 0x387310, 0x3831f0, 0x3849c0, 0x384df0, 0x385570, 0x386520, 0x389350, 0x389450, 0x3895c0, 0x389810, 0x389830, 0x389850, 0x38b3d0, 0xb5a340
// and 0xb5a360, each called at its RVA and at the address its hook gets, on the same drawn arguments and world
// (ts_object_asset_collector_fx.h and _save_fx.h).
//
// Narrowings:
// - 0x389850 (ResolvePath): never without a path or a base (the original takes the length of both unchecked, 0x3898a3 and
//   0x3899f0).
// - 0x38b3d0 (WriteField): a definition that has the field always writes its value (the original's variable shares the stack slot
//   of the definition argument, 0x38b3f6, so an unwritten one would print an address).
#include "ts_object_asset_collector_save_fx.h"

#include "ts/cTSContentRegistry.h"

using namespace oac_test;

namespace {

// A string either side built in raw storage: logged, then destroyed (by ours: the same bytes).
struct RawString {
    alignas(cRZString) uint8_t bytes[sizeof(cRZString)];
    RawString() { std::memset(bytes, 0x5e, sizeof(bytes)); }
    cRZString &Get() { return *reinterpret_cast<cRZString *>(bytes); }
};

// A text of up to `length` characters, half of them those the text functions look for.
std::string DrawText(std::mt19937 &rng, uint32_t length)
{
    std::string text;
    for (uint32_t n = rng() % (length + 1); n; --n) text += "-{}abcdef0123456789"[rng() % 2 ? rng() % 3 : 3 + rng() % 16];
    return text;
}

} // namespace

DIFF_TEST(ObjectAssets_JigAnimationName, 0x270850)
{
    Fixture fixture(ctx);
    fixture.Run("ObjectAssets_JigAnimationName", 60, [](Case &c, std::mt19937 &rng) {
        const cRZString animation(kNames[rng() % kNameCount]);
        cRZString jig("before");
        c.CallFree<void>(0x270850, reinterpret_cast<void *>(&JigAnimationName), &animation, &jig);
        DumpText(c.log, jig);
    });
}

DIFF_TEST(ObjectAssets_AddListedKey, 0x380cc0)
{
    Fixture fixture(ctx);
    uint32_t added = 0;
    fixture.Run("ObjectAssets_AddListedKey", 200, [&](Case &c, std::mt19937 &rng) {
        const cRZString key(kNames[rng() % kNameCount]), value("a value");
        const size_t before = c.collector->mEffectFiles.size();
        c.CallFree<void>(0x380cc0, reinterpret_cast<void *>(&AddListedKey), &key, &value, &c.collector->mEffectFiles);
        added += c.collector->mEffectFiles.size() > before;
    });
    fuzz::RequireOccurred(ctx, "a key added", added, 50);
}

DIFF_TEST(ObjectAssets_AddListedValue, 0x380d70)
{
    Fixture fixture(ctx);
    uint32_t added = 0;
    fixture.Run("ObjectAssets_AddListedValue", 200, [&](Case &c, std::mt19937 &rng) {
        const cRZString key("a key"), value(kNames[rng() % kNameCount]);
        const size_t before = c.collector->mPackages.size();
        c.CallFree<void>(0x380d70, reinterpret_cast<void *>(&AddListedValue), &key, &value, &c.collector->mPackages);
        added += c.collector->mPackages.size() > before;
    });
    fuzz::RequireOccurred(ctx, "a value added", added, 50);
}

// The pool's handle for a text here is 0x1000 and its length.
DIFF_TEST(ObjectAssets_AddIdentifier, 0x380ce0)
{
    Fixture fixture(ctx);
    uint32_t added = 0, replaced = 0;
    fixture.Run("ObjectAssets_AddIdentifier", 300, [&](Case &c, std::mt19937 &rng) {
        const cRZString key(kNames[rng() % kNameCount]), value(kPaths[rng() % 7]);
        IdentifierMap &identifiers = c.collector->mIdentifiers;
        if (rng() % 2) identifiers.emplace(nGZSceneGraph::OwnedCell(0x1000 + key.Strlen()), nGZSceneGraph::OwnedCell(0x3000));
        const size_t before = identifiers.size();
        c.CallFree<void>(0x380ce0, reinterpret_cast<void *>(&AddIdentifier), &key, &value, &identifiers);
        (identifiers.size() > before ? added : replaced) += 1;
    });
    fuzz::RequireOccurred(ctx, "an identifier added", added, 50);
    fuzz::RequireOccurred(ctx, "one replaced", replaced, 50);
}

DIFF_TEST(ObjectAssets_CopyListedValue, 0x385160)
{
    Fixture fixture(ctx);
    fixture.Run("ObjectAssets_CopyListedValue", 100, [&](Case &c, std::mt19937 &rng) {
        const cRZString key("a key"), value(kNames[rng() % kNameCount]);
        cRZString text("before");
        c.CallFree<void>(0x385160, reinterpret_cast<void *>(&CopyListedValue), &key, &value, &text);
        DumpText(c.log, text);
    });
}

DIFF_TEST(ObjectAssets_AddNameLists, 0x387310)
{
    Fixture fixture(ctx);
    const char *const texts[] = {"walk", "walk,run", " walk , run ,,\tsit", ",", "a_long_animation_name_here,b", "", "x,", "sit(80),stand(20)",
                                 "(nothing),(", "wave(1, 2),jump"};
    uint32_t several = 0;
    fixture.Run("ObjectAssets_AddNameLists", 1000, [&](Case &c, std::mt19937 &rng) {
        std::vector<cRZString> lists;
        for (uint32_t n = rng() % 4; n; --n) lists.emplace_back(texts[rng() % 10]);
        const size_t before = c.collector->mAnimationNames.size();
        c.CallFree<void>(0x387310, reinterpret_cast<void *>(&AddNameLists), &lists, &c.collector->mAnimationNames);
        for (const cRZString &list : lists) DumpText(c.log, list);
        several += c.collector->mAnimationNames.size() > before + 1;
    });
    fuzz::RequireOccurred(ctx, "several names", several, 100);
}

DIFF_TEST(ObjectAssets_RemoveText, 0x389350)
{
    Fixture fixture(ctx);
    uint32_t removed = 0;
    fixture.Run("ObjectAssets_RemoveText", 500, [&](Case &c, std::mt19937 &rng) {
        cRZString text(DrawText(rng, 40).c_str()), out("before");
        const char *const texts[] = {"-", "{", "ab", "not there"};
        const uint32_t length = text.Strlen();
        c.CallFree<void>(0x389350, reinterpret_cast<void *>(&RemoveText), &text, texts[rng() % 4], &out);
        DumpText(c.log, text);
        DumpText(c.log, out);
        removed += out.Strlen() + 1 < length;
    });
    fuzz::RequireOccurred(ctx, "several removed", removed, 100);
}

// A GUID of under 32 digits comes out as the text's address: each side's own is compared as one mark.
DIFF_TEST(ObjectAssets_GuidDigits, 0x3831f0)
{
    Fixture fixture(ctx);
    uint32_t whole = 0, longer = 0, shorter = 0;
    fixture.Run("ObjectAssets_GuidDigits", 1000, [&](Case &c, std::mt19937 &rng) {
        const std::string drawn = rng() % 3 ? DrawText(rng, 90) : "{01234567-89ab-cdef-0123-456789abcdef}";
        cRZString guid(drawn.c_str()), digits("before");
        digits.mString.reserve(200); // one address throughout
        c.CallFree<void>(0x3831f0, reinterpret_cast<void *>(&GuidDigits), &guid, &digits);
        uint32_t count = 0;
        for (const char letter : drawn) count += letter != '-' && letter != '{' && letter != '}';
        cRZString address;
        address.Sprintf("%032x", digits.ToChar());
        const bool isAddress = digits.mString == address.mString;
        c.log.push_back(isAddress);
        if (!isAddress) DumpText(c.log, digits);
        DumpText(c.log, guid);
        if (isAddress != (count < 32)) c.ctx.Fail("%u digits: an address %d", count, int(isAddress));
        (count == 32 ? whole : count > 32 ? longer : shorter) += 1;
    });
    fuzz::RequireOccurred(ctx, "32 digits", whole, 100);
    fuzz::RequireOccurred(ctx, "more", longer, 50);
    fuzz::RequireOccurred(ctx, "fewer", shorter, 100);
}

DIFF_TEST(ObjectAssets_SoundTypeOf, 0x384df0)
{
    Fixture fixture(ctx);
    const char *const extensions[] = {".xml", ".XML", ".bin", ".Bin", ".hls", ".HLS", ".xa", ".mp3", "", "xml", ".xmlx", ".hl", ".h"};
    fixture.Run("ObjectAssets_SoundTypeOf", 200, [&](Case &c, std::mt19937 &rng) {
        const cRZString extension(extensions[rng() % 13]);
        c.log.push_back(c.CallFree<uint32_t>(0x384df0, reinterpret_cast<void *>(&SoundTypeOf), &extension));
        DumpText(c.log, extension);
    });
}

DIFF_TEST(ObjectAssets_MakeTempPath, 0x385570)
{
    SaveFixture fixture(ctx);
    uint32_t free = 0, taken = 0;
    fixture.Run("ObjectAssets_MakeTempPath", 300, [&](Case &c, std::mt19937 &rng) {
        if (rng() % 30 == 0) gFilesExist = 10; // every name taken
        cRZString path("before");
        const uint32_t answer = c.CallFree<uint32_t>(0x385570, reinterpret_cast<void *>(&MakeTempPath), &path) & 0xff;
        c.log.push_back(answer);
        DumpText(c.log, path);
        free += answer && path.mString.find("_temp_1") == std::string::npos;
        taken += !answer;
    });
    fuzz::RequireOccurred(ctx, "a later name", free, 20);
    fuzz::RequireOccurred(ctx, "every name taken", taken);
}

DIFF_TEST(ObjectAssets_RemoveNames, 0x389450)
{
    Fixture fixture(ctx);
    uint32_t removed = 0;
    fixture.Run("ObjectAssets_RemoveNames", 500, [&](Case &c, std::mt19937 &rng) {
        std::vector<cRZString> list;
        for (uint32_t n = rng() % 5; n; --n) list.emplace_back(kNames[rng() % kNameCount]);
        const size_t before = c.collector->mAnimationNames.size();
        c.CallFree<void>(0x389450, reinterpret_cast<void *>(&RemoveNames), &list, &c.collector->mAnimationNames);
        removed += c.collector->mAnimationNames.size() < before;
    });
    fuzz::RequireOccurred(ctx, "names removed", removed, 50);
}

DIFF_TEST(ObjectAssets_InteractionAnimationNames, 0x3849c0)
{
    Fixture fixture(ctx);
    uint32_t names = 0;
    fixture.Run("ObjectAssets_InteractionAnimationNames", 60, [&](Case &c, std::mt19937 &rng) {
        const cRZString base(kNames[rng() % kNameCount]);
        std::vector<cRZString> list;
        if (rng() % 3 == 0) list.emplace_back("already there");
        const size_t before = list.size();
        c.CallFree<void>(0x3849c0, reinterpret_cast<void *>(&AppendInteractionAnimationNames), &base, &list);
        for (const cRZString &name : list) DumpText(c.log, name);
        names += uint32_t(list.size() - before);
    });
    fuzz::RequireOccurred(ctx, "a hundred names a call", names, 2 * 60 * 100);
}

DIFF_TEST(ObjectAssets_AddNames, 0x386520)
{
    Fixture fixture(ctx);
    uint32_t added = 0;
    fixture.Run("ObjectAssets_AddNames", 500, [&](Case &c, std::mt19937 &rng) {
        std::vector<cRZString> list;
        for (uint32_t n = rng() % 5; n; --n) list.emplace_back(kNames[rng() % kNameCount]);
        const size_t before = c.collector->mAnimationNames.size();
        c.CallFree<void>(0x386520, reinterpret_cast<void *>(&AddNames), &list, &c.collector->mAnimationNames);
        added += c.collector->mAnimationNames.size() > before;
    });
    fuzz::RequireOccurred(ctx, "names added", added, 50);
}

DIFF_TEST(ObjectAssets_CutAtParenthesis, 0x3895c0)
{
    Fixture fixture(ctx);
    const char *const texts[] = {"", "(", "name (comment)", "a name of over fifteen characters (one) (two)", "no parenthesis )", "x("};
    uint32_t cut = 0;
    fixture.Run("ObjectAssets_CutAtParenthesis", 60, [&](Case &c, std::mt19937 &rng) {
        cRZString text(texts[rng() % 6]);
        const uint32_t before = text.Strlen();
        c.CallFree<void>(0x3895c0, reinterpret_cast<void *>(&CutAtParenthesis), &text);
        DumpText(c.log, text);
        cut += text.Strlen() < before;
    });
    fuzz::RequireOccurred(ctx, "text cut", cut);
}

DIFF_TEST(ObjectAssets_InternIdentifier, 0x389810)
{
    Fixture fixture(ctx);
    fixture.Run("ObjectAssets_InternIdentifier", 40, [](Case &c, std::mt19937 &rng) {
        uint32_t cell = 0x5e5e5e5e;
        const void *const answer = c.CallFree<void *>(0x389810, reinterpret_cast<void *>(&InternIdentifier), &cell, kNames[rng() % kNameCount]);
        c.log.push_back(answer == &cell);
        c.log.push_back(cell);
    });
}

DIFF_TEST(ObjectAssets_GroupOf, 0x389830)
{
    Fixture fixture(ctx);
    uint32_t groups = 0;
    fixture.Run("ObjectAssets_GroupOf", 200, [&](Case &c, std::mt19937 &rng) {
        const uint32_t group = c.CallFree<uint32_t>(0x389830, reinterpret_cast<void *>(&GroupOf), rng() % 6 ? &M(mSelector0) : nullptr);
        c.log.push_back(group);
        groups += group != 0;
    });
    fuzz::RequireOccurred(ctx, "a group", groups);
}

DIFF_TEST(ObjectAssets_ResolvePath, 0x389850)
{
    Fixture fixture(ctx);
    const char *const paths[] = {"", "a", ":", "C:", "D:\\Elsewhere", "D:\\Elsewhere\\", "\\Sounds", "/Sounds/", "\\", "/", ".", ".\\Sounds",
                                 "..\\Sounds", "Sounds", "Sounds\\.", "Sounds/.", "Sounds\\", "Sounds/", "a rather long directory name\\and another",
                                 "Sounds.", "\\.", "./.", "x:\\."};
    const char *const bases[] = {"", "C:\\Game\\Objects\\", "C:\\Game\\objects.txt", "C:\\Game\\Objects\\a configuration file.txt", "D:", "Game/",
                                 "\\Game\\.", "/."};
    uint32_t slashes = 0;
    fixture.Run("ObjectAssets_ResolvePath", 1500, [&](Case &c, std::mt19937 &rng) {
        // Half the paths are drawn from what matters to the function.
        std::string path = paths[rng() % 23];
        if (rng() % 2) {
            path.clear();
            for (uint32_t n = rng() % 5; n; --n) path += "\\/.:aZ"[rng() % 6];
        }
        const char *const base = bases[rng() % 8];
        const bool asDirectory = rng() % 3 != 0;
        RawString out;
        const void *const answer = c.CallFree<void *>(0x389850, reinterpret_cast<void *>(&ResolvePath), out.bytes, path.c_str(), base,
                                                      fuzz::DirtyBool(asDirectory));
        c.log.push_back(answer == out.bytes);
        c.log.push_back(out.Get().mRefCount);
        DumpText(c.log, out.Get());
        slashes += asDirectory && !out.Get().mString.empty();
        out.Get().Destruct();
    });
    fuzz::RequireOccurred(ctx, "a directory", slashes, 100);
}

DIFF_TEST(ObjectAssets_WriteField, 0x38b3d0)
{
    Fixture fixture(ctx);
    fixture.Run("ObjectAssets_WriteField", 400, [](Case &c, std::mt19937 &rng) {
        c.CallFree<void>(0x38b3d0, reinterpret_cast<void *>(&WriteField), &M(mWriter), &M(mDefinition0), uint32_t(rng() % 0xd3),
                         rng() % 2 ? "price" : "a_long_element_name");
    });
}

DIFF_TEST(ObjectAssets_FormatContentKey, 0xb5a360)
{
    Fixture fixture(ctx);
    fixture.Run("ObjectAssets_FormatContentKey", 400, [](Case &c, std::mt19937 &rng) {
        const ContentKey key{{uint32_t(rng()), uint32_t(rng() % 3), uint32_t(rng()), 0xffffffff}};
        cRZString out("before");
        const bool bare = rng() % 2 != 0;
        const uint32_t answer = c.CallFree<uint32_t>(0xb5a360, reinterpret_cast<void *>(&FormatContentKey), &key, &out, fuzz::DirtyBool(bare));
        c.log.push_back(answer & 0xff);
        DumpText(c.log, out);
    });
}

DIFF_TEST(ObjectAssets_FormatContentKeyMember, 0xb5a340)
{
    Fixture fixture(ctx);
    fixture.Run("ObjectAssets_FormatContentKeyMember", 400, [](Case &c, std::mt19937 &rng) {
        const ContentKey key{{uint32_t(rng()), uint32_t(rng() % 3), uint32_t(rng()), 0xffffffff}};
        cRZString out("before");
        const bool bare = rng() % 2 != 0;
        using Member = uint32_t(__thiscall *)(const ContentKey *, cRZString *, uint32_t);
        const Member member = c.ours ? reinterpret_cast<Member>(MemberAddress<&ContentKey::Format>())
                                     : c.ctx.Original<Member>(0xb5a340);
        c.log.push_back(member(&key, &out, fuzz::DirtyBool(bare)) & 0xff);
        DumpText(c.log, out);
    });
}
