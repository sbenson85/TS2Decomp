// Differential test for 0x24b870 nTSSG::RefreshNhoodShaders (src/sg/cTSSGSystemFrame.cpp): the reflection skybox
// material given the screen-effect skybox's cube texture.
//
// Fakes: the material manager in GetCachedQueriedObject's cell 0x10f8fcc (slots 19 FindOrLoad, 20 / 21 an index counted /
// dropped, 23 AddMaterial, 33 GetInfo, 37 GetInfoByName, each logging its arguments, names by their text), the screen
// material (slot 23: the texture text), the reflection material's definition (slot 7: its object or null) and that object
// (slots 1, 2, 13; its count logged at every call). Drawn over a grid: the screen info's name hash and material (each zero
// or not), the texture text (with "envcube" inside, at the start, almost, in capitals, empty), FindOrLoad's index (-1 and
// others), the object (null or not) and AddMaterial's answer. Compared: the call log and the object's count after the run.
// Not drawn: a null object with an "envcube" texture (both sides call slot 13 on null).
#include "difftest.h"

#include "game/game.h"
#include "sg/cMaterialManager.h"
#include "sg/cTSSGSystem.h"

#include <bit>
#include <cstdint>
#include <cstring>
#include <vector>

namespace {

constexpr uint32_t kMaterialsCell = 0x10f8fcc;

std::vector<uint32_t> gLog;
uint32_t L(uint32_t v) { return gLog.push_back(v), v; }
uint32_t Hash(const char *text)
{
    if (!text) return 0xdead;
    uint32_t h = 2166136261u;
    for (; *text; ++text) h = (h ^ uint8_t(*text)) * 16777619u;
    return h;
}

struct Fake {
    void **vt;
    uint32_t id;
    int32_t refs;
};
void *gMaterialsVT[40], *gScreenVT[32], *gDefinitionVT[8], *gObjectVT[16];
Fake gMaterials{gMaterialsVT, 0x3a7}, gScreen{gScreenVT, 0x5c4}, gDefinition{gDefinitionVT, 0xdef},
    gObject{gObjectVT, 0x0b1};

uint32_t Id(const void *p)
{
    if (!p) return 0;
    for (const Fake *f : {&gMaterials, &gScreen, &gDefinition, &gObject})
        if (p == f) return f->id;
    return 0xbad0;
}

// The drawn answers.
uint32_t gScreenHash;
void *gScreenMaterial;
const char *gTexture;
int32_t gIndex;
void *gObjectAnswer;
uint32_t gAdded;

int32_t __fastcall Find(Fake *self, void *, const char *name) { return L(0x3a19), L(Id(self)), L(Hash(name)), gIndex; }
void __fastcall AddRefIndex(Fake *self, void *, int32_t index) { L(0x3a20), L(Id(self)), L(uint32_t(index)); }
void __fastcall ReleaseIndex(Fake *self, void *, int32_t index) { L(0x3a21), L(Id(self)), L(uint32_t(index)); }
uint32_t __fastcall Add(Fake *self, void *, void *object, uint32_t flags)
{
    L(0x3a23), L(Id(self)), L(Id(object)), L(flags), L(uint32_t(gObject.refs));
    return gAdded;
}
nGZSceneGraph::MaterialInfo *__fastcall Info(Fake *self, void *, nGZSceneGraph::MaterialInfo *out, int32_t index)
{
    L(0x3a33), L(Id(self)), L(uint32_t(index));
    *out = {std::bit_cast<const char *>(0x1234u + uint32_t(index)), &gDefinition, &gScreen, 7, 3};
    return out;
}
nGZSceneGraph::MaterialInfo *__fastcall InfoByName(Fake *self, void *, nGZSceneGraph::MaterialInfo *out, const char *name)
{
    L(0x3a37), L(Id(self)), L(Hash(name));
    *out = {std::bit_cast<const char *>(gScreenHash), gScreenMaterial, &gDefinition, 5, 2};
    return out;
}
const char *__fastcall ScreenString(Fake *self, void *, const char *name)
{
    L(0x5c23), L(Id(self)), L(Hash(name));
    return gTexture;
}
void *__fastcall DefinitionObject(Fake *self, void *) { return L(0xde7), L(Id(self)), L(uint32_t(gObject.refs)), gObjectAnswer; }
uint32_t __fastcall ObjectAddRef(Fake *self, void *) { return L(0x0b11), L(Id(self)), uint32_t(++self->refs); }
uint32_t __fastcall ObjectRelease(Fake *self, void *) { return L(0x0b12), L(Id(self)), uint32_t(--self->refs); }
uint32_t __fastcall ObjectSet(Fake *self, void *, const char *name, const char *value)
{
    L(0x0b113), L(Id(self)), L(Hash(name)), L(value == gTexture), L(uint32_t(self->refs));
    return 0x13;
}

void FillVTables()
{
    std::memset(gMaterialsVT, 0, sizeof(gMaterialsVT));
    std::memset(gScreenVT, 0, sizeof(gScreenVT));
    std::memset(gDefinitionVT, 0, sizeof(gDefinitionVT));
    std::memset(gObjectVT, 0, sizeof(gObjectVT));
    gMaterialsVT[19] = reinterpret_cast<void *>(&Find);
    gMaterialsVT[20] = reinterpret_cast<void *>(&AddRefIndex);
    gMaterialsVT[21] = reinterpret_cast<void *>(&ReleaseIndex);
    gMaterialsVT[23] = reinterpret_cast<void *>(&Add);
    gMaterialsVT[33] = reinterpret_cast<void *>(&Info);
    gMaterialsVT[37] = reinterpret_cast<void *>(&InfoByName);
    gScreenVT[23] = reinterpret_cast<void *>(&ScreenString);
    gDefinitionVT[7] = reinterpret_cast<void *>(&DefinitionObject);
    gObjectVT[1] = reinterpret_cast<void *>(&ObjectAddRef);
    gObjectVT[2] = reinterpret_cast<void *>(&ObjectRelease);
    gObjectVT[13] = reinterpret_cast<void *>(&ObjectSet);
}

const char *const kTextures[] = {"sky_envcube_day", "envcube", "envcub", "ENVCUBE", "", "skyenvcube"};

} // namespace

