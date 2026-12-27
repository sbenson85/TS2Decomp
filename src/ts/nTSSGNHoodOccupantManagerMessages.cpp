// nTSSG::cNHoodOccupantManager (lane GO): the message handler and the occupant refresh, highlight and text helpers.
// Split from one file along these concerns; the shared helpers are in nTSSGNHoodOccupantManagerInternal.h.
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/cITSWeatherInfo.h"
#include "sg/DetailObject.h"
#include "sg/cRenderGroupNameIterator.h" // RenderGroupRegistry
#include "std/StdInstances.h"
#include "ts/nTSSGNHoodOccupantManager.h"
#include "ts/nTSSGNHoodOccupantManagerInternal.h"
#include "rz/Singleton_20ddfb.h"

namespace nTSSG {

using namespace occupant_detail;

namespace {

// The message ids DoMessage handles (Initialize listens for these, and the property notifier sends the fade watch id).
constexpr uint32_t kMsgOccupantAdded = 0x0d6429da;
constexpr uint32_t kMsgOccupantChanged = 0x4c095286;
constexpr uint32_t kMsgOccupantRemoved = 0x2c7812db;
constexpr uint32_t kMsgOccupantHighlight = 0x4d501e65;
constexpr uint32_t kMsgOccupantUnhighlight = 0x6d501e6e;
constexpr uint32_t kMsgTextsChanged = 0x2d5c6e19;
constexpr uint32_t kMsgFxCubeSetting = 0xed5c6df0;
constexpr uint32_t kMsgRebuild = 0xb23b7d66;
constexpr uint32_t kMsgRebuildInMode = 0xb23b7d6f;
constexpr uint32_t kMsgModeChanged = 0x522ced95;

constexpr uint32_t kStandardMessageIid = 0x65297976;
constexpr uint32_t kOccupantIid = 0x0bfeb839;

// The message's object as an occupant (QI 0x0bfeb839 into `occupant`).
bool MessageOccupant(cIGZMessage2Standard *standard, SGCountedRef &occupant)
{
    return occupant.Resolve(standard->GetIGZUnknown(), kOccupantIid);
}

} // namespace

namespace occupant_detail {
// The render-group registry (0xaeb370, ours: sg/cRenderGroupManager.cpp): the bit of the "ShapeColor" group.
uint32_t ShapeColorMask()
{
    const uint32_t bit = nGZSceneGraph::RenderGroupRegistry()->BitOfName("ShapeColor");
    return 1u << (bit & 31);
}
} // namespace occupant_detail

// 0x2a7670.
bool cNHoodOccupantManager::DoMessage(void *message)
{
    if (!message) return false;
    SGCountedRef standard;
    if (!standard.Resolve(static_cast<cIGZUnknown *>(message), kStandardMessageIid))
        return false;
    auto *msg = static_cast<cIGZMessage2Standard *>(standard.mObject);
    bool rebuild = false;
    switch (msg->GetType()) {
    case kMsgOccupantAdded:
        if (mDirty) {
            SGCountedRef occupant;
            if (MessageOccupant(msg, occupant)) {
                AddOccupant(occupant.mObject);
            }
        }
        break;
    case kMsgOccupantRemoved:
        if (mDirty) {
            SGCountedRef occupant;
            if (MessageOccupant(msg, occupant)) {
                RemoveOccupant(occupant.mObject);
            }
        }
        break;
    case kMsgOccupantChanged:
        if (mDirty) {
            SGCountedRef occupant;
            if (MessageOccupant(msg, occupant)) {
                if (OccupantType(occupant.mObject) == 1 || OccupantType(occupant.mObject) == 2)
                    mFloraPending = 1;
                RefreshOccupant(occupant.mObject);
            }
        }
        break;
    case kMsgOccupantHighlight: {
        SGCountedRef occupant;
        if (MessageOccupant(msg, occupant))
            HighlightOccupant(occupant.mObject, msg->GetData1());
        break;
    }
    case kMsgOccupantUnhighlight: {
        SGCountedRef occupant;
        if (MessageOccupant(msg, occupant)) ClearOccupantHighlight(occupant.mObject);
        break;
    }
    case kMsgTextsChanged:
        ApplyTexts();
        break;
    case kMsgFxCubeSetting:
        ApplyFxCubeSetting();
        break;
    case kFadeDistanceWatchId: {
        if (!msg->HasData2()) break;
        const auto *value = static_cast<const int32_t *>(msg->GetVoid2());
        if (!value) break;
        const int32_t distance = value[1];
        mFadeDistanceSq = uint32_t(distance) * uint32_t(distance); // wraps, as the original's imul does
        if (mFadeDistanceSq) break;
        // no fading: every faded prop back to full colour
        const uint32_t mask = ShapeColorMask();
        for (SGNodeEntry *entry = mNodes.data(), *end = entry + mNodes.size(); entry != end; ++entry) {
            cIGZUnknown *node = entry->mNode.mObject;
            const uint8_t faded = entry->mFaded;
            if (node) node->AddRef();
            SGCountedRef shape;
            if (shape.Resolve(node, kShapeNodeIid) && faded) {
                const float opaque[4] = {1.0f, 1.0f, 1.0f, 1.0f};
                SetNodeColor(AsRenderable(shape.mObject), 0, opaque);
                ChangeNodeFlags(AsRenderable(shape.mObject), 0, mask);
                entry->mFaded = 0;
            }
            shape.Reset();
            if (node) node->Release();
        }
        break;
    }
    case kMsgModeChanged: {
        auto *weather = As<ifaces::cITSWeatherInfo>(TSGlobals()->GetWeatherInfo());
        rebuild = weather->GetSeason() == 3 && weather->GetPrecipitationKind() == 1;
        break;
    }
    case kMsgRebuild:
        rebuild = true;
        break;
    case kMsgRebuildInMode: {
        auto *weather = As<ifaces::cITSWeatherInfo>(TSGlobals()->GetWeatherInfo());
        const uint32_t value = msg->GetData2();
        rebuild = weather->GetSeason() == 3 && (weather->GetPrecipitationKind() == 1 || value == 1);
        break;
    }
    default:
        return false;
    }
    // built for one lot only: everything again
    if (rebuild && !mBuildAll) BuildScene(0);
    return true;
}

// 0x2a9ba0.
void cNHoodOccupantManager::RefreshOccupant(cIGZUnknown *occupant)
{
    if (!OccupantNode(occupant) && OccupantType(occupant) != 1 && OccupantType(occupant) != 2)
        return;
    RemoveOccupant(occupant);
    AddOccupant(occupant);
}

// 0x2a8040.
void cNHoodOccupantManager::HighlightOccupant(cIGZUnknown *occupant, uint32_t argb)
{
    void *node = OccupantNode(occupant);
    if (!node) return;
    const uint32_t mask = ShapeColorMask();
    const float color[4] = {float(int32_t(argb >> 24)) / 255.0f, float(int32_t((argb >> 16) & 0xff)) / 255.0f,
                            float(int32_t((argb >> 8) & 0xff)) / 255.0f, float(int32_t(argb & 0xff)) / 255.0f};
    SetNodeColor(AsRenderable(node), 0, color);
    ChangeNodeFlags(AsRenderable(node), mask, 0);
}

// 0x2a8e30.
void cNHoodOccupantManager::ClearOccupantHighlight(cIGZUnknown *occupant)
{
    void *node = OccupantNode(occupant);
    if (!node) return;
    ChangeNodeFlags(AsRenderable(node), 0, ShapeColorMask());
}

// 0x2a9260.
void cNHoodOccupantManager::ApplyTexts()
{
    if (!mFxCubePart.mObject) return; // the held part is a shape (PrepareBuildAll stores the shape's first part)
    for (SGTextPair *pair = mTexts.data(), *end = pair + mTexts.size(); pair != end; ++pair) {
        const char *first = pair->mFirst.mString.ToChar();
        const char *second = pair->mSecond.mString.ToChar();
        static_cast<nGZSceneGraph::cIShape *>(mFxCubePart.mObject)->BindMaterial(second, first);
    }
}

// 0x2a8020.
void cNHoodOccupantManager::ApplyFxCubeSetting()
{
    if (cIGZUnknown *ref = mFxCubePart.mObject)
        static_cast<nGZSceneGraph::cIShape *>(ref)->BindMaterialToAllSubsets("Null");
}

// ---- adapters ----

using Adapters = cNHoodOccupantManagerAdapters;
using Self = cNHoodOccupantManager;

bool __fastcall Adapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    __assume(face != nullptr);
    [[msvc::forceinline_calls]] return static_cast<Self &>(*face).Self::DoMessage(message);
}

} // namespace nTSSG
