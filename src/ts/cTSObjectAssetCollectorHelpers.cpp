// The helpers cTSObjectAssetCollector's members share (see the header). RVAs are 1.18.0.187.
#include "app/AppInit.h" // GetAppOptionText
#include "app/AppServices2.h" // DirectoryExists
#include "gz/cGZXmlWriter.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZCmdLine.h" // cRZStringVector
#include "rz/cRZFile.h"
#include "rz/cRZFileName.h"
#include "rz/cRZIniFile.h" // SplitOff
#include "sg/LocomotableWalkStyle.h"
#include "sg/SgSystemService.h"
#include "ts/cEdithObjectDefinition.h"
#include "ts/cTSContentRegistry.h" // ContentKey
#include "ts/cTSObjectAssetCollector.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSString.h"

#include <cstring>

namespace object_assets {

namespace {

// The actors an interaction's animation is made for: a letter for the kind of Sim, then the lead's 2 or the other's dash.
constexpr const char *kLeadActors[] = {"k2", "f2", "w2", "d2", "b2", "p2", "c2", "t2", "a2", "e2"};
constexpr const char *kOtherActors[] = {"k-", "f-", "w-", "d-", "b-", "p-", "c-", "t-", "a-", "e-"};

// The drive and directory of a path.
cRZString DirectoryOf(const char *path)
{
    cRZFileName name{cRZString(path)};
    return DrivePathOf(&name);
}

bool IsSlash(char c) { return c == '/' || c == '\\'; }

// The kinds of walkers with animations of their own: what the names start with, and the age part tried instead.
struct Walkers {
    const char *mPrefix;
    const char *mGender;
    const char *mAge;
};
constexpr Walkers kWalkers[] = {
    {"e-", "female-", "a-"}, {"e-", "male-", "a-"}, {"a-", "female-", ""}, {"a-", "male-", ""},
    {"t-", "female-", "a-"}, {"t-", "male-", "a-"}, {"c-", "", ""},        {"p-", "", ""},
};
constexpr const char *kGaits[] = {"walk", "run"}; // what a toddler's ("p-") names have too

void AddNameUpToParenthesis(cRZString name, NameSet *set)
{
    CutAtParenthesis(&name);
    if (!name.IsEmpty()) set->insert(name);
}

} // namespace

cRZString WithSuffix(const cRZString &name, const char *suffix)
{
    cRZString full(name);
    if (!rzstring::EndsWith(full, suffix, static_cast<uint32_t>(std::strlen(suffix)), true)) full += suffix;
    return full;
}

cGZPersistResourceKey KeyOfName(const cRZString &name, uint32_t type)
{
    StringKeyParser::Result key;
    StringKeyParser::ParseKey(&key, name.ToChar(), type, nullptr);
    return {key.value, key.id, key.hash24, key.crc32};
}

cRZString FullPathOf(cRZFileName *path)
{
    constexpr uint32_t kAllParts = 0xf;
    path->Assemble(kAllParts);
    return path->mFull;
}

cRZString DrivePathOf(cRZFileName *path)
{
    constexpr uint32_t kDriveAndDirectory = 3;
    path->Assemble(kDriveAndDirectory);
    return path->mFull;
}

// 0x270850 (349 B).
void __cdecl JigAnimationName(const cRZString *animation, cRZString *out)
{
    out->mString = animation->mString + "-iktransjig";
}

// 0x380cc0 (25 B).
void __cdecl AddListedKey(const cIGZString *key, const cIGZString *, void *set)
{
    static_cast<NameSet *>(set)->insert(cRZString(*key));
}

// 0x380d70 (25 B).
void __cdecl AddListedValue(const cIGZString *, const cIGZString *value, void *set)
{
    static_cast<NameSet *>(set)->insert(cRZString(*value));
}

// 0x380ce0 (129 B).
void __cdecl AddIdentifier(const cIGZString *key, const cIGZString *value, void *identifiers)
{
    (*static_cast<IdentifierMap *>(identifiers))[InternIdentifier(key->ToChar())] = InternIdentifier(value->ToChar());
}

// 0x385160 (38 B).
void __cdecl CopyListedValue(const cIGZString *, const cIGZString *value, void *text)
{
    static_cast<cRZString *>(text)->mString = cRZString(*value).mString;
}

// 0x387310 (873 B).
void __cdecl AddNameLists(const std::vector<cRZString> *lists, NameSet *set)
{
    constexpr char kComma[] = ",";
    for (const cRZString &list : *lists) {
        cRZString rest(list);
        while (rest.Find(kComma, 0, true) != -1) {
            cRZString name;
            rzini::SplitOff(rest, kComma, name);
            AddNameUpToParenthesis(name, set);
        }
        AddNameUpToParenthesis(rest, set);
    }
}

// 0x284a10 (1090 B).
void __cdecl AppendWalkAnimationNames(uint32_t group, std::vector<cRZString> *names, nGZSceneDBAnim::cILocoSet *set)
{
    constexpr uint16_t kWalkStyleTable = 0x84, kStylesPerGait = 3;
    constexpr uint8_t kLoadFlags = 1;
    for (const Walkers &walkers : kWalkers) {
        uint16_t entry = 1;
        for (const char *const gait : kGaits) {
            const char *const suffix = walkers.mPrefix[0] == 'p' ? gait : "";
            for (uint16_t style = 0; style < kStylesPerGait; ++style, ++entry) {
                cTSString spec;
                spec.Construct(kWalkStyleTable, entry, group, kLoadFlags, cTSString::kStringTableType);
                if (spec.mString.IsEmpty()) continue;
                // The callee's own type for a vector of strings has the same layout.
                nTSSG::cLocomotableWalkStyleBodies::ParseWalkStyle(nTSSG::GetCachedStateService(), set, spec.mString.ToChar(),
                                                                   walkers.mPrefix, walkers.mGender, walkers.mAge, suffix,
                                                                   reinterpret_cast<cRZStringVector *>(names));
            }
        }
    }
}

// 0x3831f0 (694 B).
void __cdecl GuidDigits(cRZString *guid, cRZString *digits)
{
    constexpr uint32_t kDigits = 32;
    cRZString undashed, unopened, bare;
    RemoveText(guid, "-", &undashed);
    RemoveText(&undashed, "{", &unopened);
    RemoveText(&unopened, "}", &bare);
    digits->mString = bare.mString;
    if (digits->Strlen() > kDigits) digits->mString.erase(0, digits->Strlen() - kDigits);
    if (digits->Strlen() < kDigits) {
        // ORIGINAL-BUG: 0x38338e: meant to pad with zeros, but formats the text's address, not its value.
        cRZString filled;
        filled.Sprintf("%032x", digits->ToChar());
        digits->mString = filled.mString;
    }
}

// 0x3849c0 (395 B).
void __cdecl AppendInteractionAnimationNames(const cRZString *baseName, std::vector<cRZString> *names)
{
    for (const char *lead : kLeadActors) {
        for (const char *other : kOtherActors) {
            cRZString name(lead);
            name += other;
            name.mString += baseName->mString;
            names->push_back(name);
        }
    }
}

// 0x386520 (341 B).
void __cdecl AddNames(const std::vector<cRZString> *names, NameSet *set)
{
    for (const cRZString &name : *names) set->insert(name);
}

// 0x384df0 (866 B).
uint32_t __cdecl SoundTypeOf(const cRZString *extension)
{
    cRZString lower(*extension);
    rzstring::LowerCase(lower);
    if (lower.mString == ".xml" || lower.mString == ".bin") return kTrackSettingsType;
    if (lower.mString == ".hls") return kHitListType;
    return kSoundType;
}

// 0x385570 (509 B).
bool __cdecl MakeTempPath(cRZString *path)
{
    constexpr int32_t kNames = 2000;
    cRZString directory;
    appinit::GetAppOptionText(kPackDirectoryOption, &directory, 1, 0, -1);
    cRZString name;
    for (int32_t i = 1; i < kNames; ++i) {
        name.Sprintf("_temp_%d", i);
        path->mString = directory.mString + name.mString;
        if (!cRZFile::PathExists(*path)) return true;
    }
    return false;
}

// 0x389350 (246 B).
void __cdecl RemoveText(cRZString *text, const char *what, cRZString *out)
{
    out->mString.clear();
    while (text->Find(what, 0, true) != -1) {
        cRZString before;
        rzini::SplitOff(*text, what, before);
        out->mString += before.mString;
    }
    out->mString += text->mString;
}

// 0x389450 (358 B).
void __cdecl RemoveNames(const std::vector<cRZString> *names, NameSet *set)
{
    for (const cRZString &name : *names) set->erase(name);
}

// 0x3895c0 (38 B).
void __cdecl CutAtParenthesis(cIGZString *text)
{
    const int32_t parenthesis = text->Find("(", 0, true);
    if (parenthesis != -1) text->Erase(static_cast<uint32_t>(parenthesis), 0xffffffff);
}

// 0x389810 (22 B).
nGZSceneGraph::OwnedCell __cdecl InternIdentifier(const char *text)
{
    nGZSceneGraph::OwnedCell identifier;
    identifier.cell.Open(text, true);
    return identifier;
}

// 0x389830 (30 B).
uint32_t __cdecl GroupOf(cITSObjectSelector *selector)
{
    if (!selector) return 0;
    cITSObjectFileRef *const file = selector->GetSourceFileRef();
    return file ? file->GetGroup() : 0;
}

// 0x1c858d (48 B).
bool __fastcall IsExistingDirectory(cRZFileName *path)
{
    cRZString full = FullPathOf(path);
    return as2::DirectoryExists(&full);
}

// 0x1c85f3 (24 B).
bool __fastcall IsExistingPath(cRZFileName *path)
{
    return path->IsAbsoluteFile() ? path->Exists() : IsExistingDirectory(path);
}

// 0x389850 (711 B).
cRZString __cdecl ResolvePath(const char *path, const char *base, bool asDirectory)
{
    cRZString resolved(path);
    if (path[0] == '\0')
        resolved = base;
    else if (path[1] == ':')
        ; // has its drive
    else if (IsSlash(path[0]))
        resolved.mString.insert(0, DirectoryOf(base).mString);
    else if (path[0] == '.')
        resolved.mString = DirectoryOf(base).mString + (path + 1);
    else
        resolved.mString.insert(0, base);

    if (asDirectory) {
        if (rzstring::EndsWith(resolved, "\\.", 2, true) || rzstring::EndsWith(resolved, "/.", 2, true)) resolved.mString.pop_back();
        if (!resolved.IsEmpty() && !IsSlash(resolved.mString.back())) resolved += "/";
    }
    return resolved;
}

// 0x38b3d0 (179 B).
void __cdecl WriteField(cIGZXmlWriter *writer, ifaces::cITSObjectDefinition *definition, uint32_t field, const char *element)
{
    int32_t value = 0;
    if (!definition->TryGetField(field, &value)) return;
    writer->StartElement(element);
    cRZString text;
    text.Sprintf("%d", value);
    writer->Text(text.ToChar());
    writer->EndElement(element);
}

// 0xb5a360 (79 B).
bool __cdecl FormatContentKey(const ContentKey *key, cIGZString *out, bool bare)
{
    out->Sprintf(bare ? "%08x%08x%08x%08x" : "%08x%08x%08x%08x.sims", key->mWords[0], key->mWords[1], key->mWords[2], key->mWords[3]);
    return true;
}

} // namespace object_assets

// 0xb5a340 (20 B).
bool ContentKey::Format(cIGZString *out, bool bare) const
{
    return object_assets::FormatContentKey(this, out, bare);
}
