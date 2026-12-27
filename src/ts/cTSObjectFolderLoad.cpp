#include "ts/cTSObjectFolderParts.h"

#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "gz/cIGZPersistResourceManager.h"
#include "rz/cRZIniFile.h"
#include "simantics/cTSTreeTable.h"
#include "ts/cEdithLanguage.h"
#include "ts/cEdithObjectTypeAttribute.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSObjectTypeAttributeManager.h"
#include "ts/cTSPersistDBSegmentT.h"

#include <algorithm>
#include <bit>
#include <vector>

// cTSObjectFolder's object loading (lane 261219c): one object from its OBJD record (LoadObject 0x4d76a0), the global name of a
// group (ReadGlobalName 0x4d8850), the downloads directory's packages (ImportPackages 0x4d5d00) and the custom content scan
// for the lot package descriptions (LoadCustom 0x4cfc20). The catalogue is the persist system service (nTSWorld::PersistSystem)
// and its resource manager (catalogue slot 3); every call goes through their interfaces, in the original's order.

using namespace objectfolder;

namespace {

// The ids of the objects a load makes (GZCOM()->GetClassObject).
constexpr uint32_t kFileRefClass = 0x0b54e37d;   // a file reference (cITSObjectFileRef)
constexpr uint32_t kFileRefIid = 0xeb54e473;
constexpr uint32_t kSelectorIid = 0x5b12bf88;    // the object selector's interface (class kSelectorType)
constexpr uint32_t kBehaviorClass = 0x1b269450;  // the behaviour (cITSBehavior)
constexpr uint32_t kBehaviorIid = 0x7b269499;
constexpr uint32_t kAttributeClass = 0x5a69d325; // an object type's attributes (cIEdithObjectTypeAttribute)
constexpr uint32_t kAttributeIid = 0x5a69d324;
constexpr uint32_t kTreeTableIid = 0xbb5a2041;   // a TTAB resource's tree table (cITSTreeTable)

// The object definition fields the loaders read.
constexpr uint32_t kFieldKind = 9;           // the ownership kind (2, 0x10, 0x11: shipped kinds kept as they are)
constexpr uint32_t kFieldCatalogSort = 0x2a; // what the package description lists next to the kind
constexpr uint32_t kFieldAttributes = 0x5a;  // the object type's attribute count
constexpr uint32_t kFieldGuid = 0xca;        // the object's GUID
constexpr uint32_t kFieldProduct = 0xd2;     // the product mask
constexpr int32_t kProductDownloaded = 0x1000; // an object a download replaced

} // namespace

bool cTSObjectFolder::sCustomObjectsLoaded = false;

// 0x4d3980: the global load's progress interval, always 0 (no object is skipped).
uint32_t cTSObjectFolder::SkipInterval() { return 0; }

// 0x4d8850: the name a group's GLOB record carries: after a 0x40-byte header, a zero-terminated text (when the record ends with
// a zero) or a length byte and that many characters.
bool cTSObjectFolder::ReadGlobalName(uint32_t group, uint32_t instance, cRZString *out)
{
    constexpr uint32_t kHeaderSize = 0x40;
    bool found = false;
    cIGZPersistResourceManager *resources = ResourceManager(nTSWorld::PersistSystem());
    cRZAutoRefCount<cIGZPersistDBRecord> record;
    if (resources->OpenRecord(cGZPersistResourceKey{kTypeGlob, group, instance, 0}, record.AsOut(), 0)) {
        uint32_t size = record->GetSize();
        if (size > kHeaderSize) {
            std::vector<char> data(size);
            if (static_cast<uint8_t>(record->ReadBytes(data.data(), size))) {
                if (data[size - 1] == 0)
                    out->mString.assign(&data[kHeaderSize]);
                else {
                    // ORIGINAL-BUG: the original takes the length byte on trust and reads past a record shorter than it says;
                    // the count is kept to the record here.
                    const size_t length = (std::min)(size_t{static_cast<uint8_t>(data[kHeaderSize])}, size - kHeaderSize - 1);
                    out->mString.assign(data.data() + kHeaderSize + 1, length);
                }
                found = true;
            }
        }
        record->Close();
    }
    return found;
}

