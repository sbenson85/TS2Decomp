#pragma once
// nTSSG::cSeasonManager (lane 261113i, scenegraph LT3b): which seasonal variant of a model's textures and effects the
// world shows. A cRZUnknown (vtable 0xdb93c0, count +4) with the season manager interface cISeasonManager (0x124e335c)
// at +8 (vtable 0xdb93dc, 10 slots), and a table at +0xc from a texture's base name to two words of bits, one bit per
// season (spring 0, summer 1, autumn 2, winter 3): whether the season's variant exists, and whether that is known yet.
// 0x2c bytes. The game builds it only through the COM director's factory 0x3362c0 (class 0xf24e3352); cTSSGSystem keeps
// it at +0xf4 (Init through slot 3, Shutdown through slot 4 at shutdown).
//
// Standalone shape (docs/standalone-shape.md): the constructor 0x3358e0 and the factory 0x3362c0 are hooked; the slots
// are reached only through our vtables, so they are in effect through callers. The table's code (operator[] 0x335b40,
// the destructor 0x1d91e0, std::fill 0x15b5e0) is the game's std::unordered_map instantiation: ours is our toolchain's
// map of the same node.
#include "rz/RZUnknownBase.h"
#include "rz/nGZLog.h" // LogString, LogStringHash, LogStringEq

#include <cstddef>
#include <cstdint>
#include <unordered_map>

class cIGZString;

namespace nTSSG {

struct cDesignModes; // src/sg/cLotImposterDesignModes.h

// The value of a table entry (+0x28 in its 0x2c-byte node): a bit per season (1 << season).
struct SeasonFlags {
    uint16_t on;    // the season's variant exists
    uint16_t known; // the season has been looked up
};
static_assert(sizeof(SeasonFlags) == 4);

// The key is a cRZString hashed with HashChars over its text and compared as std::string, the log tables' key.
using SeasonVariantMap = std::unordered_map<nGZLog::LogString, SeasonFlags, nGZLog::LogStringHash, nGZLog::LogStringEq>;
static_assert(sizeof(SeasonVariantMap) == 0x20);

// The season manager interface (0x124e335c). The names of slots 5-9 are ours.
class cISeasonManager : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x124e335c;

    virtual bool Init() = 0;     // 3 (folded 0x144910: true)
    virtual bool Shutdown() = 0; // 4 0x337400
    // 5 0x335e50 (ret 12): the object's seasonal look for the model `name` (weather null: the game's): its model swapped
    // to the season's variant (with its design modes) when that differs from the current one, and the "SWX00" texture
    // set when the scene graph has one. False without an object, weather or model, or for an empty name; else true, or
    // the swap's answer when the model was swapped.
    virtual bool ApplySeason(void *object, cIGZString *name, void *weather) = 0;
    // 6 0x336130 (ret 8): ApplySeason with the object's own model name.
    virtual bool ApplySeasonToObject(void *object, void *weather) = 0;
    // 7 0x336ad0 (ret 16): `variant` made the season's variant of the texture `base` ("SWX0n" tags, n the season + 1, or
    // 5 / 6 for snow) when the scene graph has that model; true when it was. The answers are kept in the table.
    virtual bool SelectSeasonVariant(cIGZString *base, cIGZString *variant, void *weather, uint8_t apply) = 0;
    // 8 0x336360 (ret 12): `out` made the season's variant of the material `name` (weather null: the game's): the name
    // split into parts (nTSSG::cMaterialNameParts), its season tags ("SWX" and two more) stripped, joined; in winter
    // with snow the snow
    // variants first, then the season's; an unknown variant is asked of the material manager once (IsAvailable) and
    // the answer kept in the table. True when a variant was chosen; false for an invalid name or without weather
    // (`out` untouched then).
    virtual bool SelectMaterialVariant(cIGZString *name, cIGZString *out, void *weather) = 0;
    // 9 0x337450: the effects manager's season and weather bits set from the game's weather.
    virtual void UpdateSeasonEffects() = 0;
};

class cSeasonManager : public rz::cRZUnknown, public cISeasonManager {
public:
    static constexpr uint32_t kSize = 0x2c;
    static constexpr uint32_t kClassId = 0xf24e3352; // the COM director's class (factory 0x3362c0)

