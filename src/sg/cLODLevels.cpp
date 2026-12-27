// nGZSceneGraph::cLODLevelsTable, its LOD command and cLODLevelsStore (lane QS): see sg/cLODLevels.h.
#include "sg/cLODLevels.h"

#include "game/game.h"
#include "game/owned.h"
#include "misc/SmallVirtuals.h" // nRZSceneGraph::cBranchNodesIIDFilter
#include "gz/CommandParser.h"
#include "gz/cArguments.h"
#include "gz/cBaseParser.h"
#include "gz/cFileParser.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cGZAny.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cIGZPropertySet.h" // GZServiceString
#include "rz/Singleton_20ddfb.h" // RZFramework, ScopedRef
#include "rz/StaticGetters.h"    // GZCOM
#include "sg/cCompositionTreeNode.h"
#include "sg/cSceneGraphSystem.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cSkinExtension.h"

#include <algorithm>
#include <cstring>
#include <new>

// The command's vtable and name (owned statics: the image's in the hooked game, ours in an image-free build).
TS2_OWNED_STATIC(const OwnedVTable, e76914);  // cLODCommand::kVTable (ours: cLODLevelsTables.cpp)
TS2_OWNED_STATIC(const char, e6f73c)[];       // cLODCommand::kName, "LOD"

// The compiler's constructor for the hook table.
#pragma comment(linker, "/alternatename:_AN_cLODLevelsTable_Constructor=??0cLODLevelsTable@nGZSceneGraph@@QAE@XZ")

namespace nGZSceneGraph {

// ---- cLODLevelsTable -------------------------------------------------------------------------------------------------

cLODLevelsTable::cLODLevelsTable() = default;

void *__cdecl cLODLevelsTable::Create()
{
    void *const memory = ::operator new(kSize);
    cLODLevelsTable *const table = memory ? ::new (memory) cLODLevelsTable : nullptr;
    return table ? static_cast<cIGZUnknown *>(table) : nullptr;
}

bool cLODLevelsTable::Initialise(uint8_t caseSensitive)
{
    cBaseParser::Initialise(caseSensitive); // the result is not looked at
    // The command as the original makes it: operator new, cCommand's constructor, the command's vtable, registered with
    // the parser (null when new gave none).
    void *const memory = ::operator new(sizeof(cLODCommand));
    if (memory) {
        // Hook-compatible cLODCommand object: construct base cCommand and stamp the game's cLODCommand vtable
        // (0xe76914) so unreplaced parser/command dispatch sees the expected vtable.
        static_cast<nGZCommandParser::cCommand *>(memory)->Construct();
        *static_cast<const void **>(memory) = &ts2_rva_e76914;
    }
    RegisterCommand(memory);
    return true;
}

bool cLODLevelsTable::Shutdown()
{
    cBaseParser::Shutdown(); // the result is not looked at
    mLevels.clear();
    return true;
}

void cLODLevelsTable::Reset()
{
    cBaseParser::Reset();
    mLevels.clear();
}

// ---- cLODCommand ---------------------------------------------------------------------------------------------------

void cLODCommand::Execute(nGZCommandParser::cIArguments *args)
{
    args->CheckSwitchesUsed();
    const char *const *const argv = args->PositionalExactly(2);
    cLODLevelsTable *const table = State();
    const int32_t size = table->EvalInt(argv[1]);
    const int32_t level = table->EvalInt(argv[0]);
    table->mLevels.push_back(LODLevel{size, std::min(level, cLODLevelsTable::kLevelLimit)});
}

const char *cLODCommand::GetName() const { return ts2_rva_e6f73c; }

// ---- cLODLevelsStore -----------------------------------------------------------------------------------------------

namespace {

constexpr uint32_t kSettingsClass = 0x0ac1887e;
constexpr uint32_t kSettingsIid = 0x6bb22f38;
constexpr uint32_t kMessageIid = 0x65297976;     // cIGZMessage2Standard
constexpr uint32_t kSceneGraphService = 0xe5074b6b;
constexpr uint32_t kShapeNodeIid = 0xa516cd10;   // the nodes the first walk takes
constexpr uint32_t kExtensionNodeIid = 0x7d14eb66; // the nodes the second walk takes

// The settings service (the framework's 0x0ac1887e / 0x6bb22f38), a counted local.
ScopedRef Settings()
{
    ScopedRef settings{nullptr};
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(kSettingsClass, kSettingsIid, &settings.mObject);
    return settings;
}

// The three counted iterators a range is made of (the cursor, the begin, the end), released end first.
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
static_assert(sizeof(NodeRange) == sizeof(cSceneNodeRange), "NodeRange: a cSceneNodeRange");

} // namespace

cILODLevelsStore *__cdecl cLODLevelsStore::Create() { return new (std::nothrow) cLODLevelsStore; }

cLODLevelsStore::~cLODLevelsStore()
{
    if (mTable) mTable->Release();
    if (mFileParser) mFileParser->Release();
}

bool cLODLevelsStore::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid != 1 && riid != kIID) return false;
    *out = static_cast<cILODLevelsStore *>(this);
    AddRef();
    return true;
}