// 0x4d76a0: makes the object selector of one OBJD record and files it: under its neighbourhood (a portal from a neighbourhood's
// package) or in the folder's own list. A cached selector is only handed out. `load` (the global load) names the object's
// group `name`; otherwise the group's GLOB record names it. Returns whether the object joined the folder.
bool cTSObjectFolder::LoadObject(uint32_t group, uint16_t instance, void **out, bool load, const char *name)
{
    cITSPersistSystem *catalog = nTSWorld::PersistSystem();
    uint32_t keyInstance = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(instance)));
    cGZPersistResourceKey selectorKey{kSelectorType, group, keyInstance, 0};
    if (ResourceManager(catalog)->IsResourceCached(selectorKey)) {
        if (out) catalog->GetResource(KeyWords(selectorKey), kSelectorIid, out, 0, 0);
        return false;
    }

    cRZAutoRefCount<cITSObjectFileRef> fileRef;
    GZCOM()->GetClassObject(kFileRefClass, kFileRefIid, fileRef.AsPPVoid());
    fileRef->Open(group, 0);
    if (!fileRef->IsOpen()) return false;

    cRZAutoRefCount<ifaces::cITSObjectDefinition> definition;
    cGZPersistResourceKey definitionKey{kTypeObjd, group, keyInstance, 0};
    catalog->GetResource(KeyWords(definitionKey), kResourceIid, definition.AsPPVoid(), 0, 0);
    if (!definition) return false;

    cRZString definitionName;
    definition->GetName(&definitionName);
    bool kept = true;
    uint32_t guid = static_cast<uint32_t>(definition->GetField(kFieldGuid));
    if (!guid) return false;

    // A download replacing an object: the old one leaves the folder when its product mask says it was a download too.
    int32_t kind = definition->GetField(kFieldKind);
    if (kind != 2 && kind != 0x10 && kind != 0x11) {
        mLoadingGlobals = true;
        {
            FolderRef existing(FindObject(guid));
            if (existing.Get()) {
                cRZAutoRefCount<ifaces::cITSObjectDefinition> existingDefinition(As<cITSObjectSelector>(existing.Get())->GetDefinition());
                int32_t product = existingDefinition->GetField(kFieldProduct);
                definition->GetField(kFieldProduct); // the new object's mask, read and unused in the original
                if (product == kProductDownloaded) {
                    RemoveObject(existing.Get());
                    kept = false;
                }
            }
            mLoadingGlobals = false;
        }
        if (kept) { // the original reads the mask and the app's option mask here and uses neither
            definition->GetField(kFieldProduct);
            appinit::GetOptionMask();
        }
    }

    uint32_t modelGroup = 0;
    cRZAutoRefCount<cIGZPersistDBSegment> segment;
    cIGZPersistResourceManager *resources = ResourceManager(catalog);
    if (resources->FindSegmentWithKey(definitionKey, segment.AsOut())) {
        cRZAutoRefCount<cITSPersistDBSegment> package;
        if (segment->QueryInterface(kPackageType, package.AsPPVoid())) modelGroup = package->GetSegmentGroup();
    }

    cRZAutoRefCount<cITSObjectSelector> selector;
    GZCOM()->GetClassObject(kSelectorType, kSelectorIid, selector.AsPPVoid());
    selector->SetSource(&group, fileRef.Get());
    selector->SetModelGroup(modelGroup);
    selector->SetDefinition(definition.Get());

    // The display name: the FERN record's text, for the selector and the file reference.
    cRZAutoRefCount<cIGZPersistDBRecord> record;
    resources = ResourceManager(catalog);
    if (resources->OpenRecord(cGZPersistResourceKey{kTypeFern, group, keyInstance, 0}, record.AsOut(), 0)) {
        uint32_t size = record->GetSize();
        char *text = new char[size];
        if (static_cast<uint8_t>(record->ReadBytes(text, size))) {
            cRZString displayName(text, size);
            selector->SetDisplayName(displayName);
            fileRef->SetName(&displayName);
        }
        delete[] text;
        record->Close();
    }

    // The object's group name, and the portal (a selector for the group's file) the object points at.
    cRZString groupName;
    uint32_t fileGroup = fileRef->GetGroup();
    bool named = false;
    if (!load) {
        cIGZPersistResourceKeyList keys;
        if (catalog->ListKeys(&keys, fileGroup, kTypeGlob) != 0) named = ReadGlobalName(fileGroup, keys[0].instance, &groupName);
    } else if (name) {
        groupName.mString.assign(name);
        named = true;
    }
    if (named) {
        uint32_t groupId = catalog->GetGroupIdForPath(static_cast<cIGZString *>(&groupName));
        cRZAutoRefCount<cITSObjectFileRef> groupFile;
        GZCOM()->GetClassObject(kFileRefClass, kFileRefIid, groupFile.AsPPVoid());
        groupFile->Open(groupId, 0);
        groupFile->SetName(&groupName);
        selector->SetFileRef(&groupId, groupFile.Get());
        if (groupName.Strlen() == 0 || selector->GetFileRef() != nullptr) {
            uint32_t index = 0;
            for (; index < mPortals.size(); ++index) {
                cRZString portalName(As<cITSObjectSelector>(mPortals[index].Get())->GetNameText());
                if (groupName.IsEqual(portalName, true)) break;
            }
            if (index == mPortals.size()) {
                cRZAutoRefCount<cITSObjectSelector> portal;
                GZCOM()->GetClassObject(kSelectorType, kSelectorIid, portal.AsPPVoid());
                if (groupFile) {
                    portal->SetSource(&groupId, groupFile.Get());
                    portal->SetName(groupName);
                    selector->SetPortalIndex(static_cast<uint32_t>(mPortals.size()));
                    mPortals.emplace_back(portal.Get());
                }
            } else {
                selector->SetPortalIndex(index);
            }
        }
    }

    cRZAutoRefCount<cIEdithLanguage> language;
    GZCOM()->GetClassObject(cEdithLanguage::kClassId, cIEdithLanguage::kIid, language.AsPPVoid());
    language->SetObject(selector.Get());
    selector->SetExtra(language.Get());

    cRZAutoRefCount<cITSBehavior> behavior;
    GZCOM()->GetClassObject(kBehaviorClass, kBehaviorIid, behavior.AsPPVoid());
    cITSObjectFileRef *semiGlobal = selector->GetFileRef();
    uint32_t owner = static_cast<uint32_t>(selector->GetGUID());
    behavior->Init(owner, language.Get(), Source(mFramework.Get()), Source(fileRef.Get()), Source(semiGlobal));
    selector->SetBehavior(behavior.Get());
    selector->SetInstanceId(static_cast<int16_t>(instance));
    selector->SetPlacementFlag(fileRef->GetPackedFileKind());
    selector->SetName(cRZString(definitionName.ToChar()));

    // The object type's attributes, registered with the global manager.
    uint32_t attributeCount = static_cast<uint32_t>(definition->GetField(kFieldAttributes));
    if (attributeCount) {
        if (cITSObjectTypeAttributeManager *attributes = TSGlobals()->GetObjectTypeAttributes()) {
            cRZAutoRefCount<cIEdithObjectTypeAttribute> attribute;
            GZCOM()->GetClassObject(kAttributeClass, kAttributeIid, attribute.AsPPVoid());
            uint32_t id = static_cast<uint32_t>(definition->GetField(kFieldGuid));
            attribute->Init(id, attributeCount);
            attributes->AddAttributes(reinterpret_cast<ifaces::cIEdithObjectTypeAttribute *>(attribute.Get()));
        }
    }

    cRZString unusedName; // read and unused in the original
    selector->GetDefinition()->GetName(&unusedName);

    // A portal from a neighbourhood's package files under the neighbourhood: the directory after the neighbourhoods prefix.
    cRZString neighborhood;
    bool inNeighborhood = false;
    if (selector->IsPortalType()) {
        cRZString path;
        selector->GetSourceFileRef()->GetPath(&path);
        if (selector->GetSourceFileRef()->GetPackedFileKind() == 1) {
            cRZString prefix;
            appinit::GetAppOptionText(kNeighborhoodsOption, &prefix, 1, 0, -1);
            cRZFileName::NormaliseSeparators(&path, '/');
            if (path.Find(prefix.ToChar(), 0, false) != -1) {
                cRZString rest(*path.Erase(0, prefix.Strlen()));
                cRZString skipped;
                rzini::SplitOff(rest, "/", skipped);
                cRZString directory;
                rzini::SplitOff(rest, "/", directory);
                neighborhood.mString = directory.mString;
                inNeighborhood = true;
            }
        }
    }

    if (inNeighborhood) {
        FolderIdMap &ids = mGroupIds[FolderName(neighborhood)];
        if (ids.find(static_cast<uint32_t>(selector->GetGUID())) != ids.end()) return false;
        ids[static_cast<uint32_t>(selector->GetGUID())].Assign(selector.Get());
        mGroupObjects[FolderName(neighborhood)].emplace_back(selector.Get());
        LinkToContainer(selector.Get());
    } else {
        auto existing = mObjectsById.find(guid);
        if (existing != mObjectsById.end()) {
            // A second object with the GUID: the original gathers the paths of both for a report it never makes.
            if (fileRef->GetPackedFileKind() == 1) {
                cRZString path;
                fileRef->GetPath(&path);
                cRZFileName::NormaliseSeparators(&path, '/');
                cRZString userData;
                appinit::GetAppOptionText(kUserDataOption, &userData, 1, 0, -1);
                path.Find(userData.ToChar(), 0, false);
            } else {
                cRZString path;
                if (segment) segment->GetPath(path); // the original calls it without a test (a null segment faults)
                cRZString existingPath;
                cGZPersistResourceKey existingKey = As<cITSObjectSelector>(existing->second.Get())->GetPersistResource()->GetKey();
                cRZAutoRefCount<cIGZPersistDBSegment> existingSegment;
                if (catalog->FindSegment(KeyWords(existingKey), kSegmentIid, existingSegment.AsPPVoid()))
                    existingSegment->GetPath(existingPath);
            }
            return false;
        }
        mObjects.emplace_back(selector.Get());
        mObjectsById[static_cast<uint32_t>(selector->GetGUID())].Assign(selector.Get());
    }

    cIGZPersistResourceManager *cache = ResourceManager(catalog);
    cache->CacheResource(selector->GetPersistResource());
    if (out) {
        *out = selector.Get();
        selector->AddRef();
    }
    return true;
}

