#pragma once
// Helpers and registrations called by cTSSGSystem (RVAs 1.18.0.187; lane 261213o):
// - cPackedResourceParserSource (0xb3a7c0)
// - RegisterMaterialSettingsProperties (0xb3bbd0)
// - RegisterCheatIfTestingEnabled (0xb39640) and RegisterTSSGCheats (0x3a18b0)
// - RegisterUserLightCommand (0x3a5de0) and UnregisterUserLightCommand (0x3a65a0)
// - RegisterEffectsExpressionFunctions (0x253ec0) and RegisterMaterialParserExtensions (0x253f80)
// - DumpAnimTrackRecordsToString (0x274a50)
#include "gz/CommandBase.h"
#include "gz/ExpressionFunctionBase.h"
#include "gz/cFileSource.h"
#include "rz/cRZRefCount.h"
#include "ts/cCheatCommand.h"

#include <cstdint>

class cIGZString;
struct cGZPersistResourceKey;

namespace nTSCommon {

// 0xb3a7c0 (__thiscall, ret 4): parser source backed by packed resources of type `mResourceType`.
// Layout (0x10 bytes): +0 cIParserSource (vtable 0xe83b1c), +4 cRZRefCount (vtable 0xe83b40), +0xc mResourceType.
class cPackedResourceParserSource : public nGZCommandParser::cIParserSource, public rz::cRZRefCount {
public:
    static constexpr uint32_t kInterfaceId = 0x4d8241bd;

    explicit cPackedResourceParserSource(uint32_t resourceType);
    ~cPackedResourceParserSource() override = default;

    bool QueryInterface(uint32_t riid, void **out) override;
    uint32_t AddRef() override;
    uint32_t Release() override;
    bool AcceptsPath(const char *path) override;
    bool Exists(const char *path) override;
    bool ReadFile(const char *path, nGZCommandParser::FileData *out) override;
    void ResolvePath(const char *path, const char *relativeTo, cIGZString *out) override;
    bool CanonicalPath(const char *path, cIGZString *out) override;

    uint32_t mResourceType; // +0x0c

private:
    friend struct cPackedResourceParserSourceAdapters;

    // 0xb3a8c0 (__thiscall, the key through a hidden pointer, ret 8)
    __declspec(noinline) cGZPersistResourceKey MakeKey(const char *path) const;
};
static_assert(sizeof(cPackedResourceParserSource) == 0x10);

// The hooked bodies (__fastcall: the object in ecx). The destructor 0xb3a800 and the deleting destructor 0xb3a820
// (vtable slot 0) run on the game's objects too, so they are named here rather than reached through the vtable.
struct cPackedResourceParserSourceAdapters {
    static __declspec(noinline) cPackedResourceParserSource *__fastcall Construct(void *memory, void *,
                                                                                  uint32_t resourceType);
    static void __fastcall Destructor(cPackedResourceParserSource *self, void *);
    static cPackedResourceParserSource *__fastcall DeletingDestructor(cPackedResourceParserSource *self, void *,
                                                                      uint32_t flags);
    static bool __fastcall AcceptsPath(cPackedResourceParserSource *self, void *, const char *path);
    static bool __fastcall Exists(cPackedResourceParserSource *self, void *, const char *path);
    static bool __fastcall ReadFile(cPackedResourceParserSource *self, void *, const char *path,
                                    nGZCommandParser::FileData *out);
    static void __fastcall ResolvePath(cPackedResourceParserSource *self, void *, const char *path,
                                       const char *relativeTo, cIGZString *out);
    static cGZPersistResourceKey *__fastcall MakeKey(const cPackedResourceParserSource *self, void *,
                                                     cGZPersistResourceKey *out, const char *path);
};

} // namespace nTSCommon

extern "C" const uint8_t cPackedResourceParserSource_Constructor;

