#pragma once
// What lot_tick does with a loaded lot, and what it writes down about it: the lines the digest is taken from.
//
//  1. rooms:    the lot's rooms with their free tiles, and the ways between them (the room graph, doors included).
//  2. objects:  shipped objects are made from their definitions, put on the lot and given their main trees.
//  3. sim:      a sim is made the same way, with its needs, learned behaviours and routing.
//  4. ticks:    the clock runs every object's trees and the sim's; needs decay.
//  5. autonomy: the sim gathers what the objects offer it, runs the check trees, scores the offers and picks one.
//
// tests/lot_tick_acceptance.cpp runs the same steps with the original's objects and compares the lines. All that
// differs between the two sides comes in through Kit; everything else goes through the objects' virtual slots.
#include "lot_tick_world.h"
#include "ts/cTSLearnedBehavior.h"
#include "ts/cTSStringSetInternal.h"

#include <algorithm>
#include <bit>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace lottick {

// One side's own code: how it makes things, and the members that are not virtual.
struct Kit {
    lotworld::Parts parts;
    std::function<cTSObject *(cITSObjectSelector *, ObjectRegistry *)> makeObject;
    std::function<cTSPerson *(cITSObjectSelector *, ObjectRegistry *)> makePerson;
    std::function<cEdithObjectRoomConnectivityGraph *(ifaces::ObjectModule *)> makeRoomGraph;
    std::function<void(cEdithObjectRoomConnectivityGraph *)> deleteRoomGraph;
    std::function<bool(cTSObjectFolder *, uint32_t group, uint16_t instance, void **selector)> loadObject;
    std::function<uint32_t(PrimPersonObject *, void *frame, const PrimParamView *)> findBestAction; // primitive 3
};

struct ShippedObject {
    const char *name;
    uint32_t group;
    uint16_t instance;
};

// The objects the sim may choose from (objects.package).
constexpr ShippedObject kCandidates[] = {
    {"fridge", 0x7f9eeb81, 0x41a7}, {"toilet", 0x7fcebb6a, 0x41a7},   {"bookcase", 0x7f95723d, 0x41ab},
    {"tv", 0x7f2785fb, 0x41a9},     {"shower", 0x7fca8d20, 0x41a7}, {"chess", 0x7f1e93ed, 0x41a7},
    {"easel", 0x7f366fcf, 0x41a7},  {"chair", 0x7f0ebb9f, 0x41ac},
};
// The leading tile of an open arch.
constexpr ShippedObject kDoor = {"arch", 0x7f0e3641, 0x41ab};
// A sim without a family (PersonGlobals' trees and slots).
constexpr ShippedObject kSim = {"sim", 0x7f56568b, 0x80};

class Scenario {
public:
    Scenario(lotworld::LotWorld &lot, const Kit &kit) : mLot(lot), mKit(kit) {}

    const char *Error() const { return mError.c_str(); }
    const std::vector<std::string> &Lines() const { return mLines; }
    // The run in one line: how many lines, their digest and the sim's choice.
    std::string SummaryLine() const
    {
        return Text("%u answers, digest %016llx; the sim chose %s", unsigned(mLines.size()),
                    static_cast<unsigned long long>(Digest()), mChoice.c_str());
    }
    uint64_t Digest() const // FNV-1a, over every line and its end
    {
        uint64_t hash = 0xcbf29ce484222325;
        const auto add = [&](char c) { hash = (hash ^ static_cast<uint8_t>(c)) * 0x100000001b3; };
        for (const std::string &line : mLines) {
            for (const char c : line) add(c);
            add('\n');
        }
        return hash;
    }