// 0x4d5d00: loads the objects of the downloads directory's packages that replace loaded ones. A package without object
// definitions is passed over (left open in the catalogue); one whose objects replaced nothing is removed from the catalogue;
// the others stay open, held in mCachedResources. Returns how many objects it loaded.
uint32_t cTSObjectFolder::ImportPackages()
{
    cRZString directory;
    appinit::GetAppOptionText(kDownloadsOption, &directory, 1, 0, -1);
    cRZFileName::NormaliseSeparators(&directory, '/');
    FolderScan scan(&directory);
    {
        cRZString pattern(kPackagePatternText, 9);
        scan.Find(&pattern);
    }
    uint32_t count = scan.Count();
    if (count == 0) return 0;

    mImporting = true;
    uint32_t total = 0;
    cITSPersistSystem *catalog = nTSWorld::PersistSystem();
    for (uint32_t i = 0; i < count; ++i) {
        cRZString entry;
        scan.EntryPath(i, &entry);
        cRZFileName file(entry);
        cRZString fileName;
        fileName.mString.assign(file.GetName()->mString);

        FolderRef segment;
        if (!catalog->OpenSegmentFromValues(kSegmentIid, segment.Reset(), 2, directory.ToChar(), fileName.ToChar(), 1,
                                            1))
            continue;
        auto *package = static_cast<cIGZPersistDBSegment *>(segment.Get());

        cIGZPersistResourceKeyList keys;
        cRZAutoRefCount<cGZPersistResourceKeyFilterByType> filter(new cGZPersistResourceKeyFilterByType(kTypeObjd));
        package->GetResourceKeyList(&keys, filter.Get());
        if (keys.empty()) continue;

        uint32_t loaded = 0;
        for (const cGZPersistResourceKey &key : keys) {
            catalog = nTSWorld::PersistSystem();
            cRZAutoRefCount<ifaces::cITSObjectDefinition> definition;
            if (!static_cast<uint8_t>(catalog->GetResource(KeyWords(key), kResourceIid, definition.AsPPVoid(), 0, 0))) continue;
            bool replaced = false;
            if (void *existing = FindObject(static_cast<uint32_t>(definition->GetField(kFieldGuid)))) {
                RemoveObject(existing);
                replaced = LoadObject(key.group, static_cast<uint16_t>(key.instance), nullptr, false, nullptr);
            }
            definition = nullptr;
            if (replaced) ++loaded;
        }
        if (loaded == 0)
            ResourceManager(catalog)->RemoveSegment(package);
        else
            mCachedResources.insert(segment);
        total += loaded;
    }
    mImporting = false;
    return total;
}