namespace nTSSG {

// Expression functions registered by RegisterEffectsExpressionFunctions (0x253ec0) and
// RegisterMaterialParserExtensions (0x253f80).
class cNeighborhoodTypeFunction : public gzexpr::cFunctionT {
public:
    gzexpr::Value Evaluate(const char **cursor, void *parser) override; // 0x247880
    const char *GetHelp() override;                                     // 0x2490f0
    const char *GetName() override;                                     // 0x24be60
};

class cIsInNeighborhoodFunction : public gzexpr::cFunctionT {
public:
    gzexpr::Value Evaluate(const char **cursor, void *parser) override; // 0x247820
    const char *GetHelp() override;                                     // 0x2490e0
    const char *GetName() override;                                     // 0x24be50
};

class cHasSnowFunction : public gzexpr::cFunctionT {
public:
    gzexpr::Value Evaluate(const char **cursor, void *parser) override; // 0x247680
    const char *GetHelp() override;                                     // 0x2490c0
    const char *GetName() override;                                     // 0x24be30
};

class cSeasonEnumFunction : public gzexpr::cFunctionT {
public:
    gzexpr::Value Evaluate(const char **cursor, void *parser) override; // 0x2478f0
    const char *GetHelp() override;                                     // 0x249100
    const char *GetName() override;                                     // 0x24be70
};

class cHasHailFunction : public gzexpr::cFunctionT {
public:
    gzexpr::Value Evaluate(const char **cursor, void *parser) override; // 0x2474e0
    const char *GetHelp() override;                                     // 0x2490a0
    const char *GetName() override;                                     // 0x24be10
};

class cHasRainFunction : public gzexpr::cFunctionT {
public:
    gzexpr::Value Evaluate(const char **cursor, void *parser) override; // 0x2475b0
    const char *GetHelp() override;                                     // 0x2490b0
    const char *GetName() override;                                     // 0x24be20
};

class cFrozenPondFunction : public gzexpr::cFunctionT {
public:
    gzexpr::Value Evaluate(const char **cursor, void *parser) override; // 0x247420
    const char *GetHelp() override;                                     // 0x249090
    const char *GetName() override;                                     // 0x24be00
};

class cIsCloudyFunction : public gzexpr::cFunctionT {
public:
    gzexpr::Value Evaluate(const char **cursor, void *parser) override; // 0x247750
    const char *GetHelp() override;                                     // 0x2490d0
    const char *GetName() override;                                     // 0x24be40
};

// Material parser commands registered by RegisterMaterialParserExtensions (0x253f80) and
// RegisterUserLightCommand (0x3a5de0).
class cEdithShapeColorCommand : public gzcmd::cCommandT {
public:
    using gzcmd::cCommandT::SetContext;                              // 3: 0x24c810 (inherited from cCommandT)
    void Execute(nGZCommandParser::cIArguments *arguments) override; // 4: 0x24a140
    const char *GetName() override;                                  // 5: 0x24bdf0
    ~cEdithShapeColorCommand() override = default;                   // 9: 0x247a60 (deleting dtor)
};

class cUserLightCommand : public gzcmd::cCommandT {
public:
    using gzcmd::cCommandT::SetContext;                              // 3: 0x24c810 (inherited from cCommandT)
    void Execute(nGZCommandParser::cIArguments *arguments) override; // 4: 0x3a5460
    const char *GetName() override;                                  // 5: 0x3a5980
    ~cUserLightCommand() override = default;                         // 9: 0x247a60 (deleting dtor)
};

// Cheats registered by RegisterTSSGCheats (0x3a18b0).
class cDisplayAnimListCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *arguments) override; // 4: 0x3a08e0
    const char *GetName() override;                                  // 5: 0x3a1860
    ~cDisplayAnimListCheat() override = default;                     // 9: 0x3a0650 (shared deleting dtor)
    const char *GetDescription() override;                           // 10: 0x3a0690
};

class cStretchSkeletonCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *arguments) override; // 4: 0x3a16d0
    const char *GetName() override;                                  // 5: 0x3a18a0
    ~cStretchSkeletonCheat() override = default;                     // 9: 0x3a0650 (shared deleting dtor)
    const char *GetDescription() override;                           // 10: 0x3a06d0
};

class cDisplayAnimBillboardCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *arguments) override; // 4: 0x3a06e0
    const char *GetName() override;                                  // 5: 0x3a1850
    ~cDisplayAnimBillboardCheat() override = default;                // 9: 0x3a0650 (shared deleting dtor)
    const char *GetDescription() override;                           // 10: 0x3a0680
};

class cSlowMotionCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *arguments) override; // 4: 0x3a1540
    const char *GetName() override;                                  // 5: 0x3a1890
    ~cSlowMotionCheat() override = default;                          // 9: 0x3a0650 (shared deleting dtor)
    const char *GetDescription() override;                           // 10: 0x3a06c0
};

class cSetSimOverrideCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *arguments) override; // 4: 0x3a0ff0
    const char *GetName() override;                                  // 5: 0x3a1880
    ~cSetSimOverrideCheat() override = default;                      // 9: 0x3a0650 (shared deleting dtor)
    const char *GetDescription() override;                           // 10: 0x3a06b0
};

class cOverrideLotLightingState : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *arguments) override; // 4: 0x3a0ea0
    const char *GetName() override;                                  // 5: 0x3a1870
    ~cOverrideLotLightingState() override = default;                 // 9: 0x3a0650 (shared deleting dtor)
    const char *GetDescription() override;                           // 10: 0x3a06a0
};

// 0xb3bbd0 (__cdecl): acquires property set (0x0ac1887e / 0x4bb0d269) and calls 0xb3bc40(settings, propSet).
__declspec(noinline) void __cdecl RegisterMaterialSettingsProperties(void *settings);

// 0xb39640 (__cdecl): if property "testingCheatsEnabled" is true, registers `cheat` on cITSCheatSystem.
__declspec(noinline) void __cdecl RegisterCheatIfTestingEnabled(void *cheat);

// 0x3a18b0 (__cdecl): creates and registers the six TSSG cheats (three gated by testingCheatsEnabled).
__declspec(noinline) void __cdecl RegisterTSSGCheats();

// 0x3a5de0 (__cdecl): creates and registers cUserLightCommand on the material parser.
__declspec(noinline) void __cdecl RegisterUserLightCommand();

// 0x3a65a0 (__cdecl): unregisters "userLight" from the material parser.
__declspec(noinline) void __cdecl UnregisterUserLightCommand();

// 0x253ec0 (__cdecl): creates and registers cNeighborhoodTypeFunction on the effects manager's parser.
__declspec(noinline) void __cdecl RegisterEffectsExpressionFunctions();

// 0x253f80 (__cdecl): creates and registers the seven weather/neighborhood expression functions and
// cEdithShapeColorCommand on the material parser.
__declspec(noinline) void __cdecl RegisterMaterialParserExtensions();

// 0x274a50 (__cdecl): formats the animation track ring into `target` (the per-entry formatter 0x140fe0 is a no-op
// in the shipped build, so `target` receives "").
__declspec(noinline) void __cdecl DumpAnimTrackRecordsToString(cIGZString *target);

} // namespace nTSSG
