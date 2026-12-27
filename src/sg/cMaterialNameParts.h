#pragma once
// nTSSG::cMaterialNameParts (lane 261115a, scenegraph LT3b2): a texture or material name split at '_' into four
// cRZStrings (0x20 bytes each, 0x80 in all): the base (part 0), a qualifier (1), the kind (2) and the rest (3). Parse
// fills them from the name; the name is valid when parts 0 and 2 are not empty (a two-part name "a_b" moves its second
// part to 2). Join puts the non-empty parts back together with '_'. A local of nTSSG::cSeasonManager's +8 slot 8
// 0x336360 (season variants of a name), of cDesignModes::LoadFromObject 0x3f5b80 (slave materials), 0x261c30 and
// 0x7cb6eb. No vtable: the game builds it with the `eh vector constructor iterator` over the four strings and destroys
// it with the vector destructor (the parts last to first).
//
// Standalone shape: every member with a body of 5 bytes or more is hooked at its RVA (the image's own callers 0x261c30
// and 0x7cb6eb are not ours yet).
#include "rz/cRZString.h"

#include <cstdint>

class cIGZString;

namespace nTSSG {

class cMaterialNameParts {
public:
    static constexpr uint32_t kPartCount = 4;

    cMaterialNameParts() {}  // raw: Construct builds the parts
    ~cMaterialNameParts() {} // raw: Destruct destroys them
    cMaterialNameParts(const cMaterialNameParts &) = delete;
    cMaterialNameParts &operator=(const cMaterialNameParts &) = delete;

    cMaterialNameParts *Construct(const cIGZString *name); // 0x3ac2a0: the parts, then Parse(name's text)
    cMaterialNameParts *Construct(const char *name);       // 0x3ac300
    void Destruct();                                       // the vector destructor (inline in the callers): 3 .. 0
    void Clear();                                          // 0x3ac360: every part emptied (its buffer kept)
    int32_t StripLods();                                   // 0x3ac3c0: StripLod on parts 0 and 1 (the second's count): their "SWX??" tags erased
    cRZString *Join(cRZString *out) const;                 // 0x3ac3e0: builds `out` (raw memory) from the parts
    cRZString *Part(uint32_t index);                       // 0x3ac4c0 (no bound check)
    bool IsValid() const;                                  // 0x3ac4d0: parts 0 and 2 not empty
    bool Parse(const char *name);                          // 0x3ac540
    bool SetPart(uint32_t index, const char *text);        // 0x3ac840
    bool AppendSuffix(const cIGZString *suffix);           // 0x3ac900

    union {
        cRZString mParts[kPartCount];
    };
};
static_assert(sizeof(cMaterialNameParts) == 0x80, "four cRZStrings");

// A local cMaterialNameParts: built from a name, destroyed at the end of the scope.
class MaterialNameLocal {
public:
    explicit MaterialNameLocal(const cIGZString *name) { mParts.Construct(name); }
    explicit MaterialNameLocal(const char *name) { mParts.Construct(name); }
    ~MaterialNameLocal() { mParts.Destruct(); }
    MaterialNameLocal(const MaterialNameLocal &) = delete;
    MaterialNameLocal &operator=(const MaterialNameLocal &) = delete;
    cMaterialNameParts *operator->() { return &mParts; }
    cMaterialNameParts &operator*() { return mParts; }

private:
    cMaterialNameParts mParts;
};

// A local cRZString on raw memory, as the original's: built by one of cRZString's constructor bodies or by a helper
// that builds on raw memory (Join, SplitOff: `build` gets the raw string), destroyed (Destruct) at the end of the
// scope, as the original's unwind states do. A build that throws leaves nothing to destroy.
class StringLocal {
public:
    StringLocal() { s.Construct(); }
    explicit StringLocal(const char *text) { s.Construct(text); }
    StringLocal(const cRZString &other, uint32_t pos, uint32_t count) { s.Construct(other, pos, count); }
    template <class Build> explicit StringLocal(Build build, int /*built by a helper*/) { build(&s); }
    ~StringLocal() { s.Destruct(); }
    StringLocal(const StringLocal &) = delete;
    StringLocal &operator=(const StringLocal &) = delete;
    cRZString *operator->() { return &s; }
    cIGZString *I() { return s.AsInterface(); }

    union {
        cRZString s;
    };
};

} // namespace nTSSG
