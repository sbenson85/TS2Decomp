// nTSSG::cMaterialNameParts (lane 261115a, scenegraph LT3b2). See the header.
#include "sg/cMaterialNameParts.h"

#include "gz/cIGZString.h"
#include "rz/cRZIniFile.h"              // cRZIniStringHelpers::SplitOff
#include "sg/cLotImposterDesignModes.h" // StripLod

#include <cstring>

namespace nTSSG {

namespace {

constexpr char kSeparator[] = "_"; // 0xdbde90

// The original's inline string emptying: size 0 and a terminator at the start (the buffer kept).
void Empty(cRZString &s) { s.mString.clear(); }

} // namespace

// 0x3ac2a0. The parts first (an empty cRZString each, 0x144f5b), then the name's text (its slot 5) parsed; when the
// parse throws the parts are destroyed (the constructor's unwind state).
cMaterialNameParts *cMaterialNameParts::Construct(const cIGZString *name)
{
    for (cRZString &part : mParts) part.Construct();
    try {
        Parse(name->ToChar());
    } catch (...) {
        Destruct();
        throw;
    }
    return this;
}

// 0x3ac300: the same from a C string.
cMaterialNameParts *cMaterialNameParts::Construct(const char *name)
{
    for (cRZString &part : mParts) part.Construct();
    try {
        Parse(name);
    } catch (...) {
        Destruct();
        throw;
    }
    return this;
}

void cMaterialNameParts::Destruct()
{
    for (uint32_t i = kPartCount; i-- != 0;) mParts[i].Destruct();
}

// 0x3ac360.
void cMaterialNameParts::Clear()
{
    for (cRZString &part : mParts) Empty(part);
}

// 0x3ac3c0: the level-of-detail tags out of the base and the qualifier.
int32_t cMaterialNameParts::StripLods()
{
    StripLod(mParts[0].AsInterface());
    return StripLod(mParts[1].AsInterface());
}

// 0x3ac3e0: `out` is built empty (its vtable, refcount 0); a valid name gives part 0, then each later non-empty part
// after a '_'. An invalid one leaves `out` empty.
cRZString *cMaterialNameParts::Join(cRZString *out) const
{
    out->Construct();
    if (IsValid()) {
        if (&out->mString != &mParts[0].mString) out->mString.assign(mParts[0].mString.data(), mParts[0].mString.size());
        for (uint32_t i = 1; i < kPartCount; ++i) {
            const std::string &part = mParts[i].mString;
            if (part.size() == 0) continue;
            out->mString.append(kSeparator, 1);
            out->mString.append(part.data(), part.size());
        }
    }
    return out;
}

// 0x3ac4c0.
cRZString *cMaterialNameParts::Part(uint32_t index) { return &mParts[index]; }

// 0x3ac4d0.
bool cMaterialNameParts::IsValid() const { return mParts[0].mString.size() != 0 && mParts[2].mString.size() != 0; }

// 0x3ac540: the parts emptied, then up to four pieces split off the name at '_' (SplitOff 0x1ad555 on a copy). A piece
// that comes back empty (no '_' left, or a '_' first) takes the whole remainder, which ends the split. A name with only
// parts 0 and 1 has its second part moved to 2. An invalid result empties the parts again.
bool cMaterialNameParts::Parse(const char *name)
{
    Clear();
    if (name == nullptr) return false;
    StringLocal restLocal(name);
    cRZString &rest = restLocal.s;
    for (uint32_t i = 0; i < kPartCount; ++i) {
        if (rest.mString.size() == 0) break;
        StringLocal pieceLocal(
            [&](cRZString *raw) { reinterpret_cast<cRZIniStringHelpers *>(&rest)->SplitOff(raw, kSeparator); }, 0);
        cRZString &piece = pieceLocal.s;
        if (piece.mString.size() == 0) {
            piece.mString.assign(rest.mString.data(), rest.mString.size());
            Empty(rest);
        }
        if (&mParts[i].mString != &piece.mString)
            mParts[i].mString.assign(piece.mString.data(), piece.mString.size());
    }
    if (mParts[0].mString.size() != 0 && mParts[1].mString.size() != 0 && mParts[2].mString.size() == 0) {
        mParts[2].mString.assign(mParts[1].mString.data(), mParts[1].mString.size());
        Empty(mParts[1]);
    }
    bool valid;
    if (IsValid()) {
        valid = true;
    } else {
        Clear();
        valid = false;
    }
    return valid;
}

// 0x3ac840: parts 0 and 2 take only a non-empty text (true when the part is not empty after); parts 1 and 3 take any
// text, and a null one empties them (true). An index past 3 is refused.
bool cMaterialNameParts::SetPart(uint32_t index, const char *text)
{
    if (index > 3) return false;
    std::string &part = mParts[index].mString;
    if (index == 0 || index == 2) {
        if (text != nullptr && std::strlen(text) != 0) part.assign(text, std::strlen(text));
        return part.size() != 0;
    }
    if (text != nullptr) part.assign(text, std::strlen(text));
    else part.clear();
    return true;
}

// 0x3ac900: `suffix` appended to part 0, and to part 1 when it is not empty (each through a copy and SetPart).
// ORIGINAL-BUG: the test is inverted: a valid name (parts 0 and 2 set) is refused (false) and only an invalid one gets
// the suffix. The season manager's slot 8 calls it after StripLods, so its season tags reach the name only when that
// emptied the base (a base of nothing but season tags, "SWX" and two more), and then become the base.
bool cMaterialNameParts::AppendSuffix(const cIGZString *suffix)
{
    if (IsValid()) return false;
    StringLocal base(*Part(0), 0, 0xffffffffu);
    base->Append(*suffix);
    bool done;
    if (!SetPart(0, base->Data())) {
        done = false;
    } else {
        cRZString *const qualifier = Part(1);
        if (qualifier->mString.size() == 0) {
            done = true;
        } else {
            StringLocal more(*qualifier, 0, 0xffffffffu);
            more->Append(*suffix);
            done = SetPart(1, more->Data());
        }
    }
    return done;
}

} // namespace nTSSG
