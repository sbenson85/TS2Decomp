#pragma once
#include <cstdint>

// The COM directors as data (COMDirectorData.cpp; see COMDirectors.h). The indices and the tables' contents were read
// from the binary; RVAs are 1.18.0.187.
namespace comdir {

enum DirectorIndex : unsigned {
    kDir_MadCow = 0,
    kDir_Draw2D = 1,
    kDir_Graphics = 2,
    kDir_CompGeom = 3,
    kDir_Event = 4,
    kDir_Expat = 5,
    kDir_TSWeb = 6,
    kDir_TSPersist = 7,
    kDir_PathPlan = 8,
    kDir_TSSG = 9,
    kDir_TSSim = 10,
    kDir_TSUI = 11,
    kDir_TSWorld = 12,
    kDir_Script = 13,
    kDir_UIScript = 14,
    kDir_GX = 15,
    kDir_Draw = 16,
    kDir_Font = 17,
    kDir_Win = 18,
    kDir_Win32 = 19,
    kDir_Numerics = 20,
    kDir_ResMan = 21,
    kDir_ResourceW32 = 22,
    kDir_XmlUtils = 23,
    kDir_SceneDBAnim = 24,
    kDir_SceneGraph = 25,
    kDir_CommandParser = 26,
    kDir_Freshness = 27,
    kDir_SndEa = 28,
    kDir_SpeexCodec = 29,
    kDir_Sound = 30,
    kDir_HitMan = 31,
    kDir_HitMp3 = 32,
    kDir_TSEffects = 33,
    kDir_TSMetaData = 34,
    kDir_TSAppFW = 35,
    kDir_RZMessage = 36,
    kDir_Lua5 = 37,
    kDir_TSCommon = 38,
    kDir_TSCAS = 39,
    kDir_TSUICommon = 40,
};
constexpr unsigned kDirectorCount = 41;

// What one step of a director constructor does.
enum Op : uint8_t {
    kAddCls = 1,              // AddCls(clsid a, the factory)
    kAddClsDirect = 2,        // the variant with kind 2 (0x1ae0ad)
    kAddDirector = 3,         // AddDirector(getter of director a)
    kAddDirectorIfPresent = 4,// if (getter of director a != null) AddDirector(getter of director a)
    kAddClsIfSimProbe = 5,    // kAddCls only when the probe at 0x416530 succeeds
    kAddTSSGHelper = 6,       // 0x140fe3: AddDirector(TSSG getter) on the director in `this`
    kAddEngineHelper = 7,     // 0x140ff3: AddDirector of the ten engine directors
};

struct Step {
    uint8_t op;
    uint32_t a;        // class id, or DirectorIndex
    uint32_t b;        // the factory's RVA in the game
    void *const *ours; // the cell with our factory (COMFactories.h); null while the class is still the game's

    void *Factory() const { return ours ? *ours : nullptr; }
};

// Constructor/getter properties.
constexpr uint8_t kCtorUnwinds = 1;   // the constructor has an EH frame: a throw destroys the base
constexpr uint8_t kGetterUnwinds = 2; // the getter has an EH frame: a throw aborts the static's guard
constexpr uint8_t kInlineCtor = 4;    // the constructor body is inlined into the getter
constexpr uint8_t kStaticInit = 8;    // not a function-local static: built by a static initialiser

struct DirectorSpec {
    const char *name;     // RTTI class name
    uint32_t id;          // GetDirectorID (slot 13)
    uint32_t ctorRva;     // the constructor (0 when inlined into the getter or the initialiser)
    uint32_t getterRva;   // the function-local static's getter (for kStaticInit: a plain accessor)
    uint32_t initRva;     // the static initialiser (kStaticInit only)
    uint32_t staticRva;   // the director object
    uint32_t guardRva;    // its thread-safe-static guard (0 for kStaticInit)
    // (the game's vtables are in tests/com_directors.cpp, kGameVTables: our code never stores them, and the host must
    // not hold them, or tools/callers.py counts them as live)
    uint16_t firstStep;   // into kSteps
    uint16_t stepCount;
    uint8_t flags;
};

extern const DirectorSpec kDirectorSpecs[kDirectorCount];
extern const Step kSteps[];

// The audio director (comdir::AudioDirector) has a constructor of its own, whose AddCls calls are these, in order.
struct ClassFactory {
    uint32_t clsid;
    uint32_t factoryRva;
    void *const *ours; // as Step's

    void *Factory() const { return ours ? *ours : nullptr; }
};
extern const ClassFactory kAudioClasses[];
extern const unsigned kAudioClassCount;

#define COMDIR_FOR_EACH_DIRECTOR(X) \
    X(0) \
    X(1) \
    X(2) \
    X(3) \
    X(4) \
    X(5) \
    X(6) \
    X(7) \
    X(8) \
    X(9) \
    X(10) \
    X(11) \
    X(12) \
    X(13) \
    X(14) \
    X(15) \
    X(16) \
    X(17) \
    X(18) \
    X(19) \
    X(20) \
    X(21) \
    X(22) \
    X(23) \
    X(24) \
    X(25) \
    X(26) \
    X(27) \
    X(28) \
    X(29) \
    X(30) \
    X(31) \
    X(32) \
    X(33) \
    X(34) \
    X(35) \
    X(36) \
    X(37) \
    X(38) \
    X(39) \
    X(40)

} // namespace comdir
