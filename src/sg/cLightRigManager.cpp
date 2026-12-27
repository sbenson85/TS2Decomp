// nTSSG::cLightRigManager (lane 261109b). See cLightRigManager.h.
#include "sg/RoofFaces.h"
#include "sg/cLightRigManager.h"

#include "game/game.h"
#include "game/original.h"
#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZString.h"
#include "ifaces/cIGZPersistResourceManager.h"
#include "ifaces/cITSSGSystem.h"
#include "misc/SmallVirtuals.h" // cBranchNodesIIDFilter's vtable 0xe7cf54
#include "rz/ServiceGetters.h"  // GetCachedPersistResourceManager
#include "rz/StaticGetters.h"   // GZCOM
#include "rz/StringKeyParser.h" // cRZStringHelpers::LowerCase
#include "sg/SGLightInterfaces.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cIAnimManager.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cLightRefNode.h"
#include "sg/cLightRigAndCameraParserState.h"
#include "sg/cSceneGraphSystem.h" // cISceneNodeIterator, cSceneNodeRange
#include "sg/cSceneManager.h"     // cISceneManager
#include "sg/cShapeRefNode.h"     // cIShapeRefNode

#include <cstring>
#include <new>

// The decorated name of the record constructor: the linker fails if it is wrong.
#pragma comment(linker, "/alternatename:_LightRig_Constructor=??0LightRig@nTSSG@@QAE@XZ")

extern "C" const int LightRig_Anchor = 1;