uint32_t cLODLevelsStore::AddRef() { return ++mRefCount; }

uint32_t cLODLevelsStore::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

cIGZMessageTarget2 *cLODLevelsStore::GetMessageTarget() { return this; }
cIGZMessageTarget2 *cLODLevelsStore::GetMessageTarget2() { return this; }

bool cLODLevelsStore::Init()
{
    ScopedRef settings = Settings();
    auto *const manager = static_cast<cIGZPropertyManagerString *>(settings.mObject);
    cIGZMessageTarget2 *const target = this;
    {
        GZServiceString key("useLODs");
        gz::AnyBoolean value{false};
        // ORIGINAL-BUG: the settings service is used without a null check.
        manager->AddNotification(target, kUseLODsSetting, &key, &value);
    }
    {
        GZServiceString key("lodOverride");
        gz::AnyUint32 value{0};
        manager->AddNotification(target, kOverrideSetting, &key, &value);
    }

    void *const memory = ::operator new(cLODLevelsTable::kSize);
    cLODLevelsTable *const table = memory ? ::new (memory) cLODLevelsTable : nullptr;
    if (table != mTable) {
        cLODLevelsTable *const old = mTable;
        if (table) table->AddRef();
        mTable = table;
        if (old) old->Release();
    }

    cIGZCOM *const com = GZCOM();
    if (nGZCommandParser::cIFileParser *const old = mFileParser) {
        mFileParser = nullptr;
        old->Release();
    }
    com->GetClassObject(nGZCommandParser::cFileParser::kClassId, nGZCommandParser::cFileParser::kInterfaceId,
                        reinterpret_cast<void **>(&mFileParser));
    mFileParser->Init(); // no null check in the original
    mFileParser->SetParser(static_cast<nGZCommandParser::cIBaseParser *>(mTable), 1);
    settings.ReleaseObject();
    return true;
}

bool cLODLevelsStore::Shutdown()
{
    if (mFileParser) {
        mFileParser->Shutdown();
        if (nGZCommandParser::cIFileParser *const parser = mFileParser) {
            mFileParser = nullptr;
            parser->Release();
        }
    }
    if (mTable) {
        mTable->Shutdown();
        if (cLODLevelsTable *const table = mTable) {
            mTable = nullptr;
            table->Release();
        }
    }
    ScopedRef settings = Settings();
    auto *const manager = static_cast<cIGZPropertyManagerString *>(settings.mObject);
    cIGZMessageTarget2 *const target = this;
    {
        GZServiceString key("useLODs");
        manager->RemoveNotification(target, kUseLODsSetting, &key);
    }
    {
        GZServiceString key("lodOverride");
        manager->RemoveNotification(target, kOverrideSetting, &key);
    }
    settings.ReleaseObject();
    return true;
}

void cLODLevelsStore::SortLevels()
{
    std::vector<LODLevel> &levels = mTable->mLevels;
    std::sort(levels.begin(), levels.end(), [](const LODLevel &a, const LODLevel &b) { return a.size < b.size; });
}

void cLODLevelsStore::LoadFile(cIGZString *path)
{
    mFileParser->AddFile(path->ToChar(), 5);
    mFileParser->RunFiles();
    SortLevels();
}

void cLODLevelsStore::Update()
{
    if (!mFileParser->IsDirty()) return;
    mFileParser->RunFiles();
    SortLevels();
}