    // The simulation's side of the globals, once the lot is loaded and its routing runs.
    bool Start()
    {
        cTSGlobals &globals = mLot.Globals();
        mLoadedNeighbourhood = reinterpret_cast<cIGZUnknown *>(globals.GetNeighborhood());
        mLoadedObjects = reinterpret_cast<cIGZUnknown *>(globals.GetObjectTable());
        mLoadedGameState = reinterpret_cast<cIGZUnknown *>(globals.GetGameStateController());
        mLoadedClock = reinterpret_cast<cIGZUnknown *>(globals.GetSimulator());
        mNeighbourhood.SetLoaded(reinterpret_cast<ifaces::cITSNeighborhood *>(globals.GetNeighborhood()));
        globals.SetNeighborhood(&mNeighbourhood);
        globals.SetObjectTable(&mModule);
        mGameState.SetLotInfo(static_cast<ifaces::cITSGameStateController *>(globals.GetGameStateController())->GetNeighborhoodSubInfo());
        globals.mGameStateController.Assign(&mGameState);
        // The shipped texts are read in English, as the string sets keep it once they have asked the language service.
        tsstringset_detail::CurrentLanguageCache() = 0;
        return StartFolder();
    }

    // One run, from an empty lot to an empty lot.
    bool Run()
    {
        mLines.clear();
        mTiles.clear();
        ReadRooms();
        if (!StartNeighbours() || !StartClock() || !MakeObjects() || !MakeDoors()) return false;
        BuildRoomGraph();
        if (!MakeSim()) return false;
        AskRooms();
        return RunClock() && Choose() && TakeDown();
    }

    // Gives the globals back what they held.
    void Stop()
    {
        cTSGlobals &globals = mLot.Globals();
        globals.SetObjectDefTable(nullptr);
        globals.SetObjectTable(mLoadedObjects);
        globals.SetNeighborhood(mLoadedNeighbourhood);
        globals.mGameStateController.Assign(mLoadedGameState);
        mFolder->Release();
    }

private:
    struct Tile {
        int32_t x, y, floor; // the ground floor is 0
    };

    static std::string Text(const char *format, ...)
    {
        char text[512];
        va_list arguments;
        va_start(arguments, format);
        std::vsnprintf(text, sizeof text, format, arguments);
        va_end(arguments);
        return text;
    }
    static cITSObject *Face(void *object) { return static_cast<cTSObject *>(object); }
    bool Fail(const std::string &why)
    {
        mError = why;
        return false;
    }
    void Record(const char *format, ...)
    {
        char line[1024];
        va_list arguments;
        va_start(arguments, format);
        std::vsnprintf(line, sizeof line, format, arguments);
        va_end(arguments);
        mLines.emplace_back(line);
    }

    bool StartFolder()
    {
        cITSObjectFolder *folder = nullptr;
        if (!Make(cTSObjectFolder::kClassId, cTSObjectFolder::kFolderIid, &folder)) return false;
        mFolder = static_cast<cTSObjectFolder *>(folder);
        // The objects' shared trees, which the folder's Init opens before it loads every object there is.
        cRZString shared("global");
        cITSObjectFileRef *file = nullptr;
        if (!Make(lotworld::kFileRefClass, lotworld::kFileRefIid, &file)) return false;
        file->Open(nTSWorld::PersistSystem()->GetGroupIdForPath(&shared), 4);
        file->SetName(&shared);
        mFolder->mFramework.Assign(file);
        file->Release();
        mFolder->mLoaded = true; // as Init leaves it
        mLot.Globals().SetObjectDefTable(folder);
        return true;
    }

    template <class T>
    bool Make(uint32_t classId, uint32_t interfaceId, T **out)
    {
        void *face = nullptr;
        if (!mKit.parts.makeClass(classId, interfaceId, &face) || !face) return Fail(Text("no class %08x", classId));
        *out = static_cast<T *>(face);
        return true;
    }

    // The neighbourhood's sims, families and family trees, of which there are none yet.
    bool StartNeighbours()
    {
        constexpr uint32_t kFamilyManagerInterface = 0x0c1e4682;
        if (!Make(cTSNeighborManager::kClassId, neighbor_ids::kManagerIid, &mNeighbours) ||
            !Make(kFamilyManagerClass, kFamilyManagerInterface, &mFamilies) ||
            !Make(cTSFamilyRelationshipArray::kClassId, cTSFamilyRelationshipArray::kInterfaceId, &mFamilyTrees))
            return false;
        mLot.Globals().SetNeighborManager(mNeighbours);
        mLot.Globals().SetFamilyManager(mFamilies);
        mLot.Globals().SetUnidentified84(mFamilyTrees);
        return true;
    }

