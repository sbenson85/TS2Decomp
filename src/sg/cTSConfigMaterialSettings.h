#pragma once
// cTSConfigMaterialSettings (lane 261127h, row SG-MATMGR): the listener that carries the material settings of the
// options ("specHighlights", "useShaders", "bumpMapping" and the rest) from the property manager into the material
// parser. Init watches fourteen settings (each with its default); when one changes, the property manager sends this
// target a message whose type names the setting, and DoMessage calls that setting's setter, which sets or removes a
// material parser variable and then asks for the shaders to be parsed again ("reparseShaders" set to true in the
// settings).
//
// Standalone shape (docs/standalone-shape.md): our class with the game's layout. Its only maker, cTSSGSystem's
// ReadShaderOptions (0x24ebd0, ours), allocates 0xc bytes, runs our constructor (hooked over 0xb39920 as well) and
// calls our Init, so the destructors (0xb39950, 0xb39970) and DoMessage (0xb39990) are in effect through our vtables.
// Init, ReparseShaders and the thirteen setters are hooked.
//
// Layout (0xc bytes; vtables 0xe839ac (4 slots) and 0xe839c8 at +8 (the message target, 4 slots)):
//   +0 vtable, +4 reference count (cRZUnknown), +8 the message target face
// The class does not answer the message target's interface id: QueryInterface is cRZUnknown's (shared_vf_3bd910).
#include "gz/cIGZMessageTarget2.h"
#include "rz/RZUnknownBase.h"

#include <cstddef>
#include <cstdint>

class cTSConfigMaterialSettings : public rz::cRZUnknown, public cIGZMessageTarget2 {
public:
    static constexpr size_t kSize = 0xc;

    // The message types of the watched settings (the property manager sends the one a setting was watched with).
    static constexpr uint32_t kSpecHighlights = 0xebe85693;
    static constexpr uint32_t kUseShaders = 0xccd45018;
    static constexpr uint32_t kUsePS30 = 0x127a97ff;
    static constexpr uint32_t kRaiseLightSnowFF = 0xd2a8b9f0;
    static constexpr uint32_t kReduceBoneWeights = 0xebe8796d;
    static constexpr uint32_t kMorph = 0x0bf02f47;
    static constexpr uint32_t kVS2LoopsFunctional = 0xadd1a15b;
    static constexpr uint32_t kSimpleTerrain = 0xce0a7f94;
    static constexpr uint32_t kFlagSkinnedObjects = 0x6dc9d64b;
    static constexpr uint32_t kGPUCompositing = 0xed7ede7a;
    static constexpr uint32_t kImageDataSizeReductionOnLoad = 0x4dc83188; // no setter: the shaders reparsed
    static constexpr uint32_t kBumpMapping = 0x0c1f1d71;
    static constexpr uint32_t kCausticsEnabled = 0xade842ac;
    static constexpr uint32_t kUseLODs = 0x6e0d2f76;

    // cRZUnknown at +0, cIGZMessageTarget2 at +8.
    cTSConfigMaterialSettings();           // 0xb39920
    ~cTSConfigMaterialSettings() override; // 0xb39950; 0xb39970 the deleting destructor (slot 3)

    // cIGZUnknown (both faces): cRZUnknown's.
    bool QueryInterface(uint32_t riid, void **out) override; // shared_vf_3bd910 (the +8 face's adjustor 0x47ffe7)
    uint32_t AddRef() override;                              // 0x146a50 (adjustor 0x146a55)
    uint32_t Release() override;                             // shared_vf_1f9aa0 (adjustor 0x1f9aa5)

    // cIGZMessageTarget2 (+8): 0xb39990. A setting's message calls its setter with the byte at +4 of the message's
    // second data pointer (when the message has one); true for the fourteen setting types, false otherwise.
    bool DoMessage(void *message) override;

    // Members (thiscall in the original).
    bool Init();           // 0xb39d50: the fourteen settings watched, the shaders reparsed; true
    bool Shutdown();       // 0xb3a740: stops all property manager watches for this target; true
    void ReparseShaders(); // 0xb3a2d0: "reparseShaders" set to true in the settings (when there are settings)

    // The setters (0xb3a380 .. 0xb3a700): a material parser variable set or removed, then ReparseShaders.
    void SetReduceBoneWeights(bool on);   // 0xb3a380: "stdMatReduceBoneWeights" "true" / removed
    void SetBumpMapping(bool on);         // 0xb3a3d0: "bumpMapping" "true" / "false"
    void SetCausticsEnabled(bool on);     // 0xb3a410: "causticsEnabled" "true" / "false"
    void SetFlagSkinnedObjects(bool on);  // 0xb3a450: "flagSkinnedObjects" "true" / "false"
    void SetGPUCompositing(bool on);      // 0xb3a490: "useCPUCompositingTextures" removed / "true"
    void SetMorph(bool on);               // 0xb3a4e0: "stdMatMorphState" removed / "false"
    void SetRaiseLightSnowFF(bool on);    // 0xb3a530: "kRaiseLightSnowFF" "true" / removed
    void SetSimpleTerrain(bool on);       // 0xb3a580: "simpleTerrain" "true" / "false"
    void SetSpecHighlights(bool on);      // 0xb3a5c0: "stdMatSpecPower" removed / "0"
    void SetUseLODs(bool on);             // 0xb3a610: "eyeGizmoEnable" "false" / removed
    void SetUsePS30(bool on);             // 0xb3a660: "kUsePS30" removed / "0"
    void SetUseShaders(bool on);          // 0xb3a6b0: "kUseShaderPrograms" removed / "0"
    void SetVS2LoopsFunctional(bool on);  // 0xb3a700: "vs2LoopsFunctional" "true" / "false"

    cIGZMessageTarget2 *MessageTarget() { return this; }
};
static_assert(sizeof(cTSConfigMaterialSettings) == cTSConfigMaterialSettings::kSize);

// Our compiler's constructor as the hook target and for the maker (thiscall, no arguments, returns this: the original's
// shape). The /alternatename name is in cTSConfigMaterialSettings.cpp; the anchor pulls that object in.
extern "C" const uint8_t cTSConfigMaterialSettings_Constructor;
extern "C" const int cTSConfigMaterialSettings_Anchor;
#pragma comment(linker, "/include:_cTSConfigMaterialSettings_Anchor")
using cTSConfigMaterialSettingsConstructFn = cTSConfigMaterialSettings *(__thiscall *)(void *memory);
inline cTSConfigMaterialSettingsConstructFn cTSConfigMaterialSettingsConstructor()
{
    return reinterpret_cast<cTSConfigMaterialSettingsConstructFn>(const_cast<uint8_t *>(&cTSConfigMaterialSettings_Constructor));
}
