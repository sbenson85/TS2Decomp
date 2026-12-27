// nTSSG::cNHoodAutomata (lane 261216b): neighbourhood road automata track loader, path builder, and effect driver.
#include "ts/nTSSGNHoodAutomata.h"

#include "app/AppDebugger.h" // AllocateListNodes, DestroyStringListNodes
#include "app/AppInit.h"     // GetAppOptionList
#include "gz/cGZAny.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPropertySet.h"
#include "rz/RZTextParse.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StringKeyParser.h"
#include "rz/cGZAllocatorService.h"
#include "rz/cRZFile.h"
#include "rz/cRZIniFile.h"
#include "ts/cTSEffectsManager.h"

#include <new>

namespace nTSSG {

namespace {

constexpr float kTileWorldSize = 10.0f;
constexpr double kTileWorldSizeDouble = 10.0;
constexpr uint32_t kMaxTrackSplitParts = 40;

// Direction vectors (0: west, 1: south, 2: east, 3: north) and (exit - entry + 4) % 4 -> turn kind (0x2b4920).
constexpr int32_t kDirDx[4] = {-1, 0, 1, 0};
constexpr int32_t kDirDy[4] = {0, 1, 0, -1};
constexpr int32_t kDeltaToTurn[4] = {3, 2, 0, 1};

// Mapping from left-hand turn kind to source right-hand turn kind and direction offset (0x2b4ba0).
constexpr int32_t kReverseTurnMap[4] = {0, 2, 1, 3};
constexpr int32_t kReverseDirOffset[4] = {2, 3, 1, 0};

// RAII wrapper for a framework system service acquired into a ScopedRef and released via ScopedRef::ReleaseObject.
template <class Iface> struct ServiceRef {
    ScopedRef mRef{nullptr};

    ServiceRef(uint32_t serviceId, uint32_t interfaceId)
    {
        if (cIGZFrameWork *fw = RZFramework()) fw->GetSystemService(serviceId, interfaceId, &mRef.mObject);
    }
    ServiceRef(const ServiceRef &) = delete;
    ServiceRef &operator=(const ServiceRef &) = delete;
    ~ServiceRef() { mRef.ReleaseObject(); }

    Iface *Get() const { return static_cast<Iface *>(mRef.mObject); }
};

// Allocator-service-backed std::list<GZString> matching GetAppOptionList (0x1d0c60).
struct TrackOptionList {
    struct Node {
        Node *mNext;
        Node *mPrev;
        GZString mText;
    };
    static_assert(sizeof(Node) == 0x20, "std::list<std::string> node layout");

    appdebugger::ListHeader mList{nullptr, 0};

    TrackOptionList()
    {
        auto *sentinel = static_cast<Node *>(appdebugger::AllocateListNodes(1, 0));
        sentinel->mNext = sentinel;
        sentinel->mPrev = sentinel;
        mList.mHead = sentinel;
    }
    TrackOptionList(const TrackOptionList &) = delete;
    TrackOptionList &operator=(const TrackOptionList &) = delete;
    ~TrackOptionList()
    {
        appdebugger::DestroyStringListNodes(&mList, mList.mHead);
        FreeThroughAllocatorService(mList.mHead, 1);
    }

    const Node *Sentinel() const { return static_cast<const Node *>(mList.mHead); }
    bool Empty() const { return Sentinel() == Sentinel()->mNext; }
};

} // namespace

// 0x2b3c60
cNHoodAutomata::cNHoodAutomata() : mUnidentified60{}
{
    mMessageIds.insert(kRoadOccupantChangedMessage);
    mEffectName.mString.assign("nhoodRoadPath");
}

// 0x2b42c0 (deleting dtor 0x2b4400 is compiler-emitted)
cNHoodAutomata::~cNHoodAutomata()
{
    mUnidentified60.Destroy();
}

// 0x2b48b0
cINHoodAutomata *__cdecl cNHoodAutomata::Create()
{
    return new (std::nothrow) cNHoodAutomata;
}

// 0x2b5230 (secondary adjustor thunks 0x2b527b / 0x2b5283 are compiler-emitted)
bool cNHoodAutomata::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    void *face = nullptr;
    if (riid == kMessageTargetIid) {
        face = static_cast<cIGZMessageTarget2 *>(this);
    } else if (riid == kAutomataIid) {
        face = static_cast<cINHoodAutomata *>(this);
    } else {
        return rz::cRZUnknown::QueryInterface(riid, out);
    }
    *out = face;
    AddRef();
    return true;
}

uint32_t cNHoodAutomata::AddRef()
{
    return rz::cRZUnknown::AddRef();
}

uint32_t cNHoodAutomata::Release()
{
    return rz::cRZUnknown::Release();
}