namespace nTSSG {

using nGZSceneDBAnim::cIAnimManager;
using nGZSceneDBAnim::cIChoreoHandler;
using nGZSceneDBAnim::cIChoreoQueue;
using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cILightRefNode;
using nGZSceneGraph::cISceneNode;
using nGZSceneGraph::cISceneNodeIterator;
using nGZSceneGraph::cIShapeRefNode;
using nGZSceneGraph::cIStandardLight;

bool AnimationKeyLess::operator()(const std::string &a, const std::string &b) const
{
    return _stricmp(a.c_str(), b.c_str()) < 0;
}

namespace {

constexpr uint32_t kParserClass = 0x5cf9459a;  // the file parser
constexpr uint32_t kParserIid = 0x1cf94583;    // cIFileParser
constexpr uint32_t kRootClass = 0x65246462;    // a rig's root node
constexpr uint32_t kRootIid = 0xe51c10f5;
constexpr uint32_t kAnimClockClass = 0xa9de6c9c; // what a rig's animated face is given when it has animations
constexpr uint32_t kAnimClockIid = 0xdaff38c3;
constexpr uint32_t kLightClass = 0x253d2018;   // the default light of a rig without its node
constexpr uint32_t kLightIid = 0x053d200a;
constexpr uint32_t kLightExtClass = 0xc9c81b9b; // the default light's extension
constexpr uint32_t kLightExtIid = 0xea932e72;
constexpr float kDefaultLightColor[4] = {1.0f, 1.0f, 1.0f, 1.0f}; // the default light's colour, white (image 0xffd29c)
constexpr uint32_t kSceneExtensionIid = 0x3afeef61; // the scene's extension a rig's animated face is added to
constexpr uint32_t kTreeNodeIid = 0x4512dd13;  // cICompositionTreeNode (the resource and the rig's node)
constexpr uint32_t kSearchDepth = 0xf;         // the node finders' depth argument (and the animated face's slot 30)

// The node finders (ours, sg/SGUtilities.h) and services (unreplaced; __cdecl) the rig code calls.
cIChoreoQueue *AnimatedFace(cICompositionTreeNode *root) // 0xae1ed0 (AnimatedFaceOf): the root's animated face, or null
{
    return static_cast<cIChoreoQueue *>(nGZSceneGraph::AnimatedFaceOf(root));
}
ifaces::cITSSGSystem *SceneGraphSystem()
{
    return static_cast<ifaces::cITSSGSystem *>(nTSSG::GetCachedSgSystem());
}
ifaces::cIGZPersistResourceManager *PersistResourceManager()
{
    return static_cast<ifaces::cIGZPersistResourceManager *>(GetCachedPersistResourceManager());
}

// A node range filtered by interface id (slot 44 fills it): the cursor, begin and end iterators, each counted.
struct NodeRange {
    cISceneNodeIterator *mCursor = nullptr;
    cISceneNodeIterator *mBegin = nullptr;
    cISceneNodeIterator *mEnd = nullptr;
    NodeRange() = default;
    NodeRange(const NodeRange &) = delete;
    NodeRange &operator=(const NodeRange &) = delete;
    ~NodeRange()
    {
        if (mEnd) mEnd->Release();
        if (mBegin) mBegin->Release();
        if (mCursor) mCursor->Release();
    }
    bool AtEnd() { return mCursor->IsEqual(mEnd); }
};
static_assert(sizeof(NodeRange) == sizeof(nGZSceneGraph::cSceneNodeRange), "NodeRange: a cSceneNodeRange");

// The scene's extension 0x3afeef61 (slots 10 and 11 add a rig's animated face to it or take it out).
// ORIGINAL-BUG: the callers use it without a null check (a scene without one crashes).
void FindSceneExtension(cISceneManager *sceneManager, VirtualBaseRef<4> &extension)
{
    cISceneNode *const scene = sceneManager->GetScene();
    scene->FindExtension(kSceneExtensionIid, &extension.p, nullptr);
}

} // namespace

template <unsigned kVbPtr> uint8_t *VirtualBaseRef<kVbPtr>::Base(void *object, unsigned entry)
{
    uint8_t *const at = static_cast<uint8_t *>(object) + kVbPtr;
    int32_t *vbtable = nullptr;
    std::memcpy(&vbtable, at, sizeof(vbtable));
    return at + vbtable[entry];
}

template <unsigned kVbPtr> void VirtualBaseRef<kVbPtr>::AddRef(void *object)
{
    reinterpret_cast<cIGZUnknown *>(Base(object, 1))->AddRef();
}

template <unsigned kVbPtr> void VirtualBaseRef<kVbPtr>::Release(void *object)
{
    reinterpret_cast<cIGZUnknown *>(Base(object, 1))->Release();
}

template <unsigned kVbPtr> VirtualBaseRef<kVbPtr>::~VirtualBaseRef()
{
    if (p) Release(p);
}

NodeRef::~NodeRef()
{
    if (p) p->Release();
}

cLightRigManager::ParserRef::~ParserRef()
{
    if (p) p->Release();
}

LightRig::LightRig() : mLoaded(false) {}

LightRig::~LightRig() = default;

cLightRigManager::cLightRigManager() = default;

cLightRigManager::~cLightRigManager() = default;

cILightRigManager *cLightRigManager::Create()
{
    return new (std::nothrow) cLightRigManager;
}

bool cLightRigManager::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid != 1 && riid != kIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cLightRigManager::AddRef()
{
    return ++mRefs;
}

uint32_t cLightRigManager::Release()
{
    if (--mRefs != 0) return mRefs;
    delete this;
    return 0;
}

bool cLightRigManager::Init()
{
    void *const state = ::new cLightRigAndCameraParserState(this);
    if (void *const old = mParserState.p; state != old) {
        if (state) VirtualBaseRef<8>::AddRef(state);
        mParserState.p = state;
        if (old) VirtualBaseRef<8>::Release(old);
    }
    cIGZCOM *const com = GZCOM();
    if (nGZCommandParser::cIFileParser *const old = mParser.p) {
        mParser.p = nullptr;
        old->Release();
    }
    com->GetClassObject(kParserClass, kParserIid, &mParser.p);
    mParser.p->Init(); // ORIGINAL-BUG: no null check (a director without the parser class crashes)
    return true;
}

bool cLightRigManager::Shutdown()
{
    mRigs.clear();
    mParser.p->Shutdown(); // ORIGINAL-BUG: no null check (Shutdown before Init crashes)
    if (nGZCommandParser::cIFileParser *const old = mParser.p) {
        mParser.p = nullptr;
        old->Release();
    }
    if (void *const old = mParserState.p) {
        mParserState.p = nullptr;
        VirtualBaseRef<8>::Release(old);
    }
    return true;
}

bool cLightRigManager::AddRigFile(const char *path)
{
    void *const state = mParserState.p;
    auto *const face = static_cast<nGZCommandParser::cIBaseParser *>(
        state ? static_cast<void *>(VirtualBaseRef<8>::Base(state, 2)) : nullptr);
    mParser.p->SetParser(face, 1);
    mParser.p->AddFile(path, 5);
    return mParser.p->RunFiles();
}

void cLightRigManager::SetDirty()
{
    if (mParser.p) mParser.p->SetDirty(true);
}

void cLightRigManager::Update()
{
    if (!mParser.p || !mParser.p->IsDirty()) return;
    for (auto &[name, rig] : mRigs) {
        while (rig.mRoot.p && rig.mRoot.p->HasChildren()) {
            cICompositionTreeNode *const root = rig.mRoot.p;
            root->RemoveChild(root->GetChildren().mCurrent);
        }
        for (auto &named : rig.mNamedNodes) named.second = nullptr;
        rig.mResourceName.value.mString.clear();
        rig.mRootTag.value.mString.clear();
        rig.mAnimations.clear();
        rig.mAnimRefs.clear();
        rig.mAutoRigName.value.mString.clear();
        rig.mLoaded = false;
        rig.mRootMissing = false;
        rig.mAutoRig = false;
    }
    PersistResourceManager()->AdvanceCacheGenerations();
    mParser.p->RunFiles();
    for (auto &[name, rig] : mRigs) {
        Load(name.c_str());
        for (auto &named : rig.mNamedNodes) GetNamedNode(name.c_str(), named.first.c_str());
    }
}

LightRig *cLightRigManager::LoadRig(const char *name)
{
    return Load(name);
}

LightRig *cLightRigManager::SetCurrentRig(const char *name)
{
    mCurrentName.assign(name);
    mCurrent = Load(name);
    return mCurrent;
}

void cLightRigManager::AddRigToScene(const char *name, void *sceneManager)
{
    auto *const manager = static_cast<cISceneManager *>(sceneManager);
    manager->AddNode(GetRigRoot(name));
    LightRig &rig = FindOrHead(name);
    if (!AnimatedFace(rig.mRoot.p)) return;
    VirtualBaseRef<4> extension;
    FindSceneExtension(manager, extension);
    static_cast<cIAnimManager *>(extension.p)->AddQueue(AnimatedFace(rig.mRoot.p));
}

void cLightRigManager::RemoveRigFromScene(const char *name, void *sceneManager)
{
    auto *const manager = static_cast<cISceneManager *>(sceneManager);
    manager->RemoveNode(GetRigRoot(name));
    LightRig &rig = FindOrHead(name);
    cIChoreoQueue *const animated = AnimatedFace(rig.mRoot.p);
    if (!animated) return;
    VirtualBaseRef<4> extension;
    FindSceneExtension(manager, extension);
    static_cast<cIAnimManager *>(extension.p)->RemoveQueue(animated);
}

const char *cLightRigManager::GetCurrentRigName()
{
    return mCurrentName.empty() ? nullptr : mCurrentName.c_str();
}

cICompositionTreeNode *cLightRigManager::GetRigRoot(const char *name)
{
    return FindOrHead(name).mRoot.p;
}

void **cLightRigManager::GetNamedNode(const char *rigName, const char *node)
{
    LightRig &rig = FindOrHead(rigName);
    nGZCommandParser::FileString key{std::string(node)};
    rzstring::LowerCase(*key.RZ());
    const std::string &lower = key.value.mString;
    auto found = rig.mNamedNodes.find(lower);
    if (found != rig.mNamedNodes.end() && found->second) return &found->second;
    void *&slot = rig.mNamedNodes[lower];
    slot = nGZSceneGraph::FindNodeByName(node, rig.mRoot.p, kSearchDepth);
    return &slot;
}

void *cLightRigManager::GetAnimation(const char *rigName, const char *key)
{
    LightRig &rig = FindOrHead(rigName);
    auto found = rig.mAnimRefs.find(std::string(key));
    return found == rig.mAnimRefs.end() ? nullptr : found->second.p;
}

bool cLightRigManager::HasRig(const char *name)
{
    return mRigs.find(std::string(name)) != mRigs.end();
}

bool cLightRigManager::IsRootMissing(const char *name)
{
    return FindOrHead(name).mRootMissing;
}

bool cLightRigManager::GetAutoRig(const char *name, cIGZString *autoRigName)
{
    LightRig &rig = FindOrHead(name);
    autoRigName->FromChar(rig.mAutoRigName.value.mString.c_str());
    return rig.mAutoRig;
}

// ORIGINAL-BUG: a name with no rig dereferences end() (the MSVC std::map sentinel node, whose storage is uninitialised
// memory in the original; the slots that take a rig name read its root, flags or names from it).
LightRig &cLightRigManager::FindOrHead(const char *name)
{
    return mRigs.find(std::string(name))->second;
}

LightRig *cLightRigManager::Load(const char *name)
{
    LightRig &rig = mRigs[std::string(name)];
    if (!rig.mRoot.p) {
        cIGZCOM *const com = GZCOM();
        if (cICompositionTreeNode *const old = rig.mRoot.p) {
            rig.mRoot.p = nullptr;
            old->Release();
        }
        com->GetClassObject(kRootClass, kRootIid, &rig.mRoot.p);
    }
    cIChoreoQueue *const animated = AnimatedFace(rig.mRoot.p);
    if (!rig.mAnimations.empty() && animated) {
        animated->SetSkipFlag(static_cast<int32_t>(kSearchDepth));
        VirtualBaseRef<4> clock;
        GZCOM()->GetClassObject(kAnimClockClass, kAnimClockIid, &clock.p);
        animated->AddHandler(static_cast<cIChoreoHandler *>(clock.p));
    }
    if (rig.mLoaded) return &rig;
    rig.mLoaded = true;
    rig.mRootMissing = true;

    void *resourcePtr = nullptr;
    SceneGraphSystem()->FindModel(const_cast<char *>(rig.mResourceName.value.mString.c_str()), nullptr, nullptr, kTreeNodeIid,
                                  &resourcePtr, 0);
    cICompositionTreeNode *resource = static_cast<cICompositionTreeNode *>(resourcePtr);
    if (resource) {
        if (animated) animated->ClearIKTargets();
        rzstring::LowerCase(*rig.mRootTag.RZ());
        void *nodePtr = nullptr;
        nGZSceneGraph::FindNodeOfKindByName(rig.mRootTag.value.mString.c_str(), resource, kSearchDepth, kTreeNodeIid, &nodePtr);
        cICompositionTreeNode *node = static_cast<cICompositionTreeNode *>(nodePtr);
        if (node) {
            rig.mRootMissing = false;
            if (node->GetParent()) node->GetParent()->RemoveChild(node);
            rig.mRoot.p->AddChild(node);
            {
                nRZSceneGraph::cBranchNodesIIDFilter filter(cIShapeRefNode::kIid);
                NodeRange range;
                rig.mRoot.p->MakeIterator44(&range, 0, &filter);
                while (!range.AtEnd()) {
                    void *shapesPtr = nullptr;
                    range.mCursor->Get()->QueryInterface(cIShapeRefNode::kIid, &shapesPtr);
                    cIShapeRefNode *shapes = static_cast<cIShapeRefNode *>(shapesPtr);
                    // ORIGINAL-BUG: the face is used without a null check.
                    while (shapes->ShapeCount()) shapes->RemoveShape(*shapes->GetShapes().mFirst);
                    if (shapes) shapes->Release();
                    range.mCursor->Next();
                }
                for (auto &[key, value] : rig.mAnimations) {
                    nGZCommandParser::FileString animation{value};
                    animation.value.mString.append("_anim");
                    void *found = nullptr;
                    if (SceneGraphSystem()->FindAnimation(const_cast<char *>(animation.value.mString.c_str()), &found, 0)) {
                        VirtualBaseRef<4> &slot = rig.mAnimRefs[key];
                        if (found != slot.p) {
                            if (found) VirtualBaseRef<4>::AddRef(found);
                            void *const old = slot.p;
                            slot.p = found;
                            if (old) VirtualBaseRef<4>::Release(old);
                        }
                    }
                    if (found) VirtualBaseRef<4>::Release(found);
                }
            }
        }
        if (animated) animated->CollectIKTargets(false);
        if (node) node->Release();
    }
    // ORIGINAL-BUG: mAutoRig is read uninitialised for a rig Load made (the record constructor leaves it, and only the
    // parser and Update set it).
    if (rig.mRootMissing && !rig.mAutoRig) {
        void *lightPtr = nullptr;
        GZCOM()->GetClassObject(kLightClass, kLightIid, &lightPtr);
        cILightRefNode *light = static_cast<cILightRefNode *>(lightPtr);
        light->AddLayerBits(0xffffffffu);
        light->SetLightFlag(2);
        void *extensionPtr = nullptr;
        GZCOM()->GetClassObject(kLightExtClass, kLightExtIid, &extensionPtr);
        cIStandardLight *extension = static_cast<cIStandardLight *>(extensionPtr);
        light->SetLight(extension);
        extension->SetColor(kDefaultLightColor);
        extension->SetIntensity(0.0f);
        rig.mRoot.p->AddChild(light);
        if (extension) extension->Release();
        if (light) light->Release();
    }
    if (resource) resource->Release();
    return &rig;
}

} // namespace nTSSG