    bool StartClock()
    {
        if (!Make(cTSSimulator::kClsid, cITSSimulator::kIid, &mClock)) return false;
        mLot.Globals().SetSimulator(mClock);
        return true;
    }

    int16_t RoomAt(int32_t x, int32_t y, int32_t floor)
    {
        const nTSWorld::WorldPoint centre = {float(x) + 0.5f, float(y) + 0.5f, floor};
        return mLot.World()->GetPartitions()->GetRoomAtPosition(&centre.x, kRoomKind, true);
    }

    // Every room of the lot with its tiles, floor by floor and row by row.
    void ReadRooms()
    {
        nTSWorld::RoomIdSet rooms;
        mLot.World()->GetPartitions()->GetRooms(kRoomKind, &rooms);
        for (int32_t floor = 0; floor < kFloors; ++floor)
            for (int32_t y = 0; y < kLotTiles; ++y)
                for (int32_t x = 0; x < kLotTiles; ++x)
                    if (const int16_t room = RoomAt(x, y, floor); room > 0) mTiles[room].push_back({x, y, floor});
        for (const auto room : rooms) {
            const std::vector<Tile> &tiles = mTiles[int16_t(room)];
            Record("room %d: floor %d, %u tiles", int(room), tiles.empty() ? -1 : int(tiles[0].floor), unsigned(tiles.size()));
        }
    }

    cITSObjectSelector *Select(const ShippedObject &shipped)
    {
        void *selector = nullptr;
        mKit.loadObject(mFolder, shipped.group, shipped.instance, &selector);
        if (!selector) Fail(std::string("no shipped object: ") + shipped.name);
        return static_cast<cITSObjectSelector *>(selector);
    }

    static void Place(cITSObject *object, const Tile &tile)
    {
        int32_t position[2] = {(tile.x << 16) | 0x8000, (tile.y << 16) | 0x8000};
        object->SetFixedPosition(position, uint32_t(tile.floor + 1), 0);
    }

    cITSObject *MakeObject(const ShippedObject &shipped, ModelPart *model)
    {
        cITSObjectSelector *const selector = Select(shipped);
        if (!selector) return nullptr;
        cTSObject *const object = mKit.makeObject(selector, mModule.Registry());
        static_cast<cIEdithObject *>(object)->AddComponent(ModelPart::kComponentId, model);
        cITSObject *const face = Enter(object);
        // Only leading tiles are made here, so each object leads itself.
        reinterpret_cast<ifaces::cTSObject *>(object)->SetAttribute(kLeadTile, face->GetObjectId());
        return face;
    }
    // Gives a new object its number and its place in the table of objects, then starts it.
    cITSObject *Enter(cTSObject *object)
    {
        cITSObject *const face = object;
        face->AddRef();
        face->SetObjectId(mModule.NextNumber());
        mModule.Add(reinterpret_cast<ifaces::cTSObject *>(object));
        face->InitializeObject(0);
        return face;
    }

    bool MakeObjects()
    {
        std::vector<const std::vector<Tile> *> rooms;
        for (const auto &[room, tiles] : mTiles)
            if (tiles.size() >= 4) rooms.push_back(&tiles);
        if (rooms.empty()) return Fail("the lot has no rooms");
        uint32_t next = 0;
        for (const ShippedObject &shipped : kCandidates) {
            cITSObject *const object = MakeObject(shipped, &mModel);
            if (!object) return false;
            const std::vector<Tile> &tiles = *rooms[next % rooms.size()];
            object->RestartMainTree();
            Place(object, tiles[(tiles.size() / 2 + next / rooms.size()) % tiles.size()]);
            ++next;
            object->NotifyObjectEvent(kInitEvent, 0, nullptr, 0, false);
            Record("object %s: number %u in room %d", shipped.name, unsigned(object->GetObjectId()),
                   int(reinterpret_cast<ifaces::cTSObject *>(object)->GetOwnerId()));
        }
        return true;
    }