// 0x2b49b0 (+8 slot 3)
bool cNHoodAutomata::Initialize()
{
    cITSGlobals *const globals = TSGlobals();
    mTerrain.Assign(globals->GetNeighborhoodTerrain());
    mOccupantManager.Assign(static_cast<cITSNHoodOccupantManager *>(globals->GetOccupantManager()));

    ServiceRef<cIGZPropertySetString> propSet(kPropertyServiceId, kPropertySetIid);
    gz::AnyBoolean carsOnRight(0);
    bool hasCarsOnRight = false;
    {
        GZServiceString key("carsOnRight");
        // ORIGINAL-BUG: 0x2b4a73 calls GetPropertyValue without checking whether propSet is null.
        hasCarsOnRight = propSet.Get()->GetPropertyValue(&key, &carsOnRight);
    }
    if (hasCarsOnRight) {
        mDriveOnLeft = (carsOnRight.mValue == 0) ? 1u : 0u;
    }

    LoadTrackConfig();
    RebuildPaths();

    ServiceRef<cIGZPropertyManagerString> notifier(kPropertyServiceId, kPropertyNotifierIid);
    {
        GZServiceString key("carsOnRight");
        gz::AnyBoolean defaultCarsOnRight(mDriveOnLeft == 0 ? 1 : 0);
        // ORIGINAL-BUG: 0x2b4b19 calls AddNotification without checking whether notifier is null.
        notifier.Get()->AddNotification(static_cast<cIGZMessageTarget2 *>(this), kCarsOnRightMessage, &key,
                                        &defaultCarsOnRight);
    }
    mMessageIds.AddNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    mInitialized = true;
    return true;
}

// 0x2b54e0 (+8 slot 4)
bool cNHoodAutomata::Shutdown()
{
    if (mInitialized) {
        mMessageIds.RemoveNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
        ServiceRef<cIGZPropertyManagerString> notifier(kPropertyServiceId, kPropertyNotifierIid);
        {
            GZServiceString key("carsOnRight");
            // ORIGINAL-BUG: 0x2b555d calls RemoveNotification without checking whether notifier is null.
            notifier.Get()->RemoveNotification(static_cast<cIGZMessageTarget2 *>(this), kCarsOnRightMessage, &key);
        }
        StopEffects();
        mOccupantManager.Reset();
        mTerrain.Reset();
        mInitialized = false;
    }
    return true;
}

// 0x2b51d0 (+8 slot 5)
void cNHoodAutomata::Update()
{
    if (mDirty) {
        StopEffects();
        mRoadPaths.clear();
        RebuildPaths();
    }
    if (mEnabled && mEffects.empty()) {
        StartEffects();
    }
}

// 0x2b5490 (+8 slot 6)
void cNHoodAutomata::SetCarsOnRight(bool carsOnRight)
{
    const uint32_t driveOnLeft = carsOnRight ? 0u : 1u;
    if (mDriveOnLeft != driveOnLeft) {
        mDriveOnLeft = driveOnLeft;
        StopEffects();
        mRoadPaths.clear();
        RebuildPaths();
    }
}

// 0x2b5480 (+8 slot 7; library tail-jump to std::basic_string<char>::assign 0x154bb0, not hooked)
void cNHoodAutomata::SetEffectName(const char *name)
{
    mEffectName.mString.assign(name);
}

// 0x2b4670 (+0xc slot 3)
bool cNHoodAutomata::DoMessage(void *message)
{
    if (!message) return false;
    cIGZMessage2Standard *stdMsg = nullptr;
    void *rawMsg = nullptr;
    const bool isStandard =
        static_cast<cIGZUnknown *>(message)->QueryInterface(cIGZMessage2Standard::kIid, &rawMsg);
    stdMsg = static_cast<cIGZMessage2Standard *>(rawMsg);

    bool handled = false;
    if (isStandard) {
        const uint32_t msgType = stdMsg->GetType();
        if (msgType == kRoadOccupantChangedMessage) {
            // ORIGINAL-BUG: 0x2b4718 calls QueryInterface on GetIGZUnknown() without a null check.
            cIGZUnknown *const occupant = stdMsg->GetIGZUnknown();
            void *roadFace = nullptr;
            if (occupant->QueryInterface(kRoadOccupantIid, &roadFace)) {
                mDirty = true;
            }
            if (roadFace) static_cast<cIGZUnknown *>(roadFace)->Release();
        } else if (msgType == kCarsOnRightMessage) {
            const auto *const propValue = static_cast<const gz::AnyBoolean *>(stdMsg->GetVoid2());
            if (propValue && mInitialized) {
                // Original computes `(propValue->mValue & 0xff) ^ 1`; agrees with `mValue != 0` on valid 0/1 booleans.
                SetCarsOnRight(propValue->mValue != 0);
            }
        }
        handled = true;
    }

    if (stdMsg) stdMsg->Release();
    return handled;
}