int32_t cLODLevelsStore::GetLevel(float width, float height)
{
    const int32_t a = static_cast<int32_t>(width);
    const int32_t b = static_cast<int32_t>(height);
    const int32_t key = a < b ? b : a;
    const LODLevel *const first = mTable->mLevels.data();
    const LODLevel *const last = first + mTable->mLevels.size();
    const LODLevel *const found =
        std::lower_bound(first, last, key, [](const LODLevel &level, int32_t k) { return level.size < k; });
    // ORIGINAL-BUG: past the largest size the last row answers; with no rows that reads the word before the storage.
    // Callers are expected to guard with IsEnabled(), which requires !mTable->mLevels.empty().
    if (found == last) return last[-1].level;
    return found->level;
}

bool cLODLevelsStore::IsEnabled() { return mUseLODs != 0 && !mTable->mLevels.empty(); }

int32_t cLODLevelsStore::GetOverride() { return mOverride; }

void cLODLevelsStore::Refresh()
{
    ScopedRef service{nullptr};
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(kSceneGraphService, cISceneGraphSystem::kIid, &service.mObject);
    void *const system = service.mObject;
    service.ReleaseObject(); // the framework keeps the system alive
    if (!system) return;

    NodeRange nodes;
    *reinterpret_cast<cSceneNodeRange *>(&nodes) = static_cast<cISceneGraphSystem *>(system)->GetSceneNodes();
    while (!nodes.AtEnd()) {
        {
            nRZSceneGraph::cBranchNodesIIDFilter filter(kShapeNodeIid);
            NodeRange children;
            static_cast<cICompositionTreeNode *>(nodes.mCursor->Get())->MakeIterator44(&children, 0u, &filter);
            while (!children.AtEnd()) {
                const cShapeRange list =
                    static_cast<cIShapeRefNode *>(static_cast<cICompositionTreeNode *>(children.mCursor->Get()))->GetShapes();
                for (cIShape **it = list.mFirst; it != list.mEnd; ++it) (*it)->UpdateLods();
                children.mCursor->Next();
            }
        }
        {
            nRZSceneGraph::cBranchNodesIIDFilter filter(kExtensionNodeIid);
            NodeRange children;
            static_cast<cICompositionTreeNode *>(nodes.mCursor->Get())->MakeIterator44(&children, 0u, &filter);
            while (!children.AtEnd()) {
                for (cISkinExtension *extension =
                         NextSkinExtension(static_cast<cIObjectGraphNode *>(children.mCursor->Get()), nullptr);
                     extension;
                     extension = NextSkinExtension(static_cast<cIObjectGraphNode *>(children.mCursor->Get()), extension)) {
                    const uint32_t count = extension->GetPairCount();
                    for (uint32_t i = 0; i < count; ++i)
                        if (cIGZUnknown *const item = extension->GetPairSecond(i))
                            static_cast<cIShape *>(item)->UpdateLods();
                }
                children.mCursor->Next();
            }
        }
        nodes.mCursor->Next();
    }
}

bool cLODLevelsStore::DoMessage(void *message)
{
    if (!message) return false;
    cIGZMessage2Standard *standard = nullptr;
    bool handled = false;
    if (static_cast<cIGZUnknown *>(message)->QueryInterface(kMessageIid, reinterpret_cast<void **>(&standard))) {
        const uint32_t type = standard->GetType();
        if (type == kOverrideSetting) {
            handled = true;
            if (standard && standard->HasData2()) {
                if (const uint32_t *const value = static_cast<const uint32_t *>(standard->GetVoid2())) {
                    mOverride = static_cast<int32_t>(value[1]);
                    if (mOverride == 0) {
                        mOverride = -1;
                        mUseLODs = 0;
                    } else {
                        mUseLODs = 1;
                    }
                    Refresh();
                }
            }
        } else if (type == kUseLODsSetting) {
            handled = true;
            if (standard && standard->HasData2()) {
                if (const uint8_t *const value = static_cast<const uint8_t *>(standard->GetVoid2())) {
                    const uint8_t use = value[4]; // stored as it came, not as a bool
                    if (use != mUseLODs) {
                        mUseLODs = use;
                        if (use) mOverride = cLODLevelsTable::kLevelLimit; // turned on: the finest level
                        Refresh();
                    }
                }
            }
        }
    }
    if (standard) standard->Release();
    return handled;
}

} // namespace nGZSceneGraph