DIFF_TEST(sg_tssg_system_refresh_nhood_shaders, 0x24b870)
{
    FillVTables();
    auto orig = ctx.Original<void(__cdecl *)()>(0x24b870);
    void **const cell = GameAddress<void *>(kMaterialsCell);
    void *const saved = *cell;
    for (uint32_t hash : {0u, 0x51e7u})
        for (bool material : {false, true})
            for (const char *texture : kTextures)
                for (int32_t index : {-1, 0, 6, -2})
                    for (bool object : {false, true})
                        for (uint32_t added : {0u, 9u, 0xffffffffu}) {
                            if (!object && std::strstr(texture, "envcube")) continue; // slot 13 on null in both
                            std::vector<uint32_t> logs[2];
                            int32_t refs[2];
                            for (int side = 0; side < 2; ++side) {
                                gLog.clear();
                                gObject.refs = 1;
                                *cell = &gMaterials;
                                gScreenHash = hash, gScreenMaterial = material ? &gScreen : nullptr, gTexture = texture;
                                gIndex = index, gObjectAnswer = object ? &gObject : nullptr, gAdded = added;
                                side ? nTSSG::RefreshNhoodShaders() : orig();
                                logs[side] = gLog;
                                refs[side] = gObject.refs;
                            }
                            ++ctx.cases;
                            if (logs[0] != logs[1] || refs[0] != refs[1])
                                ctx.Fail("RefreshNhoodShaders hash=%x material=%d texture=\"%s\" index=%d object=%d added=%x: "
                                         "original %zu log words (count %d), ours %zu (count %d)",
                                         hash, material, texture, index, object, added, logs[0].size(), refs[0],
                                         logs[1].size(), refs[1]);
                        }
    *cell = saved;
}