// 0x2b44d0
void cNHoodAutomata::RebuildPaths()
{
    if (!mOccupantManager) return;

    cTSNHoodRoadTileVector tiles;
    mRoadPaths.clear();
    const uint32_t groupCount = static_cast<uint32_t>(mOccupantManager->BuildRoadGroups(kMaxRoadGroups));
    mRoadPaths.resize(groupCount);
    for (uint32_t i = 0; i < groupCount; ++i) {
        if (mOccupantManager->GetRoadGroup(i, &tiles)) {
            BuildRoadGroupPath(tiles, mRoadPaths[i]);
        }
    }
    mDirty = false;
}

// 0x2b4420
void cNHoodAutomata::BuildRoadGroupPath(const cTSNHoodRoadTileVector &tiles, std::vector<AutomataPoint3> &outPath)
{
    if (tiles.size() < 3) return;
    outPath.clear();
    const size_t lastMid = tiles.size() - 2;
    for (size_t i = 1; i <= lastMid; ++i) {
        int32_t dir = 0;
        int32_t turn = 0;
        ResolveTileTurn(&tiles[i - 1], &tiles[i], &tiles[i + 1], &dir, &turn);
        AppendTileTrack(outPath, tiles[i], dir, turn);
    }
}

// 0x2b4770
void cNHoodAutomata::AppendTileTrack(std::vector<AutomataPoint3> &outPath, const cTSNHoodRoadTile &tile, int32_t dir,
                                     int32_t turn)
{
    // Precondition: BuildRoadGroupPath supplies contiguous road tiles so ResolveTileTurn yields dir in 0..3
    // (dir == 4 would index out of bounds, matching 0x2b4770).
    const int32_t trackIndex = turn + (dir + static_cast<int32_t>(mDriveOnLeft) * 4) * 4;
    const AutomataTrack &track = AutomataTracks()[static_cast<size_t>(trackIndex)];
    const float baseX = static_cast<float>(tile.x) * kTileWorldSize;
    const float baseY = static_cast<float>(tile.y) * kTileWorldSize;

    for (size_t i = 0; i < track.size(); ++i) {
        if (i == 0 && !outPath.empty()) continue;
        const float wx = baseX + track[i].x;
        const float wy = baseY + track[i].y;
        const float wz = mTerrain->GetInterpolatedHeight(wx, wy);
        outPath.push_back(AutomataPoint3{wx, wy, wz});
    }
}

// 0x2b5120
void cNHoodAutomata::StopEffects()
{
    if (mEffects.empty()) return;
    for (AutomataRef<cITSVisualEffectFull> &slot : mEffects) {
        if (slot) {
            slot->StopEffect(1);
            slot.Reset();
        }
    }
    mEffects.clear();
}

// 0x2b55f0
void cNHoodAutomata::StartEffects()
{
    if (!mEffects.empty()) StopEffects();

    auto *const effectsManager = static_cast<cITSEffectsManager *>(GetCachedEffectsManager());
    if (!effectsManager) return;

    mEnabled = true;
    const size_t pathCount = mRoadPaths.size();
    mEffects.resize(pathCount);
    for (size_t i = 0; i < pathCount; ++i) {
        mEffects[i].Reset();
        cITSVisualEffectFull *effect = nullptr;
        if (effectsManager->CreateVisualEffect(mEffectName.mString.c_str(), &effect)) {
            mEffects[i].mObject = effect;
            const std::vector<AutomataPoint3> &path = mRoadPaths[i];
            // ABI boundary: EventAlias(0xe, ...) takes `count` packed (x, y, z) float triples (sizeof(AutomataPoint3) == 12).
            effect->EventAlias(kPathEventKind, reinterpret_cast<const float *>(path.data()),
                               static_cast<uint32_t>(path.size()));
            effect->StartEffect(0);
        }
    }
}