// 0x4cfc20 (once): describes every custom package (a lot package segment of kind 1) for the lot catalogue: its path, whether it
// holds shipped-group resources, the neighbourhood names of its groups, its tree, constants and tree table names, and its
// placeable objects. `removeSegments` (custom objects disabled) closes those packages afterwards.
void cTSObjectFolder::LoadCustom(bool removeSegments, const FolderNameMap *names)
{
    if (sCustomObjectsLoaded) return;
    sCustomObjectsLoaded = true;

    cIGZPersistResourceManager *resources = ResourceManager(nTSWorld::PersistSystem());
    cRZAutoRefCount<PackageKeyFilter> filter(new PackageKeyFilter);
    for (uint32_t type : {kTypeGlob, kTypeObjd, kTypeTtab, kTypeTtas, kTypeObjf, kTypeBhav, kTypeBcon, kTypeBehavior, kTypeSlot,
                          kTypeTree})
        filter->mTypes.insert(type);

    uint32_t segmentCount = resources->GetSegmentCount();
    cRZAutoRefCount<cITSPersistDBSegment> package;
    std::vector<FolderRef> removed;
    for (uint32_t i = 0; i < segmentCount; ++i) {
        cIGZPersistDBSegment *segment = resources->GetSegmentAt(i);
        if (!segment) continue;
        if (!segment->QueryInterface(kPackageType, package.AsPPVoid()) || package->GetKind() != 1) continue;
        cIGZPersistResourceKeyList keys;
        if (segment->GetResourceKeyList(&keys, filter.Get()) == 0) continue;

        FolderPackageInfo info{};
        cRZString path;
        segment->GetPath(path);
        info.mName = path.ToChar();
        if (removeSegments) removed.push_back(FolderRef(segment));

        auto &treeTables = info.mLists[0];
        auto &constants = info.mLists[1];
        auto &trees = info.mLists[2];
        auto &neighborhoods = info.mLists[3];
        for (const cGZPersistResourceKey &key : keys) {
            info.mFlag |= key.group == kDefaultGroup;
            auto found = names->find(key.group);
            if (found != names->end()) {
                FolderString neighborhood(found->second.s.ToChar());
                if (std::find(neighborhoods.begin(), neighborhoods.end(), neighborhood) == neighborhoods.end())
                    neighborhoods.push_back(neighborhood);
            }

            if (key.type == kTypeBhav) {
                cRZAutoRefCount<cITSBehaviorTreeName> tree;
                if (static_cast<uint8_t>(resources->GetResource(key, cITSBehaviorTreeName::kIid, tree.AsPPVoid(), 0, 0))) {
                    trees.push_back(FolderString(tree->GetName()->ToChar()));
                    resources->ForgetResource(key);
                }
            } else if (key.type == kTypeBcon) {
                cRZAutoRefCount<cITSConstantsName> table;
                if (static_cast<uint8_t>(resources->GetResource(key, cITSConstantsName::kIid, table.AsPPVoid(), 0, 0))) {
                    cRZString tableName;
                    if (table->GetName(&tableName)) constants.push_back(FolderString(tableName.ToChar()));
                    resources->ForgetResource(key);
                }
            } else if (key.type == kTypeTtab) {
                cRZAutoRefCount<cITSTreeTable> table;
                if (static_cast<uint8_t>(resources->GetResource(key, kTreeTableIid, table.AsPPVoid(), 0, 0))) {
                    cRZString tableName;
                    if (table->GetName(&tableName)) treeTables.push_back(FolderString(tableName.ToChar()));
                    resources->ForgetResource(key);
                }
            } else if (key.type == kTypeObjd) {
                cRZAutoRefCount<cITSObjectFileRef> fileRef;
                GZCOM()->GetClassObject(kFileRefClass, kFileRefIid, fileRef.AsPPVoid());
                uint32_t group = key.group;
                fileRef->Open(group, 0);
                if (!fileRef->IsOpen()) continue;
                cRZAutoRefCount<ifaces::cITSObjectDefinition> definition;
                resources->GetResource(cGZPersistResourceKey{kTypeObjd, group, key.instance, 0}, kResourceIid,
                                       definition.AsPPVoid(), 0, 0);
                if (!definition->IsSingleTile() && !definition->IsMultiTileLead()) continue;
                // A placeable object (single tile, or a multi-tile lead): its kind and catalogue names.
                FolderPackageEntry placeable{};
                cRZAutoRefCount<cITSObjectSelector> selector;
                GZCOM()->GetClassObject(kSelectorType, kSelectorIid, selector.AsPPVoid());
                selector->SetSource(&group, fileRef.Get());
                selector->SetModelGroup(package->GetSegmentGroup());
                selector->SetDefinition(definition.Get());
                placeable.mA = static_cast<uint32_t>(definition->GetField(kFieldKind));
                placeable.mB = static_cast<uint32_t>(definition->GetField(kFieldCatalogSort));
                cRZString text;
                definition->GetName(&text);
                placeable.mText[0] = text.ToChar();
                selector->CopyCatalogName(&text);
                placeable.mText[1] = text.ToChar();
                selector->CopyCatalogText(&text);
                placeable.mText[2] = text.ToChar();
                info.mEntries.push_back(placeable);
            }
        }
        mPackageInfos.push_back(info);
    }
    if (removeSegments)
        for (const FolderRef &segment : removed) resources->RemoveSegment(static_cast<cIGZPersistDBSegment *>(segment.Get()));
}
