// nTSSG::cTSSGSystem: resources by name (lane IR). See src/sg/cTSSGSystem.h.
#include "sg/cTSSGSystem.h"

#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZPersistResourceManager.h"
#include "rz/ServiceGetters.h" // GetCachedPersistResourceManager
#include "rz/StringKeyParser.h"
#include "rz/cRZCmdLine.h" // cRZStringVector
#include "sg/SGLocalString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cAnimResourceConst.h"
#include "sg/cConfigParserState.h"
#include "sg/cLightSettings.h"
#include "sg/cLightingManager.h"
#include "sg/cSceneDBAnimSystem.h"
#include "sg/cShape.h"

#include <cstring>

namespace {

using nGZSceneDBAnim::cIAnimResourceConst;
using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIShape;

// Name suffixes and the special model name.
constexpr char kAnimSuffix[] = "_anim";
constexpr char kModelSuffix[] = "_cres";
constexpr char kShapeSuffix[] = "_shpe";
constexpr char kNoModel[] = "nomodel_cres";
// Key presets for ParseKey.
constexpr uint32_t kAnimKey = 0xfb00791e;
constexpr uint32_t kModelKey = 0xe519c933;
constexpr uint32_t kShapeKey = 0xfc6eb1f7;

// The cached resource manager (0x20deb5).
cIGZPersistResourceManager *ResourceManager()
{
    return static_cast<cIGZPersistResourceManager *>(GetCachedPersistResourceManager());
}

// An interface reference released when it goes or is dropped.
struct Held {
    void *object = nullptr;
    Held() = default;
    Held(const Held &) = delete;
    Held &operator=(const Held &) = delete;
    ~Held() { Drop(); }
    void Drop()
    {
        if (void *old = object) {
            object = nullptr;
            static_cast<cIGZUnknown *>(old)->Release();
        }
    }
};

// Appends the five-character suffix unless the text already ends with it (case-sensitively).
template <size_t N> void EnsureSuffix(nTSSG::SGLocalString &text, const char (&suffix)[N])
{
    if (!text.Helpers()->EndsWith(suffix, N - 1, 1)) text.value.mString.append(suffix);
}

StringKeyParser::Result Parse(const char *text, uint32_t preset)
{
    StringKeyParser::Result key{};
    StringKeyParser::ParseKey(&key, text, preset, nullptr);
    return key;
}

// The resource key ParseKey makes of the text with the preset (the text read through the string's ToChar).
cGZPersistResourceKey ResourceKey(nTSSG::SGLocalString &text, uint32_t preset)
{
    const StringKeyParser::Result parsed = Parse(text.value.ToChar(), preset);
    return {parsed.value, parsed.id, parsed.hash24, parsed.crc32};
}

} // namespace