// 0x2b4ce0
void __cdecl cNHoodAutomata::LoadTrackConfig()
{
    if (AutomataTracksLoaded()) return;

    cRZIniFile ini;
    cRZString path;
    TrackOptionList paths;
    appinit::GetAppOptionList(kTrackConfigOptionId, &paths.mList, 1, 0, -1);

    if (!paths.Empty()) {
        const TrackOptionList::Node *const first = paths.Sentinel()->mNext;
        const TrackOptionList::Node *node = paths.Sentinel();
        do {
            node = node->mPrev;
            path.mString.assign(node->mText.c_str());
            if (cRZFile::PathExists(path)) {
                ini.SetPath(path);
                AutomataTrackTable &tracks = AutomataTracks();
                tracks.clear();
                tracks.resize(kTrackCount);

                cRZString section("AutomataTracks");
                ini.ForEachKey(section, &cNHoodAutomata::ParseTrackKey, nullptr);

                // Rotate base direction-0 tracks (0..3) into directions 1, 2, 3 (4..15).
                for (size_t dir = 1; dir < 4; ++dir) {
                    for (size_t turn = 0; turn < 4; ++turn) {
                        const AutomataTrack &src = tracks[turn];
                        AutomataTrack &dst = tracks[dir * 4 + turn];
                        dst.resize(src.size());
                        for (size_t i = 0; i < src.size(); ++i) {
                            if (dir == 1) {
                                dst[i].x = src[i].y;
                                dst[i].y = kTileWorldSize - src[i].x;
                            } else if (dir == 2) {
                                dst[i].x = kTileWorldSize - src[i].x;
                                dst[i].y = kTileWorldSize - src[i].y;
                            } else {
                                dst[i].x = kTileWorldSize - src[i].y;
                                dst[i].y = src[i].x;
                            }
                        }
                    }
                }
            }
        } while (node != first);

        // ORIGINAL-BUG: 0x2b5085 calls BuildLeftHandTracks even if no listed INI file existed (tracks.size() < 32),
        // crashing on an unpopulated table with a non-empty option list in both the original and ours.
        BuildLeftHandTracks();
        AutomataTracksLoaded() = true;
    }
}

// 0x2b5290
void __cdecl cNHoodAutomata::ParseTrackKey(const cIGZString *key, const cIGZString *value, void *)
{
    cRZString valueCopy(value->Data(), value->Strlen());
    const uint32_t trackIndex = StringKeyParser::ParseNumber(key->ToChar());
    // ORIGINAL-BUG: 0x2b5290 indexes AutomataTracks()[trackIndex] (`DAT_a10d9114 + trackIndex * 0xc`) without
    // bounds-checking against AutomataTracks().size(); 0x2b57f0 / 0x299660 only resize the inner 8-byte AutomataTrack.
    AutomataTrack &track = AutomataTracks()[trackIndex];
    track.clear();

    cRZString parts[kMaxTrackSplitParts];
    uint32_t count = kMaxTrackSplitParts;
    rztext::SplitText(valueCopy.mString.c_str(), static_cast<uint32_t>(valueCopy.mString.size()), ',', parts, &count);
    if ((count & 1u) == 0) {
        const uint32_t numPoints = count >> 1;
        track.resize(numPoints);
        for (uint32_t i = 0; i < numPoints; ++i) {
            const double x = rztext::ParseDouble(parts[i * 2].mString.c_str());
            track[i].x = static_cast<float>(x * kTileWorldSizeDouble);
            const double y = rztext::ParseDouble(parts[i * 2 + 1].mString.c_str());
            track[i].y = static_cast<float>((1.0 - y) * kTileWorldSizeDouble);
        }
    }
}

// 0x2b4ba0
void __cdecl cNHoodAutomata::BuildLeftHandTracks()
{
    AutomataTrackTable &tracks = AutomataTracks();
    for (int32_t turn = 0; turn < 4; ++turn) {
        const int32_t srcTurn = kReverseTurnMap[turn];
        const int32_t dirOffset = kReverseDirOffset[turn];
        for (int32_t dir = 0; dir < 4; ++dir) {
            const int32_t srcDir = (dir + dirOffset) % 4;
            const AutomataTrack &src = tracks[static_cast<size_t>(srcDir * 4 + srcTurn)];
            AutomataTrack &dst = tracks[static_cast<size_t>(16 + dir * 4 + turn)];
            const size_t n = src.size();
            dst.resize(n);
            for (size_t i = 0; i < n; ++i) {
                dst[i] = src[n - 1 - i];
            }
        }
    }
}

// 0x2b4920
void __cdecl cNHoodAutomata::ResolveTileTurn(const cTSNHoodRoadTile *prev, const cTSNHoodRoadTile *curr,
                                             const cTSNHoodRoadTile *next, int32_t *outDir, int32_t *outTurn)
{
    const int32_t inDx = prev->x - curr->x;
    const int32_t inDy = prev->y - curr->y;
    int32_t entryDir = 0;
    while (entryDir < 4 && (inDx != kDirDx[entryDir] || inDy != kDirDy[entryDir])) {
        ++entryDir;
    }
    // No-match leaves entryDir == 4 (caller supplies adjacent road tiles, so 0..3 in valid game states).
    *outDir = entryDir;

    const int32_t outDx = next->x - curr->x;
    const int32_t outDy = next->y - curr->y;
    int32_t exitDir = 0;
    while (exitDir < 4) {
        if (outDx == kDirDx[exitDir] && outDy == kDirDy[exitDir]) break;
        ++exitDir;
    }

    const int32_t delta = (exitDir - *outDir + 4) % 4;
    *outTurn = kDeltaToTurn[delta];
}

cNHoodAutomata *__fastcall cNHoodAutomataAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cNHoodAutomata();
}

} // namespace nTSSG