    // Puts a door in the first place where it joins two rooms of the ground floor that no door joins yet, until there is
    // no such place.
    bool MakeDoors()
    {
        std::map<int32_t, int32_t> joined; // room -> the room that stands for all it is joined with
        const auto representative = [&](int32_t room) {
            while (joined.count(room) && joined[room] != room) room = joined[room];
            return room;
        };
        // Each door joins two groups of rooms, the outside being one more, so the ground floor needs one door a room.
        size_t missing = 0;
        for (const auto &[room, tiles] : mTiles) missing += !tiles.empty() && tiles[0].floor == 0;
        cITSObject *door = nullptr;
        for (int32_t y = 1; y + 1 < kLotTiles; ++y)
            for (int32_t x = 1; x + 1 < kLotTiles && missing > 0; ++x) {
                const int16_t here = RoomAt(x, y, 0);
                bool atWall = false;
                for (const auto [dx, dy] : {std::pair(1, 0), {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {-1, -1}, {1, -1}, {-1, 1}})
                    atWall |= RoomAt(x + dx, y + dy, 0) != here;
                if (!atWall) continue;
                if (!door && !(door = MakeObject(kDoor, &mDoorModel))) return false;
                for (uint32_t facing = 0; facing < 8; facing += 2) {
                    reinterpret_cast<ifaces::cTSObject *>(door)->SetAttribute(kFacing, facing);
                    Place(door, {x, y, 0});
                    std::vector<TSRoomPortalLink> links;
                    door->AppendRoomPortalLinks(&links, door->GetObjectId());
                    if (links.empty() || representative(links[0].mFromRoom) == representative(links[0].mToRoom)) continue;
                    joined[representative(links[0].mFromRoom)] = representative(links[0].mToRoom);
                    mModule.AddPortal(reinterpret_cast<ifaces::cTSObject *>(door));
                    Record("door: number %u at %d,%d facing %u joins %d and %d", unsigned(door->GetObjectId()), x, y, facing,
                           int(links[0].mFromRoom), int(links[0].mToRoom));
                    door = nullptr;
                    --missing;
                    break;
                }
            }
        return true;
    }

    void BuildRoomGraph()
    {
        mGraph = mKit.makeRoomGraph(mModule.Interface());
        mModule.SetRoomGraph(mGraph);
        mGraph->Rebuild();
        for (const auto &node : mGraph->mNodes) {
            std::string ways;
            for (const auto &edge : node.mEdges)
                ways += Text(" %d by %d", int(mGraph->mNodes[edge.mToNode].mRoomId), int(edge.mPortalObjectId));
            Record("graph room %d:%s", int(node.mRoomId), ways.c_str());
        }
    }

    bool MakeSim()
    {
        cITSObjectSelector *const selector = Select(kSim);
        if (!selector) return false;
        cTSPerson *const person = mKit.makePerson(selector, mModule.Registry());
        mSim = person;
        if (!Make(cTSInventory::kClassId, cTSInventory::kSerializableInterfaceId, &mInventory)) return false;
        mNeighbourhood.SetSimInventory(mInventory);
        mPerson = &person->mITS;
        static_cast<cIEdithObject *>(person)->AddComponent(ModelPart::kComponentId, &mModel);
        cITSObject *const face = Enter(person);
        mModule.AddPerson(reinterpret_cast<ifaces::cITSPerson *>(mPerson));
        auto *const neighbour = static_cast<cITSNeighbor *>(mNeighbours->CreateNeighbor(selector));
        if (!neighbour) return Fail("no neighbour");
        mPerson->SetNeighborId(neighbour->GetId());
        mPerson->SetPersonData(kAgeData, kAdult, 1); // as cTSNeighborhood::CopyNeighborToPerson starts a new neighbour
        face->RestartMainTree();
        const std::vector<Tile> &tiles = mTiles[4];
        Place(face, tiles[3]);
        face->NotifyObjectEvent(kInitEvent, 0, nullptr, 0, false);
        RecordNeeds("sim made");
        return true;
    }

    void RecordNeeds(const char *when)
    {
        std::string needs;
        for (uint32_t motive = 0; motive < kMotives; ++motive)
            needs += Text(" %08x", std::bit_cast<uint32_t>(mPerson->GetMotive(motive)));
        Record("%s: needs%s", when, needs.c_str());
    }

    void RecordObjects(const char *when)
    {
        std::string objects;
        for (void *const object : mModule.Objects()) {
            const auto &data = static_cast<cTSObject *>(object)->mData;
            objects += Text(" %08x", Hash32(data, sizeof data));
        }
        Record("%s: objects%s", when, objects.c_str());
    }

    // Where each object's trees stand, from the main tree inwards: tree@node, the stack object, the arguments and locals.
    void RecordTrees(const char *when)
    {
        for (void *const object : mModule.Objects()) {
            std::string trees;
            for (const auto &held : static_cast<cTSObject *>(object)->mStack.mFrames) {
                const auto *const frame = reinterpret_cast<const cTSTreeStackElem *>(held.get()->Self());
                trees += Text(" %x@%u(%u", frame->mTreeWord, frame->mNodeIndex, frame->mStackObjectId);
                for (const uint16_t value : frame->mArgs) trees += Text(" %x", value);
                trees += ";";
                for (const uint16_t value : frame->mLocals) trees += Text(" %x", value);
                trees += ")";
            }
            Record("%s: trees of object %d:%s", when, int(Face(object)->GetObjectId()), trees.c_str());
        }
    }

    bool RunClock()
    {
        auto *const clock = static_cast<cTSSimulator *>(mClock);
        // A new simulator's counters hold whatever its memory held (ours are clear), until the game resets it.
        std::fill(std::begin(clock->mGlobals), std::end(clock->mGlobals), int16_t(0));
        clock->mFunds = clock->mPendingFunds = 0;
        clock->mTicks = 0;
        clock->mObjectIndex = 0;
        clock->mTickFlags = kAnimateAndSimulate;
        clock->mSeed = kClockSeed;
        clock->mGlobals[kHour] = kMorning;
        for (int32_t tick = 1; tick <= kTicks; ++tick) {
            mClock->AdvanceTime();
            // The lot is no family's, so the sim's main tree stands it still and stops its needs. They go on here.
            if (tick == 1) mPerson->SetPersonData(kNeedsStopped, 0, 1);
            if (tick % kTicksPerRecord != 0) continue;
            const std::string when = Text("tick %d, minute %d", tick, mModule.Minutes());
            RecordNeeds(when.c_str());
            RecordObjects(when.c_str());
            RecordTrees(when.c_str());
        }
        // The objects' wear, which the game takes off once in a while.
        for (void *const object : mModule.Objects()) static_cast<cTSObject *>(object)->DecayNeedStep();
        RecordObjects("worn");
        // Every tree has run without an error, and every tick has run every object.
        if (mModule.Errors() != 0) return Fail(Text("%d trees stopped with an error", mModule.Errors()));
        return mModule.Ticks() == kTicks || Fail(Text("only %d ticks ran", mModule.Ticks()));
    }

    // The rooms the sim gets to from each room, by the graph.
    void AskRooms()
    {
        for (const auto &[from, tiles] : mTiles) {
            ReachableRoomSet reached;
            const bool known = mGraph->CollectReachableRooms(reinterpret_cast<ifaces::cITSPerson *>(mPerson), from, &reached);
            std::string rooms;
            for (const int32_t room : std::set<int32_t>(reached.begin(), reached.end())) rooms += Text(" %d", room);
            Record("reach from room %d: %s%s", int(from), known ? "known" : "unknown", rooms.c_str());
        }
    }

    // The sim looks for what helps with the needs that are worst, as its main tree has it do (primitive 3).
    bool Choose()
    {
        auto *const search = reinterpret_cast<PrimPersonObject *>(mSim);
        cTSTreeStackElem frame;
        const PrimParamView worstNeeds = {};
        const uint32_t started = mKit.findBestAction(search, &frame, &worstNeeds);
        for (const ActionRecord &choice : search->mChoices)
            Record("offer: object %u entry %u score %08x distance %08x", choice.mStackObjectId, choice.mEntryIndex,
                   std::bit_cast<uint32_t>(choice.mScore), std::bit_cast<uint32_t>(choice.mDistance));
        Record("search: %d checked, %d accepted, started %u", search->mCheckedCount, search->mAcceptedCount, started);
        const ActionRecord *const chosen = search->mChosen;
        if (!chosen || !started) return Fail("the sim chose nothing");
        if (mModule.Errors() != 0) return Fail(Text("%d check trees stopped with an error", mModule.Errors()));
        const uint32_t number = chosen->mStackObjectId;
        const char *const chosenLabel =
            (number >= 1 && number <= std::size(kCandidates))
                ? kCandidates[number - 1].name
                : (number == static_cast<uint32_t>(Face(mSim)->GetObjectId()) ? "the sim itself" : "door");
        mChoice = Text("%s, interaction %u, score %08x", chosenLabel,
                       chosen->mEntryIndex, std::bit_cast<uint32_t>(chosen->mScore));
        Record("chosen: %s", mChoice.c_str());
        return true;
    }

    // False when something still holds an object that should be gone.
    bool TakeDown()
    {
        const std::vector<void *> objects = mModule.Objects();
        for (void *const object : objects) Face(object)->Detach();
        // A sim's learned behaviours hold the sim that holds them, and Detach does not part the two.
        mSim->mITS.mLearnedBehaviors.Get()->SetTarget(nullptr);
        mModule.Clear();
        mKit.deleteRoomGraph(mGraph);
        mNeighbours->Reset(); // the sim's record holds its definition
        uint32_t held = 0;
        for (void *const object : objects) held += Face(object)->Release() != 0;

        cTSGlobals &globals = mLot.Globals();
        globals.SetNeighborManager(nullptr);
        globals.SetFamilyManager(nullptr);
        globals.SetUnidentified84(nullptr);
        globals.SetSimulator(mLoadedClock);
        for (cIGZUnknown *const part : std::initializer_list<cIGZUnknown *>{mClock, mInventory, mNeighbours, mFamilies, mFamilyTrees})
            held += part->Release() != 0;
        return held == 0 || Fail(Text("%u objects are still held", held));
    }

    static uint32_t Hash32(const void *bytes, size_t size)
    {
        uint32_t hash = 0x811c9dc5;
        for (size_t i = 0; i < size; ++i) hash = (hash ^ static_cast<const uint8_t *>(bytes)[i]) * 0x01000193;
        return hash;
    }

    static constexpr int32_t kRoomKind = 2; // the partition manager's kind for rooms proper
    static constexpr uint32_t kFacing = 1, kLeadTile = 0x13; // object data words
    static constexpr int32_t kAgeData = 0x3a;
    static constexpr int32_t kNeedsStopped = 0x1d;
    static constexpr uint16_t kAdult = 0x13;
    static constexpr uint32_t kInitEvent = 0;
    static constexpr uint32_t kMotives = 16;
    static constexpr int32_t kTicks = 240, kTicksPerRecord = 60;
    static constexpr uint8_t kAnimateAndSimulate = 3;
    static constexpr uint32_t kClockSeed = 0x13572468;
    static constexpr uint32_t kHour = 0; // a simulation global
    static constexpr int16_t kMorning = 8;
    static constexpr int32_t kLotTiles = 64, kFloors = 5;

    lotworld::LotWorld &mLot;
    const Kit &mKit;
    std::string mError;
    std::vector<std::string> mLines;
    std::string mChoice;
    std::map<int16_t, std::vector<Tile>> mTiles;

    ModelPart mModel{false}, mDoorModel{true};
    ObjectModule mModule;
    cITSNeighborManager *mNeighbours = nullptr;
    cITSFamilyManager *mFamilies = nullptr;
    cITSFamilyRelationshipArray *mFamilyTrees = nullptr;
    cITSInventory *mInventory = nullptr; // the sim's
    SimNeighbourhood mNeighbourhood;
    TickGameState mGameState;
    // What the globals held before.
    cIGZUnknown *mLoadedNeighbourhood = nullptr, *mLoadedObjects = nullptr, *mLoadedGameState = nullptr, *mLoadedClock = nullptr;
    cTSObjectFolder *mFolder = nullptr;
    cITSSimulator *mClock = nullptr;
    cEdithObjectRoomConnectivityGraph *mGraph = nullptr;
    cTSPerson *mSim = nullptr;
    cITSPerson *mPerson = nullptr;
};

} // namespace lottick