namespace nTSSG {

void cTSSGSystem::PreloadAnimations()
{
    if (!mRenderOptions[0] || !mParserTarget) return;
    const cRZStringVector &names = mParserTarget->mPreloadAnims;
    void *resource = nullptr;
    for (int32_t i = 0; i < names.Count(); ++i) {
        SGLocalString text(names.mFirst[i].ToChar());
        EnsureSuffix(text, kAnimSuffix);
        text.Helpers()->LowerCase();
        const StringKeyParser::Result parsed = Parse(text.Text(), kAnimKey);
        if (!parsed.hash24) continue;
        uint32_t key[2] = {parsed.hash24, parsed.crc32};
        if (void *old = resource) {
            resource = nullptr;
            static_cast<cIAnimResourceConst *>(old)->Release();
        }
        if (FindPersistResource(key, text.Text(), &resource))
            mAnimSystem->AddResident(static_cast<cIAnimResourceConst *>(resource));
    }
    if (resource) static_cast<cIAnimResourceConst *>(resource)->Release();
}

bool cTSSGSystem::HasModel(const char *name, const uint32_t *group)
{
    SGLocalString text(name);
    EnsureSuffix(text, kModelSuffix);
    if (text.value.IsEqual(kNoModel, false)) return false;
    cIGZPersistResourceManager *manager = ResourceManager();
    cGZPersistResourceKey key = ResourceKey(text, kModelKey);
    if (group) {
        const uint32_t parsed = key.group;
        key.group = *group;
        const bool found = uint8_t(manager->TestForKey(key)) != 0;
        key.group = parsed;
        if (found) return true;
    }
    return uint8_t(manager->TestForKey(key)) != 0;
}

void cTSSGSystem::FindModel(const char *name, const uint32_t *group, const char *fallback, uint32_t iid, void **out,
                            const char *)
{
    *out = nullptr;
    SGLocalString text(name);
    if (text.value.mString.empty() && fallback) {
        text.value.mString.assign(fallback);
        fallback = nullptr;
    }
    EnsureSuffix(text, kModelSuffix);
    if (_stricmp(text.Text(), kNoModel) == 0) return;

    cIGZPersistResourceManager *manager = ResourceManager();
    Held resource;
    cGZPersistResourceKey key = ResourceKey(text, kModelKey);
    bool found = false;
    if (group) {
        const uint32_t parsed = key.group;
        key.group = *group;
        resource.Drop();
        found = uint8_t(manager->GetResource(key, cICompositionTreeNode::kIid, &resource.object, 0, 0)) != 0;
        if (!found) key.group = parsed;
    }
    if (!found) {
        resource.Drop();
        found = uint8_t(manager->GetResource(key, cICompositionTreeNode::kIid, &resource.object, 0, 0)) != 0;
        if (!found && fallback) {
            text.value.mString.assign(fallback);
            text.value.mString.append(kModelSuffix);
            const cGZPersistResourceKey second = ResourceKey(text, kModelKey);
            cIGZPersistResourceManager *again = ResourceManager();
            resource.Drop();
            again->GetResource(second, cICompositionTreeNode::kIid, &resource.object, 0, 0);
        }
    }
    if (resource.object) {
        // A copy of the model, lit by the current light settings, handed out as `iid`.
        // ORIGINAL-BUG: 0x24a650 uses the copy unchecked (a failed Clone leaves it null).
        Held model;
        static_cast<cICompositionTreeNode *>(resource.object)->Clone(1, cICompositionTreeNode::kIid, &model.object, nullptr);
        auto *copy = static_cast<cICompositionTreeNode *>(model.object);
        mLightingManager->LightSettings()->Apply(copy);
        copy->QueryInterface(iid, out);
    }
}

bool cTSSGSystem::FindShape(const char *name, void **out)
{
    *out = nullptr;
    SGLocalString text(name);
    EnsureSuffix(text, kShapeSuffix);
    Held resource;
    const cGZPersistResourceKey key = ResourceKey(text, kShapeKey);
    cIGZPersistResourceManager *manager = ResourceManager();
    resource.Drop();
    bool found = false;
    if (uint8_t(manager->GetResource(key, cIShape::kIid, &resource.object, 0, 0)) && resource.object) {
        // A copy of the shape. ORIGINAL-BUG: 0x24a970 uses the copy unchecked (a failed Clone leaves it null).
        Held shape;
        static_cast<cIShape *>(resource.object)->Clone(1, cIShape::kIid, &shape.object, nullptr);
        found = static_cast<cIShape *>(shape.object)->QueryInterface(cIShape::kIid, out);
    }
    return found;
}

bool cTSSGSystem::FindAnimation(const char *name, void **out, uint8_t force)
{
    SGLocalString text;
    if (name) {
        text.value.mString.assign(name);
        EnsureSuffix(text, kAnimSuffix);
        text.Helpers()->LowerCase();
    }
    const StringKeyParser::Result parsed = Parse(text.Text(), kAnimKey);
    uint32_t key[2] = {parsed.hash24, parsed.crc32};
    return FindAnimResource(key, text.Text(), 1u, out, force);
}

} // namespace nTSSG