    // 0x3358e0: an empty table (one bucket list of 8).
    cSeasonManager() = default;
    // 0x335b20 (deleting 0x335cc0, slot 3): the table, then the cRZUnknown base.
    ~cSeasonManager() override = default;

    // 0x3373b0: null `out` answers false; the interface answers the +8 face, counted; anything else is cRZUnknown's.
    bool QueryInterface(uint32_t iid, void **out) override;
    uint32_t AddRef() override { return rz::cRZUnknown::AddRef(); }
    uint32_t Release() override { return rz::cRZUnknown::Release(); }

    bool Init() override { return true; } // 3 (folded 0x144910)
    bool Shutdown() override;              // 4 0x337400
    bool ApplySeason(void *object, cIGZString *name, void *weather) override;
    bool ApplySeasonToObject(void *object, void *weather) override;
    bool SelectSeasonVariant(cIGZString *base, cIGZString *variant, void *weather, uint8_t apply) override;
    bool SelectMaterialVariant(cIGZString *name, cIGZString *out, void *weather) override;
    void UpdateSeasonEffects() override;

    // 0x336200 (__cdecl, called only by UpdateSeasonEffects): the effects manager's season bits cleared, summer's set.
    static __declspec(noinline) void ClearSeasonEffects();
    // 0x336330 (__thiscall on the flags, ret 4; the mask a pushed word, read as 16 bits): 2 when the masked season has
    // not been looked up, else whether its variant exists (1 / 0). Hooked: the image has no other caller left than
    // slot 8 0x336360, now ours too.
    static __declspec(noinline) int TestSeason(const SeasonFlags &flags, uint16_t mask);
    // 0x337380 (__cdecl): `tag` inserted into `variant` before its first "lod90", or appended without one.
    static __declspec(noinline) void AddSeasonTag(cIGZString *variant, const cIGZString &tag);
    // 0x337290 (__cdecl): `variant` made `key` with "SWX0<season + 1>" inserted before the key's first "lod90", or
    // appended without one.
    static __declspec(noinline) void AddSeasonNumberTag(const cIGZString *key, uint32_t season, cIGZString *variant);
    // 0x336fc0 (__thiscall on the manager, ret 8; called only by ApplySeason): `out` made the key of `name` (as
    // SelectSeasonVariant's) with "SWX00" appended when the scene graph has that model (bit 0x40 of the key's entry,
    // looked up once and kept); true when it has. Found missing on the lookup, `out` is emptied; known missing, it is
    // left the key.
    __declspec(noinline) bool SelectSwx00Variant(cIGZString *name, cIGZString *out);
    // 0x335ce0 (__cdecl; called only by ApplySeason): with design modes and a model name (the object's slot 124), a copy
    // of the modes named for the model (SetName, the tags kept) and rewritten for its level of detail, then each mode
    // handed to the object (slot 104: material, subset, 1) in key order.
    static __declspec(noinline) void ApplyDesignModes(void *object, const cDesignModes *modes);
    // 0x335740 (__thiscall on raw memory, ret 4; called only by ApplyDesignModes): the cDesignModes copy constructor
    // (the tag, the name, then the map: head, nodes, size). cDesignModes keeps its copy deleted; this is the one copy.
    static __declspec(noinline) cDesignModes *CopyDesignModes(void *memory, const cDesignModes &modes);

    cSeasonManager(const cSeasonManager &) = delete;
    cSeasonManager &operator=(const cSeasonManager &) = delete;

    SeasonVariantMap mVariants; // +0xc texture base name -> season bits
};
static_assert(sizeof(cSeasonManager) == cSeasonManager::kSize);
static_assert(offsetof(cSeasonManager, mVariants) == 0xc);

// The hooks' entry points (src/hook/tables/cSeasonManager.cpp): original calling convention, our bodies.
struct cSeasonManagerAdapters {
    using Self = cSeasonManager;
    // 0x3358e0 (__thiscall on the 0x2c-byte block): our object built there.
    static Self *__fastcall Construct(Self *memory, void *);
    // 0x3362c0 (__cdecl): a new object, as its +8 interface (null when the allocation fails).
    static cISeasonManager *__cdecl Create();
    // 0x336330 (__thiscall on the flags, ret 4).
    static int __fastcall TestSeason(const SeasonFlags *flags, void *, uint16_t mask);
};

} // namespace nTSSG
